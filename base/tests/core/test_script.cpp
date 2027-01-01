#include "check.hpp"
#include "game.hpp"
#include "recorded.hpp"

#include "core/notice.hpp"
#include "core/script_slot.hpp"
#include "ol/ol.hpp"

#include <cstring>
#include <string>

using namespace ol;

/* Taking part in one of the game's scripts. */

namespace {

constexpr int32_t slotCount = 64;
constexpr int32_t fromTheEnd = 48;
constexpr int32_t right = slotCount - fromTheEnd; /* the variable that the game looks at */
uintptr_t variables[slotCount + 1];
alignas(8) uint8_t older[0x400];
alignas(8) uint8_t newer[0x400];
alignas(8) uint8_t ended[0x400];
const void *scripts[16];
const void *list = scripts;
uint8_t scriptClass;
uint8_t contextClass;

/* As in the game: from the variable to the context, to the script, to its number. */
void number(uint32_t *out) {
    *out = 0;
    if (const uintptr_t context = variables[right]; context != 0) {
        uintptr_t script = 0;
        std::memcpy(&script, reinterpret_cast<const uint8_t *>(context) + 8, sizeof script);
        std::memcpy(out, reinterpret_cast<const uint8_t *>(script) + 0x350, sizeof *out);
    }
}

void fill(uint8_t *script, uint32_t id, uint8_t state) {
    const void *const functions = &scriptClass;
    std::memcpy(script, &functions, sizeof functions);
    std::memcpy(script + 0x350, &id, sizeof id);
    script[0x34c] = state;
    std::memcpy(script + 0x380, &list, sizeof list);
}

void start() {
    test::start();
    resetScriptSlot();
    std::memset(variables, 0, sizeof variables);
    variables[slotCount - 1] = 5; /* one that is in use */
    fill(older, 52, 2);
    fill(newer, 258, 2);
    fill(ended, 11, 7);
    std::memset(scripts, 0, sizeof scripts);
    scripts[0] = newer;
    scripts[1] = ended;
    scripts[3] = older;
    test::put(addresses::objectNumber, number);
    test::put(addresses::scriptThreads, &list);
    test::put(addresses::scriptThreadClass, &scriptClass);
    test::put(addresses::scriptContextClass, &contextClass);
    test::put(values::scriptVariable, fromTheEnd * sizeof(uintptr_t));
    threadEnd = [] { return reinterpret_cast<uintptr_t>(&variables[slotCount]); };
}

bool isClean() {
    for (int32_t i = 0; i < slotCount - 1; i++) {
        if (variables[i] != 0) {
            return false;
        }
    }
    return variables[slotCount - 1] == 5;
}

} // namespace

TEST(takesPartInTheOldestScript) {
    start();
    CHECK_EQUAL(runningScript(), 0U);
    {
        const ScriptScope script;
        CHECK(static_cast<bool>(script));
        CHECK_EQUAL(runningScript(), 52U);
        {
            const ScriptScope inner; /* leaves it to the outer one */
            CHECK(static_cast<bool>(inner));
        }
        CHECK_EQUAL(runningScript(), 52U);
    }
    CHECK_EQUAL(runningScript(), 0U);
    CHECK(isClean());
}

TEST(theMenuRunsAsPartOfAScript) {
    static uint32_t running;
    start();
    running = 0;
    test::put(natives::modelRequest, +[](NativeContext * /*context*/) { running = runningScript(); });
    Scheduler::later({.frames = 1}, [] { requestModel(5); });
    test::frames(3);
    CHECK_EQUAL(running, 52U);
    CHECK_EQUAL(runningScript(), 0U);
    CHECK(isClean());
}

TEST(staysOutWithoutAScript) {
    start();
    std::memset(scripts, 0, sizeof scripts);
    scripts[0] = ended;
    {
        const ScriptScope script;
        CHECK(!script);
    }
    scripts[1] = older; /* a save is loaded now */
    {
        const ScriptScope script;
        CHECK(static_cast<bool>(script));
    }
    CHECK(isClean());
}

TEST(tellsThePlayerWithoutAScript) {
    using Explode = test::Recorded<natives::vehicleExplode>;
    using Crew = test::Recorded<natives::playerCrew>;
    start();
    Explode::use();
    Crew::use();
    std::memset(scripts, 0, sizeof scripts);
    Vehicle(Handle{5}).explode();
    CHECK_EQUAL(Explode::count, 0);
    CHECK_EQUAL(std::string(currentNotice()), "The game is not ready for that. Try again in a moment.");
    endNotice();
    Person(Handle{6}).followPlayer();
    CHECK_EQUAL(Crew::count, 0);
    CHECK_EQUAL(std::string(currentNotice()), "The game is not ready for that. Try again in a moment.");

    scripts[0] = older;
    endNotice();
    Vehicle(Handle{5}).explode();
    CHECK_EQUAL(Explode::count, 1);
    CHECK(currentNotice() == nullptr);
    CHECK(isClean());
}

TEST(staysOutWhenTheGameDoesNotAgree) {
    start();
    test::put(addresses::objectNumber, +[](uint32_t *out) { *out = 0; });
    {
        const ScriptScope script;
        CHECK(!script);
        CHECK(isClean());
    }
    CHECK(isClean());
}

TEST(leavesAVariableThatIsInUse) {
    start();
    test::put(addresses::objectNumber, +[](uint32_t *out) { *out = 0; });
    variables[right] = 9;
    {
        const ScriptScope script;
        CHECK(!script);
    }
    CHECK_EQUAL(variables[right], 9U);
}

TEST(leavesARunningScriptAlone) {
    start();
    test::put(addresses::objectNumber, +[](uint32_t *out) { *out = 77; });
    {
        const ScriptScope script;
        CHECK(static_cast<bool>(script));
    }
    CHECK(isClean());
}

TEST(takesTheMainScriptWhileAnotherRuns) {
    alignas(8) static uintptr_t running[2];
    start();
    running[1] = reinterpret_cast<uintptr_t>(newer);
    variables[right] = reinterpret_cast<uintptr_t>(running);
    CHECK_EQUAL(runningScript(), 258U);
    {
        const ScriptScope script(ScriptScope::Which::Main);
        CHECK(static_cast<bool>(script));
        CHECK_EQUAL(runningScript(), 52U);
    }
    CHECK_EQUAL(runningScript(), 258U);
    variables[right] = 0;
    CHECK(isClean());
}
