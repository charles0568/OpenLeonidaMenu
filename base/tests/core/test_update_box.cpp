#include "check.hpp"
#include "game.hpp"

#include "core/host.hpp"
#include "core/shared.hpp"
#include "ol/theme.hpp"
#include "ol/update.hpp"
#include "ol_version.hpp"

using namespace ol;

namespace {

constexpr int32_t own = versionNumber(version::menu);
constexpr int32_t higher = 999'000'001;

const UpdateBox &box() {
    return host()->shared->update;
}

/* Whether the menu speaks of a newer version when the loader has this answer. */
bool isNews(int32_t newest) {
    test::start();
    test::game.newestVersion = newest;
    test::frame();
    return hasNewerVersion();
}

} // namespace

TEST(looksForANewVersionUntilThePlayerSwitchesItOff) {
    test::start();
    test::game.newestVersion = higher;
    test::frame();
    CHECK(config.updateCheck);
    CHECK_EQUAL(uint32_t{box().isWanted}, 1U);
    CHECK_EQUAL(newestVersion(), higher);
    CHECK(hasNewerVersion());
    config.updateCheck = false;
    CHECK_EQUAL(newestVersion(), newest::notAsked);
    CHECK(!hasNewerVersion());
    test::frame();
    CHECK_EQUAL(uint32_t{box().isWanted}, 0U);
}

TEST(neverAsksWhenItIsSwitchedOffInTheSettings) {
    test::start("update_check=0\n");
    CHECK_EQUAL(uint32_t{box().isWanted}, 0U);
    test::frame();
    CHECK_EQUAL(uint32_t{box().isWanted}, 0U);
}

TEST(onlyAHigherVersionIsNews) {
    CHECK(isNews(higher));
    CHECK(!isNews(own));
    CHECK(!isNews(1));
    for (const int32_t none :
         {newest::notKnownYet, newest::notReached, newest::noAnswer, newest::noVersion, newest::notAsked}) {
        CHECK(!isNews(none));
    }
}
