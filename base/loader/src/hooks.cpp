#include "ol_loader/inject.hpp"

#include <algorithm>
#include <array>
#include <cstring>
#include <iterator>
#include <ranges>
#include <vector>

#include "ol_loader/log.hpp"
#include "ol_loader/stub.hpp"
#include "ol_loader/verify.hpp"

namespace ol::loader {

namespace {

template <typename T> std::vector<uint8_t> copyBytes(const T &value) {
    const Bytes bytes = bytesOf(value);
    return {bytes.begin(), bytes.end()};
}

/* Puts trampolines one after the other in the room for them. */
class TrampolineWriter {
  public:
    explicit TrampolineWriter(uint64_t start) : start_(start) {}

    /* Returns where it will be. */
    uint64_t add(const MachineCode &trampoline) {
        constexpr size_t alignment = 16;
        code_.resize((code_.size() + alignment - 1) / alignment * alignment);
        const uint64_t address = start_ + code_.size();
        code_.insert(code_.end(), trampoline.begin(), trampoline.end());
        return address;
    }

    [[nodiscard]] bool write(const Process &process) const {
        return code_.size() <= LoadedCore::trampolinesSize && process.writeVerified(start_, code_);
    }

  private:
    uint64_t start_;
    MachineCode code_;
};

/* A place that holds the address of a routine. */
struct Slot {
    const char *name;
    uint64_t address;
    uint64_t routine; /* in it now */

    [[nodiscard]] Patch patchTo(uint64_t trampoline) const {
        return {.name = name, .address = address, .before = copyBytes(routine), .after = copyBytes(trampoline)};
    }
};

std::optional<Slot> readSlot(const Game &game, const char *name, AddressId place) {
    const uint64_t address = game.address(place);
    const auto routine = game.process.read<uint64_t>(address);
    if (!routine) {
        log("hooks: could not read the ", name, " slot");
        return std::nullopt;
    }
    return Slot{.name = name, .address = address, .routine = *routine};
}

/* A slot must hold the game's own routine, or one outside the game that another tool put there and that the trampoline
 * will call in turn. */
bool isExpected(const Game &game, const Slot &slot, AddressId routine) {
    if (isExpectedIn(game, slot.routine, routine)) {
        return true;
    }
    log("hooks: the ", slot.name, " slot ", Hex{slot.address}, " holds ", Hex{slot.routine});
    return false;
}

/* What leads to the core. All of them are in the game's data, so that a game that hides its code has them too. */
struct Slots {
    Slot render;
    Slot image;
    Slot sound;
    Slot pad;
    Slot script;
};

std::optional<Slots> readSlots(const Game &game) {
    const std::optional<Slot> render = readSlot(game, "render", addresses::acquireSlot);
    const std::optional<Slot> image = readSlot(game, "image", addresses::imageSlot);
    const std::optional<Slot> sound = readSlot(game, "sound", addresses::soundSlot);
    const std::optional<Slot> pad = readSlot(game, "controller", addresses::padSlot);
    const std::optional<Slot> script = readSlot(game, "script", addresses::scriptSlot);
    if (!render || !image || !sound || !pad || !script || !isExpected(game, *render, addresses::acquireRoutine) ||
        !isExpected(game, *image, addresses::imageRoutine) || !isExpected(game, *sound, addresses::soundRoutine) ||
        !isExpected(game, *script, addresses::scriptRoutine)) {
        return std::nullopt;
    }
    if (!isImportLoaded(pad->routine, game.base, game.address(addresses::padStub))) {
        log("hooks: the controller slot is empty again");
        return std::nullopt;
    }
    if (isInImage(game.base, pad->routine)) {
        log("hooks: another tool reads the controller at ", Hex{pad->routine}, ", it stays in use");
    }
    return Slots{.render = *render, .image = *image, .sound = *sound, .pad = *pad, .script = *script};
}

/* A slot and where it will lead. */
struct Change {
    Slot slot;
    uint64_t trampoline;

