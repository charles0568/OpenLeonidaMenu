#include "check.hpp"
#include "fake_gfx.hpp"
#include "fake_natives.hpp"
#include "game.hpp"
#include "menu.hpp"
#include "recorded.hpp"

#include "ol/ol.hpp"

using namespace ol;

namespace {

using Stage = LeaveBox::Stage;

constexpr int32_t enough = 100; /* frames to leave in */

int32_t stops;
int32_t leftHud;
int32_t framesToStop;
bool wasOpenAtStop;

LeaveBox &box() {
    return test::game.host.shared->leave;
}

void start(const char *settings = nullptr) {
    stops = 0;
    leftHud = 0;
    framesToStop = 1;
    test::onStop = [] {
        stops++;
        wasOpenAtStop = isMenuOpen();
        return stops >= framesToStop;
    };
    test::onLeaveHud = [] { leftHud++; };
    test::start(settings);
    test::frames(2);
}

void leave() {
    box().isAsked = 1;
    test::frames(enough);
}

/* What the menu put on the movie's root. */
size_t objectsInHud() {
    return fakeGfx.objects[0].children.size();
}

} // namespace

TEST(staysUntilItIsAskedToLeave) {
    start();
    test::frames(enough);
    CHECK(box().stage == Stage::Here);
    CHECK_EQUAL(stops, 0);
    CHECK(objectsInHud() > 0);
}

TEST(theFeaturesStopFirst) {
    start();
    box().isAsked = 1;
    test::frame();
    CHECK(box().stage == Stage::Leaving);
    CHECK_EQUAL(stops, 1);
    CHECK_EQUAL(leftHud, 0);

    test::frameCalls = 0;
    test::frames(30);
    CHECK_EQUAL(test::frameCalls, 30); /* so that they can undo what they did */
    test::frames(enough);
    CHECK(box().stage == Stage::Gone);
    CHECK_EQUAL(leftHud, 1);
}

TEST(aFeatureCanTakeItsTimeToStop) {
    start();
    framesToStop = 200;
    leave();
    CHECK_EQUAL(leftHud, 0);
    CHECK(box().stage == Stage::Leaving);
    leave();
    leave();
    CHECK(box().stage == Stage::Gone);
    CHECK(stops >= framesToStop);
}

TEST(aFeatureThatNeverStopsIsNotWaitedForWithoutEnd) {
    start();
    framesToStop = 1'000'000;
    for (int32_t i = 0; i < 10; i++) {
        leave();
    }
    CHECK(box().stage == Stage::Gone);
}

TEST(leavesNothingInTheHud) {
    test::useShortcuts(true);
    start();
    test::openMenu();
    test::choose("Pictures");
    CHECK(fakeGfx.keptValues > 0);
    leave();
    CHECK(box().stage == Stage::Gone);
    CHECK_EQUAL(objectsInHud(), 0);
    CHECK_EQUAL(fakeGfx.keptValues, 0);
    CHECK_EQUAL(test::game.blurRequests, 0);
    CHECK_EQUAL(fake::textureReleases, fake::textureRequests);
    test::useShortcuts(false);
}

TEST(leavesInTheMiddleOfAMovement) {
    start();
    test::openMenu();
    test::select("Pictures");
    test::frames(5);
    test::frame(buttons::cross);
    CHECK(test::shows(">Car A<"));
    box().isAsked = 1;
    test::frame();
    CHECK(!test::shows(">Car A<")); /* without fading */
    leave();
    CHECK(box().stage == Stage::Gone);
    CHECK_EQUAL(objectsInHud(), 0);
    CHECK_EQUAL(test::game.blurRequests, 0);
}

TEST(theMenuClosesAndSavesBeforeItStops) {
    test::usePlainSwitch(true);
    start("plain=1");
    test::openMenu();
    test::choose("Inner");
    test::select("Flag");
    test::press(buttons::cross);
    CHECK(test::plainSwitch);
    CHECK(isMenuOpen());
    leave();
    CHECK(!wasOpenAtStop);
    CHECK(!test::plainSwitch);
    CHECK_EQUAL(test::game.saves, 1);
    CHECK(test::game.saved.find("plain=1") != std::string::npos); /* on again in the next build */
    CHECK(test::game.saved.find("flag=0") != std::string::npos);
    test::usePlainSwitch(false);
}

TEST(aMenuThatLeftDoesNothing) {
    start();
    leave();
    test::frameCalls = 0;
    test::backgroundCalls = 0;
    fakeGfx.draws = 0;
    const int32_t saves = test::game.saves;
    test::game.rightStick = {.x = 100, .y = -50};
    CHECK_EQUAL(test::frame(test::openCombo), 0U);
    CHECK_EQUAL(test::game.seenStick.x, 100);
    CHECK_EQUAL(test::game.seenStick.y, -50);
    test::frames(enough);
    CHECK_EQUAL(test::frameCalls, 0);
    CHECK_EQUAL(test::backgroundCalls, 0);
    CHECK_EQUAL(fakeGfx.draws, 0);
    CHECK_EQUAL(test::game.saves, saves);
    CHECK(!isMenuOpen());
}

TEST(theMenuCannotOpenWhileItLeaves) {
    start();
    box().isAsked = 1;
    test::frame();
    test::press(test::openCombo);
    CHECK(!isMenuOpen());
}

TEST(staysWhenItIsNotTheTimeToLeave) {
    start();
    test::game.loading = 1;
    leave();
    CHECK(box().stage == Stage::Here);
    CHECK_EQUAL(stops, 0);

    box().isAsked = 0; /* the loader gave up */
    test::game.loading = 0;
    test::frames(enough);
    CHECK(box().stage == Stage::Here);
    test::openMenu();
    CHECK(isMenuOpen());
}

TEST(waitsForASaveThatIsLoadedMeanwhile) {
    start();
    box().isAsked = 1;
    test::frame();
    test::game.loading = 1;
    test::frames(enough);
    CHECK(box().stage == Stage::Leaving);
    test::game.loading = 0;
    test::frames(2 * enough);
    CHECK(box().stage == Stage::Gone);
}

TEST(leavesWithoutAHudInTheEnd) {
    start();
    box().isAsked = 1;
    test::frame();
    test::game.isHudVisible = false;
    test::frames(enough);
    CHECK(box().stage == Stage::Leaving);
    test::frames(3 * enough);
    CHECK(box().stage == Stage::Gone);
    CHECK_EQUAL(leftHud, 0);
}

TEST(theStationGoesBackToTheGame) {
    start();
    Music::replaceStation(7);
    test::game.host.shared->music.wanted.song = 1;
    leave();
    CHECK(Music::state() == Music::State::Stopped);
}

TEST(aModelThatIsStillLoadingIsReleased) {
    using Release = test::Recorded<natives::modelRelease>;
    start();
    test::Recorded<natives::modelRequest>::use();
    test::Recorded<natives::modelLoaded>::use();
    Release::use();
    test::game.clock = 0; /* the time does not run, so it is not given up */
    box().isAsked = 1;
    test::frame();
    static bool isTold;
    isTold = false;
    CHECK(requestPerson({.model = 5}, [](const Person & /*person*/) { isTold = true; }));
    test::frames(enough);
    CHECK_EQUAL(Release::count, 1);
    CHECK(!isTold);
}
