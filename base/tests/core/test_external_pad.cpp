#include "check.hpp"
#include "game.hpp"

#include "core/external_pad.hpp"
#include "core/host.hpp"
#include "ol/theme.hpp"

using namespace ol;

namespace {

ExternalPadBox &box() {
    return host()->shared->externalPad;
}

/* A program holds this down. */
void connect(const ExternalPadBox::State &state) {
    test::start();
    config.externalInput = true;
    test::frame();
    box().state = state;
}

GamePad read(GamePad pad = {.leftX = 128, .leftY = 128, .rightX = 128, .rightY = 128, .isConnected = true},
             int32_t id = 1) {
    box().beat++;
    ol_core_external_pad(&pad, id);
    return pad;
}

constexpr ExternalPadBox::State running = {
    .buttons = buttons::cross | buttons::r2,
    .leftX = 128,
    .leftY = 0,
    .rightX = 200,
    .rightY = 128,
    .r2 = 255,
    .isConnected = true,
};

} // namespace

TEST(theExternalPadIsAddedToTheRealOne) {
    connect(running);
    const GamePad pad = read({.buttons = buttons::l1,
                              .leftX = 140,
                              .leftY = 128,
                              .rightX = 0,
                              .rightY = 128,
                              .l2 = 90,
                              .isConnected = true});
    CHECK_EQUAL(pad.buttons, buttons::l1 | buttons::cross | buttons::r2);
    CHECK_EQUAL(static_cast<int32_t>(pad.leftX), 128);
    CHECK_EQUAL(static_cast<int32_t>(pad.leftY), 0);
    CHECK_EQUAL(static_cast<int32_t>(pad.rightX), 0); /* the player moves this one further */
    CHECK_EQUAL(static_cast<int32_t>(pad.l2), 90);
    CHECK_EQUAL(static_cast<int32_t>(pad.r2), 255);
}

TEST(theExternalPadWorksWithoutARealOne) {
    connect(running);
    const GamePad pad = read({.buttons = buttons::circle});
    CHECK(pad.isConnected);
    CHECK_EQUAL(pad.buttons, buttons::cross | buttons::r2);
    CHECK_EQUAL(static_cast<int32_t>(pad.rightY), 128);
}

TEST(onlyOneControllerGetsTheExternalPad) {
    connect(running);
    CHECK(read().buttons != 0);
    CHECK_EQUAL(read({.isConnected = true}, 2).buttons, 0U);
    for (int32_t i = 0; i < 200; i++) {
        read({.isConnected = true}, 2);
    }
    CHECK(read({.isConnected = true}, 2).buttons != 0); /* the first one is gone */
}

TEST(theExternalPadLetsGoWithoutTheLoader) {
    connect(running);
    CHECK(read().buttons != 0);
    GamePad pad = {};
    for (int32_t i = 0; i < 300; i++) {
        pad = {.isConnected = true};
        ol_core_external_pad(&pad, 1);
    }
    CHECK_EQUAL(pad.buttons, 0U);
}

TEST(theExternalPadNeedsItsSwitch) {
    connect(running);
    config.externalInput = false;
    test::frame();
    CHECK_EQUAL(box().isAllowed, 0U);
    CHECK_EQUAL(read().buttons, 0U);
    config.otherPrograms = true; /* the HTTP API has its own */
    test::frame();
    CHECK_EQUAL(read().buttons, 0U);
}

TEST(aProgramCanConnectWhileTheGameStandsStill) {
    test::start("external_input=1\n");
    CHECK_EQUAL(box().isAllowed, 0U);
    read({}); /* no frame came yet */
    CHECK_EQUAL(box().isAllowed, 1U);
    box().state = running;
    CHECK(read({}).isConnected);
}

TEST(theExternalPadStaysUntilTheMenuHasLeft) {
    connect(running);
    LeaveBox &leave = host()->shared->leave;
    leave.isAsked = 1;
    test::frames(5);
    CHECK(leave.stage == LeaveBox::Stage::Leaving);
    CHECK(read({}).isConnected); /* or the game would stand still, and the menu could not leave */
    test::frames(200);
    CHECK(leave.stage == LeaveBox::Stage::Gone);
    CHECK(!read({}).isConnected);
}