    [[nodiscard]] Patch patch() const { return slot.patchTo(trampoline); }
};

using Changes = std::array<Change, 5>;

/* Writes the trampolines, which nothing leads to yet. */
std::optional<Changes> prepareChanges(const Game &game, const LoadedCore &core) {
    const std::optional<Slots> slots = readSlots(game);
    if (!slots) {
        return std::nullopt;
    }
    const auto &[render, image, sound, pad, script] = *slots;
    TrampolineWriter trampolines(core.trampolines);
    /* The scripts come last, as the menu does nothing without them. Their tick comes after the routine and leaves its
     * result alone, as the one of the render hook does. */
    const Changes changes = {{
        {render, trampolines.add(renderTrampoline(render.routine, core.render))},
        {image, trampolines.add(imageTrampoline(image.routine, core.image))},
        {sound, trampolines.add(soundTrampoline(sound.routine, core.sound))},
        {pad, trampolines.add(padTrampoline(pad.routine, core.externalPad, core.pad))},
        {script, trampolines.add(renderTrampoline(script.routine, core.tick))},
    }};
    if (!trampolines.write(game.process)) {
        log("hooks: could not write the trampolines");
        return std::nullopt;
    }
    return changes;
}

void undo(const Process &process, const std::vector<Patch> &patches, size_t count) {
    while (count-- > 0) {
        const Patch &patch = patches[count];
        if (!process.patch(patch.address, patch.before)) {
            log("hooks: could not restore the ", patch.name, " hook at ", Hex{patch.address});
        }
    }
}

bool applyAll(const Process &process, const std::vector<Patch> &patches) {
    for (size_t i = 0; i < patches.size(); i++) {
        if (!process.patch(patches[i].address, patches[i].after)) {
            undo(process, patches, i + 1);
            log("hooks: could not write the ", patches[i].name, " hook, undid them all");
            return false;
        }
    }
    return true;
}

uint64_t asAddress(const std::vector<uint8_t> &bytes) {
    uint64_t address = 0;
    std::memcpy(&address, bytes.data(), std::min(bytes.size(), sizeof address));
    return address;
}

MemoryRange trampolinesAt(uint64_t start) {
    return {.start = start, .end = start + LoadedCore::trampolinesSize};
}

} // namespace

bool Hooks::takeBack(const Patch &patch) const {
    /* Only addresses are changed in a game that hides its code. */
    return process_.hidesCode()
               ? process_.replaceAddress(patch.address, asAddress(patch.after), asAddress(patch.before))
               : process_.patch(patch.address, patch.before);
}

void Hooks::remove() const {
    for (const Patch &patch : std::views::reverse(patches_)) {
        if (!process_.holds(patch.address, patch.after)) {
            log("hooks: another tool changed the ", patch.name, " hook at ", Hex{patch.address}, ", it stays");
        } else if (!takeBack(patch)) {
            log("hooks: could not take back the ", patch.name, " hook at ", Hex{patch.address});
        }
    }
    log("hooks: removed");
}

std::optional<Hooks> installHooks(const Game &game, const LoadedCore &core) {
    const std::optional<Changes> changes = prepareChanges(game, core);
    if (!changes) {
        return std::nullopt;
    }
    std::vector<Patch> patches;
    std::ranges::transform(*changes, std::back_inserter(patches), &Change::patch);
    if (!applyAll(game.process, patches)) {
        return std::nullopt;
    }
    log("hooks: script, controller, render, image and sound in place");
    return Hooks(game.process, std::move(patches));
}

std::optional<Hooks> installDataHooks(const Game &game, const LoadedCore &core) {
    const Process &process = game.process;
    const std::optional<Changes> changes = prepareChanges(game, core);
    if (!changes) {
        return std::nullopt;
    }
    if (!process.makeRunnable(core.trampolines, core.codeSize)) {
        log("hooks: could not make the core run");
        return std::nullopt;
    }
    std::vector<Patch> patches;
    for (size_t i = 0; i < changes->size(); i++) {
        const auto &[slot, trampoline] = (*changes)[i];
        if (process.replaceAddress(slot.address, slot.routine, trampoline)) {
            patches.push_back(slot.patchTo(trampoline));
            continue;
        }
        log("hooks: could not write the ", slot.name, " hook, undoing the others");
        while (i-- > 0) {
            const Change &done = (*changes)[i];
            static_cast<void>(process.replaceAddress(done.slot.address, done.trampoline, done.slot.routine));
        }
        return std::nullopt;
    }
    log("hooks: script, controller, render, image and sound in place");
    return Hooks(process, std::move(patches));
}

bool isPadHookInPlace(const Game &game, const LoadedCore &core) {
    const auto routine = game.process.read<uint64_t>(game.address(addresses::padSlot));
    const MemoryRange trampolines = trampolinesAt(core.trampolines);
    return !routine || isInside({&trampolines, 1}, *routine); /* a game that is closing cannot be read */
}

bool leadsToCore(const Game &game, uint64_t trampolines) {
    constexpr std::array slots = {addresses::padSlot, addresses::acquireSlot, addresses::imageSlot,
                                  addresses::soundSlot, addresses::scriptSlot};
    const MemoryRange range = trampolinesAt(trampolines);
    return std::ranges::any_of(slots, [&](AddressId slot) {
        return isInside({&range, 1}, game.process.read<uint64_t>(game.address(slot)).value_or(0));
    });
}

} // namespace ol::loader
