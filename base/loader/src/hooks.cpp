#include "ol_loader/inject.hpp"

#include <algorithm>
#include <array>
#include <cstring>
#include <ranges>
#include <vector>

#include "ol_loader/frame_source.hpp"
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

/* The four slots that are hooked in either way. */
struct Slots {
    Slot pad;
    Slot render;
    Slot image;
    Slot sound;
};

std::optional<Slots> readSlots(const Game &game) {
    const std::optional<Slot> pad = readSlot(game, "controller", addresses::padSlot);
    const std::optional<Slot> render = readSlot(game, "render", addresses::acquireSlot);
    const std::optional<Slot> image = readSlot(game, "image", addresses::imageSlot);
    const std::optional<Slot> sound = readSlot(game, "sound", addresses::soundSlot);
    if (!pad || !render || !image || !sound || !isExpected(game, *render, addresses::acquireRoutine) ||
        !isExpected(game, *image, addresses::imageRoutine) || !isExpected(game, *sound, addresses::soundRoutine)) {
        return std::nullopt;
    }
    if (!isImportLoaded(pad->routine, game.base, game.address(addresses::padStub))) {
        log("hooks: the controller slot is empty again");
        return std::nullopt;
    }
    if (isInImage(game.base, pad->routine)) {
        log("hooks: another tool reads the controller at ", Hex{pad->routine}, ", it stays in use");
    }
    return Slots{.pad = *pad, .render = *render, .image = *image, .sound = *sound};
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

/* Leads the game's frames to the tick of the core. */
std::optional<std::vector<Patch>> patchFrames(const Game &game, const LoadedCore &core, TrampolineWriter &trampolines) {
    std::vector<Patch> patches;
    for (const FrameSource &source : findFrameSources(game)) {
        const bool isCall = source.kind == FrameSource::Kind::Call;
        if (isCall && !isReachable(source.address, core.trampolines)) {
            log("hooks: the trampolines at ", Hex{core.trampolines}, " are too far away");
            return std::nullopt;
        }
        const uint64_t trampoline = trampolines.add(isCall ? frameTrampoline(source.routine, core.tick)
                                                           : renderTrampoline(source.routine, core.tick));
        patches.push_back({.name = "frame",
                           .address = source.address,
                           .before = source.leadingTo(source.routine),
                           .after = source.leadingTo(trampoline)});
    }
    return patches.empty() ? std::nullopt : std::optional(patches);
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
    const std::optional<Slots> slots = readSlots(game);
    if (!slots) {
        return std::nullopt;
    }

    TrampolineWriter trampolines(core.trampolines);
    std::optional<std::vector<Patch>> patches = patchFrames(game, core, trampolines);
    if (!patches) {
        return std::nullopt;
    }
    const std::array<Patch, 4> others = {
        slots->pad.patchTo(trampolines.add(padTrampoline(slots->pad.routine, core.externalPad, core.pad))),
        slots->render.patchTo(trampolines.add(renderTrampoline(slots->render.routine, core.render))),
        slots->image.patchTo(trampolines.add(imageTrampoline(slots->image.routine, core.image))),
        slots->sound.patchTo(trampolines.add(soundTrampoline(slots->sound.routine, core.sound))),
    };
    patches->insert(patches->end(), others.begin(), others.end());
    if (!trampolines.write(game.process)) {
        log("hooks: could not write the trampolines");
        return std::nullopt;
    }
    if (!applyAll(game.process, *patches)) {
        return std::nullopt;
    }
    log("hooks: frame, controller, render, image and sound in place");
    return Hooks(game.process, std::move(*patches));
}

std::optional<Hooks> installDataHooks(const Game &game, const LoadedCore &core) {
    const Process &process = game.process;
    const std::optional<Slots> slots = readSlots(game);
    if (!slots) {
        return std::nullopt;
    }
    struct Change {
        Slot slot;
        uint64_t trampoline;
    };
    const std::optional<FrameSource> scripts = findScriptSource(game);
    if (!scripts) {
        return std::nullopt;
    }
    const Slot script = {.name = "script", .address = scripts->address, .routine = scripts->routine};
    TrampolineWriter trampolines(core.trampolines);
    /* The scripts come last, as the menu does nothing without them. Like the others, the tick comes after the routine
     * and leaves its result alone. */
    const std::array<Change, 5> changes = {{
        {slots->render, trampolines.add(renderTrampoline(slots->render.routine, core.render))},
        {slots->image, trampolines.add(imageTrampoline(slots->image.routine, core.image))},
        {slots->sound, trampolines.add(soundTrampoline(slots->sound.routine, core.sound))},
        {slots->pad, trampolines.add(padTrampoline(slots->pad.routine, core.externalPad, core.pad))},
        {script, trampolines.add(renderTrampoline(script.routine, core.tick))},
    }};
    if (!trampolines.write(process) || !process.makeRunnable(core.trampolines, core.codeSize)) {
        log("hooks: could not make the core run");
        return std::nullopt;
    }
    std::vector<Patch> patches;
    for (size_t i = 0; i < changes.size(); i++) {
        const Slot &slot = changes[i].slot;
        if (process.replaceAddress(slot.address, slot.routine, changes[i].trampoline)) {
            patches.push_back(slot.patchTo(changes[i].trampoline));
            continue;
        }
        log("hooks: could not write the ", slot.name, " hook, undoing the others");
        while (i-- > 0) {
            static_cast<void>(
                process.replaceAddress(changes[i].slot.address, changes[i].trampoline, changes[i].slot.routine));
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
