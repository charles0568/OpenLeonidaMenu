#include "ol/script.hpp"

#include "core/script_slot.hpp"
#include "ol/log.hpp"
#include "ol/memory.hpp"
#include "ol/native.hpp"
#include "ol/text.hpp"

namespace ol {

namespace {

/* What a thread's variable points to while a script runs on it. Natives only read which script that is. */
struct Context {
    uintptr_t functions;
    uintptr_t script;
    uint8_t unknown[0x90];
};

static_assert(sizeof(Context) == 0xa0, "the context must match the game");

constexpr uintptr_t stateAt = 0x34c;
constexpr uintptr_t numberAt = 0x350;
constexpr uintptr_t handlerAt = 0x380;
constexpr uint8_t ended = 7;

alignas(16) Context context;
bool hasLogged;

uintptr_t endOfThread() {
#ifdef __x86_64__
    uintptr_t end = 0; // NOLINT(misc-const-correctness): the instruction writes it
    __asm__ volatile("movq %%fs:0, %0" : "=r"(end));
    return end;
#else
    return 0;
#endif
}

/* The oldest of the game's own scripts, which runs all the time. 0 when there is none, such as while a save loads. */
uintptr_t mainScript() {
    constexpr uintptr_t most = 16;
    const uintptr_t list = memory::readPointer(addresses::scriptThreads.get());
    uintptr_t oldest = 0;
    uint32_t lowest = 0;
    for (uintptr_t i = 0; list != 0 && i < most; i++) {
        const uintptr_t script = memory::readPointer(list + (i * sizeof(uintptr_t)));
        if (script == 0 || memory::read<uintptr_t>(script) != addresses::scriptThreadClass.get() ||
            memory::read<uint8_t>(script + stateAt) == ended || memory::readPointer(script + handlerAt) == 0) {
            continue;
        }
        const auto number = memory::read<uint32_t>(script + numberAt);
        if (number != 0 && (oldest == 0 || number < lowest)) {
            oldest = script;
            lowest = number;
        }
    }
    return oldest;
}

volatile uintptr_t &slotAt(uintptr_t address) {
    return *reinterpret_cast<volatile uintptr_t *>(address);
}

void logOnce(bool works, uint32_t number) {
    if (hasLogged) {
        return;
    }
    hasLogged = true;
    char text[96];
    TextWriter out(text);
    if (works) {
        out.append("script: takes part in number ", static_cast<int32_t>(number));
    } else {
        out.append("script: the game does not let the menu take part in one");
    }
    log(text);
}

} // namespace

uintptr_t (*threadEnd)() = endOfThread;

void resetScriptSlot() {
    hasLogged = false;
}

uint32_t runningScript() {
    uint32_t number = 0;
    if (addresses::objectNumber.isKnown()) {
        addresses::objectNumber.function<void(uint32_t *)>()(&number);
    }
    return number;
}

ScriptScope::ScriptScope(Which which) {
    if (which == Which::Running && runningScript() != 0) {
        isOn_ = true;
        return;
    }
    if (!addresses::objectNumber.isKnown() || !addresses::scriptThreads.isKnown() ||
        !addresses::scriptThreadClass.isKnown() || !addresses::scriptContextClass.isKnown() ||
        !values::scriptVariable.isKnown()) {
        return;
    }
    const uintptr_t script = mainScript();
    const uintptr_t end = script != 0 ? threadEnd() : 0;
    if (end == 0) {
        return;
    }
    const uintptr_t slot = end - values::scriptVariable.get();
    before_ = slotAt(slot);
    if (before_ != 0 && which == Which::Running) {
        return;
    }
    context = {.functions = addresses::scriptContextClass.get(), .script = script, .unknown = {}};
    slotAt(slot) = reinterpret_cast<uintptr_t>(&context);
    const auto number = memory::read<uint32_t>(script + numberAt);
    isOn_ = runningScript() == number;
    logOnce(isOn_, number);
    if (isOn_) {
        slot_ = slot;
    } else {
        slotAt(slot) = before_;
    }
}

ScriptScope::~ScriptScope() {
    if (slot_ != 0) {
        slotAt(slot_) = before_;
    }
}

} // namespace ol
