#include "check.hpp"
#include "fake_gfx.hpp"
#include "fake_natives.hpp"
#include "fake_pictures.hpp"
#include "game.hpp"
#include "menu.hpp"

#include "core/panel.hpp"
#include "core/preview.hpp"

using namespace ol;

namespace {

/* The page has Car A, Car B, an item without a picture, and Car C. */
constexpr uint64_t carA = 0xA1;
constexpr uint64_t carB = 0xB1;

void openPictures() {
    test::start();
    test::openMenu();
    CHECK(test::choose("Pictures"));
}

uint64_t lastDrawn() {
    return fake::drawTextureCalls.empty() ? 0 : fake::drawTextureCalls.back().args[1].u;
}

Box pictureBox() {
    return Card(config.theme, Panel(config.theme, 5), pictureFacts().barCount).picture;
}

/* A frame in which the game emptied the list after the tick. */
const fake::DrawList &frameWithoutTick() {
    fake::drawList().count = 0;
    test::game.hud->render(1);
    return fake::drawList();
}

} // namespace

TEST(cardNamesTheItemAndItsPage) {
    openPictures();
    CHECK(isPreviewVisible());
    const size_t onItsRow = fakeGfx.text.find(">Car A<");
    CHECK(onItsRow != std::string::npos);
    CHECK(fakeGfx.text.find(">Car A<", onItsRow + 1) != std::string::npos); /* on the card */
}

TEST(drawsAPictureOnceItIsLoaded) {
    openPictures();
    CHECK(fake::drawTextureCalls.empty());

    fake::loadedTextures.insert(carA);
    test::frame();
    CHECK_EQUAL(fake::drawTextureCalls.size(), 1);
    const std::vector<NativeSlot> &args = fake::drawTextureCalls.at(0).args;
    CHECK_EQUAL(args.size(), 15);
    CHECK_EQUAL(args[0].u, carA);
    CHECK_EQUAL(args[1].u, carA);
    const Box box = pictureBox();
    CHECK_EQUAL(args[3].f, (box.y + (box.height / 2.0F)) / stageHeight);
    CHECK_EQUAL(args[4].f, box.width / stageWidth);
}

TEST(aPictureMayHaveBarsUnderIt) {
    test::onFacts = [](PictureFacts &out) {
        out.addBar("Top speed", "250 km/h", 0.5F);
        out.addBar("Grip", "100", 7.0F);
        TextWriter(out.caption).append("Super cars");
    };
    openPictures();
    fake::loadedTextures.insert(carA);
    test::frame();
    CHECK(test::shows(">Top speed<"));
    CHECK(test::shows(">250 km/h<"));
    CHECK(test::shows(">Super cars<"));
    CHECK_EQUAL(pictureFacts().barCount, 2);
    CHECK_EQUAL(pictureFacts().bars[1].fill, 1.0F);
    const Box box = pictureBox();
    CHECK_EQUAL(fake::drawTextureCalls.back().args[3].f, (box.y + (box.height / 2.0F)) / stageHeight);

    test::select("No car");
    CHECK(!test::shows(">Super cars<"));

    test::select("Car A");
    test::onFacts = nullptr;
    test::frame();
    CHECK(isPreviewVisible());
    CHECK_EQUAL(pictureFacts().barCount, 0);
    CHECK(!test::shows(">Super cars<"));
}

TEST(thereIsRoomForOnlySomeBars) {
    PictureFacts facts;
    for (int32_t i = 0; i <= PictureFacts::mostBars; i++) {
        facts.addBar("Bar", "", -1.0F);
    }
    CHECK_EQUAL(facts.barCount, PictureFacts::mostBars);
    CHECK_EQUAL(facts.bars[0].fill, 0.0F);
}

TEST(aSquarePictureKeepsItsShape) {
    openPictures();
    test::select("Car B");
    fake::loadedTextures.insert(carB);
    test::frame();
    const std::vector<NativeSlot> &args = fake::drawTextureCalls.back().args;
    CHECK_EQUAL(args[4].f * stageWidth, args[5].f * stageHeight);
    const Box box = pictureBox();
    CHECK_EQUAL(args[2].f, (box.x + (box.width / 2.0F)) / stageWidth);
}

TEST(keepsTheOldPictureUntilTheNextIsReady) {
    openPictures();
    fake::loadedTextures.insert(carA);
    test::frame();
    test::select("Car B");
    test::frames(20);
    CHECK_EQUAL(lastDrawn(), carA);
    fake::loadedTextures.insert(carB);
    test::frame();
    CHECK_EQUAL(lastDrawn(), carB);
}

TEST(putsBackAPictureThatTheGameDropped) {
    openPictures();
    CHECK_EQUAL(frameWithoutTick().count, 0); /* nothing is loaded yet */
    fake::loadedTextures.insert(carA);
    test::frame();
    CHECK_EQUAL(fake::drawList().count, 1); /* not twice */
    CHECK_EQUAL(frameWithoutTick().count, 1);
    CHECK_EQUAL(frameWithoutTick().drawings[0][0], carA);

    test::press(test::openCombo);
    test::frames(2); /* it fades out with the menu */
    CHECK_EQUAL(frameWithoutTick().count, 0);
}

TEST(leavesAFullDrawListAlone) {
    openPictures();
    fake::loadedTextures.insert(carA);
    test::frame();
    fake::DrawList &list = fake::drawList();
    list.drawings[0][0] = 1;
    list.count = fake::DrawList::capacity;
    test::game.hud->render(1);
    CHECK_EQUAL(list.count, fake::DrawList::capacity);
}

TEST(anItemWithoutAPictureHasNoCard) {
    openPictures();
    test::select("Car B");
    fake::loadedTextures.insert(carB);
    test::frame();
    test::select("No car");
    CHECK(!isPreviewVisible());
    const size_t drawn = fake::drawTextureCalls.size();
    test::frames(5);
    CHECK_EQUAL(fake::drawTextureCalls.size(), drawn);
}

TEST(releasesEveryTextureItRequested) {
    openPictures();
    CHECK_EQUAL(fake::textureRequests, 2); /* the selected one and its neighbour */
    test::select("Car C");
    CHECK_EQUAL(fake::textureRequests, 3);
    CHECK(fake::textureReleases < 3);

    test::press(test::openCombo);
    CHECK(!isPreviewVisible());
    test::frames(10);
    CHECK_EQUAL(fake::textureReleases, fake::textureRequests);
}

TEST(noPicturesInAnUnknownGameVersion) {
    test::start();
    test::remove(addresses::textureRelease);
    test::openMenu();
    CHECK(test::choose("Pictures"));
    CHECK(!isPreviewVisible());
    CHECK_EQUAL(fake::textureRequests, 0);
}

TEST(picturesCanBeSwitchedOff) {
    openPictures();
    config.theme.showsPictures = false;
    test::frame();
    CHECK(!isPreviewVisible());
}

TEST(aPictureCanHaveTheShapeOfItsTexture) {
    static const detail::GameTexture tall = {.width = 128, .height = 256};
    openPictures();
    test::select("Car C");
    fake::textures[0xC1] = &tall;
    fake::loadedTextures.insert(0xC1);
    test::frame();
    const Box box = pictureBox();
    const std::vector<NativeSlot> &args = fake::drawTextureCalls.back().args;
    CHECK_EQUAL(args[1].u, 0xC1U);
    CHECK_EQUAL(args[4].f, box.height * 0.5F / stageWidth);
    CHECK_EQUAL(args[5].f, box.height / stageHeight);
}

TEST(aPictureThatTheGameDoesNotHaveHasNoCard) {
    test::start();
    const test::FakeTextureFiles files({carB});
    test::openMenu();
    CHECK(test::choose("Pictures"));
    CHECK(!isPreviewVisible());
    test::select("Car B");
    CHECK(isPreviewVisible());
    CHECK_EQUAL(fake::textureRequests, 1);
}
