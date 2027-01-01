#include "check.hpp"
#include "fake_gfx.hpp"
#include "fake_natives.hpp"
#include "game.hpp"
#include "menu.hpp"

#include "core/own_pictures.hpp"
#include "core/preview.hpp"
#include "ol/ol.hpp"

using namespace ol;

namespace {

StationBox &box() {
    return test::game.host.shared->music.stations;
}

void addStation(const char *name, uint32_t songs, uint32_t picture) {
    StationBox::Station &station = box().stations[box().count++];
    TextWriter(station.name).append(name);
    station.songCount = songs;
    station.picture = picture;
}

struct GameImage {
    struct Texture {
        uint32_t width;
        uint32_t height;
        uint64_t pitch;
        uint64_t size;
        uint8_t *data;
    };

    uint8_t start[0x38];
    const Texture *texture;
};

uint8_t pixels[StationBox::pictureSide * StationBox::pictureSide * 4];
GameImage image;

void *makeImage(uint64_t /*a*/, uint64_t /*b*/, const uint32_t *size, uint64_t /*c*/, uint64_t /*d*/, uint64_t /*e*/) {
    static GameImage::Texture texture;
    texture = {size[0], size[1], uint64_t{size[0]} * 4, sizeof pixels, pixels};
    image.texture = &texture;
    return &image;
}

/* The places where the game looks for a texture and shows it. */
struct Lookups {
    uint8_t places[4] = {};
    CodeHookBox::Request *made = test::game.host.shared->codeHooks.requests;
    CodeHookBox::Request *sizeOf = made + 1;
    CodeHookBox::Request *widgetSize = made + 2;
    CodeHookBox::Request *widgetUpdate = made + 3;

    Lookups() {
        test::put(addresses::textureImageMade, &places[0]);
        test::put(addresses::textureSizeOf, &places[1]);
        test::put(addresses::imageWidgetSize, &places[2]);
        test::put(addresses::imageWidgetUpdate, &places[3]);
        test::put(addresses::gfxCreateImage, makeImage);
        Music::lendPictures();
        CHECK_EQUAL(made->place, reinterpret_cast<uint64_t>(&places[0]));
        CHECK_EQUAL(sizeOf->place, reinterpret_cast<uint64_t>(&places[1]));
        CHECK_EQUAL(widgetSize->place, reinterpret_cast<uint64_t>(&places[2]));
        CHECK_EQUAL(widgetUpdate->place, reinterpret_cast<uint64_t>(&places[3]));
    }

    static bool goesOn(const CodeHookBox::Request *request, Registers &registers) {
        return reinterpret_cast<CodeHook::Routine *>(request->routine)(registers) == CodeHook::Next::GoOn;
    }
};

struct TextureAnswer {
    float size[2] = {};
    bool isKnown = false;
    bool isLoaded = false;

    Registers registersFor(uint64_t name) {
        return {.r8 = reinterpret_cast<uint64_t>(&isLoaded),
                .rdi = reinterpret_cast<uint64_t>(size),
                .rsi = name,
                .rcx = reinterpret_cast<uint64_t>(&isKnown)};
    }
};

struct ImageWidget {
    uint8_t start[0x188];
    uint64_t dictionary;
    uint32_t texture;
    uint32_t unused;
    uint64_t streamed;
};

} // namespace

TEST(findsThePictureOfAStationByItsUrl) {
    test::start();
    addStation("", 2, 0);
    addStation("Jazz", 1, 0x80000001);
    CHECK_EQUAL(Music::stationPicture(0), 0U);
    const uint64_t name = Music::stationPicture(1);
    CHECK(isOwnPicture(name));
    CHECK(!isOwnPicture(0));
    CHECK(!isOwnPicture(0x80000001));

    const std::string url = ownPictureUrl(name).text();
    CHECK_EQUAL(url, "img://" + std::to_string(name) + "/-2147483647");
    const Picture picture = ownPictureAt(url.c_str());
    CHECK(picture.data == box().pictures[1]);
    CHECK_EQUAL(picture.width, int32_t{StationBox::pictureSide});
    CHECK(ownPictureAt(("img://" + std::to_string(name) + "/5").c_str()).data != nullptr);
    CHECK(ownPictureAt(("img://" + std::to_string(name)).c_str()).data == nullptr);
    CHECK(ownPictureAt("img://0/5").data == nullptr);
    CHECK(ownPictureAt("").data == nullptr);
    box().stations[1].picture = 3;
    CHECK(ownPictureAt(url.c_str()).data == nullptr);
}

TEST(showsAnOwnPictureOnTheCard) {
    test::start();
    addStation("Jazz", 1, 5);
    test::noCarPicture = {.name = Music::stationPicture(0)};
    test::openMenu();
    CHECK(test::choose("Pictures"));
    CHECK_EQUAL(ownPreview(), 0U);
    test::select("No car");
    CHECK(isPreviewVisible());
    CHECK_EQUAL(ownPreview(), Music::stationPicture(0));
    CHECK_EQUAL(fakeGfx.url, ownPictureUrl(ownPreview()).text());
    CHECK(fake::drawTextureCalls.empty());
    const int32_t loads = fakeGfx.loads;
    test::frames(5);
    CHECK_EQUAL(fakeGfx.loads, loads);

    box().stations[0].picture = 6; /* another file */
    test::noCarPicture = {.name = Music::stationPicture(0)};
    test::frame();
    CHECK_EQUAL(fakeGfx.url, ownPictureUrl(ownPreview()).text());
    CHECK_EQUAL(fakeGfx.loads, loads + 1);
    test::noCarPicture = {};
    test::frame();
    CHECK(!isPreviewVisible());
}

TEST(tellsTheGameHowLargeAnOwnPictureIs) {
    test::start();
    addStation("Jazz", 1, 5);
    const Lookups lookups;
    TextureAnswer answer;
    Registers registers = answer.registersFor(Music::stationPicture(0));
    CHECK(Lookups::goesOn(lookups.sizeOf, registers)); /* it could not draw it yet */
    CHECK(!answer.isKnown);

    lookups.made->state = CodeHookBox::State::Installed;
    CHECK(!Lookups::goesOn(lookups.sizeOf, registers));
    CHECK(answer.isKnown && answer.isLoaded);
    CHECK_EQUAL(answer.size[0], float{StationBox::pictureSide});
    CHECK_EQUAL(answer.size[1], float{StationBox::pictureSide});

    for (const uint64_t name : {uint64_t{0}, uint64_t{5}, ownPictureName(6)}) {
        TextureAnswer other;
        registers = other.registersFor(name);
        CHECK(Lookups::goesOn(lookups.sizeOf, registers));
        CHECK(!other.isKnown);
    }
}

TEST(givesTheGameAnImageOfAnOwnPicture) {
    test::start();
    addStation("Jazz", 1, 5);
    box().pictures[0][0] = 0x12;
    box().pictures[0][2] = 0x56;
    const Lookups lookups;
    Registers registers = {.r13 = Music::stationPicture(0)};
    CHECK(Lookups::goesOn(lookups.made, registers));
    CHECK_EQUAL(registers.rax, reinterpret_cast<uint64_t>(&image));
    CHECK_EQUAL(pixels[0], 0x12);
    CHECK_EQUAL(pixels[2], 0x56);
    CHECK_EQUAL(pixels[3], 255);

    registers.rax = 7; /* one of its own */
    CHECK(Lookups::goesOn(lookups.made, registers));
    CHECK_EQUAL(registers.rax, 7U);
    registers = {.r13 = 0x8d2f'0011'2233'4455};
    CHECK(Lookups::goesOn(lookups.made, registers));
    CHECK_EQUAL(registers.rax, 0U);
}

TEST(showsAnOwnPictureWhereTheGameStreamsOne) {
    test::start();
    addStation("Jazz", 1, 5);
    const Lookups lookups;
    const uint64_t name = Music::stationPicture(0);
    for (const CodeHookBox::Request *hook : {lookups.widgetSize, lookups.widgetUpdate}) {
        lookups.made->state = CodeHookBox::State::Installed;
        lookups.sizeOf->state = CodeHookBox::State::Asked;
        ImageWidget widget = {.streamed = name};
        Registers registers = {.rdi = reinterpret_cast<uint64_t>(&widget)};
        CHECK(Lookups::goesOn(hook, registers)); /* it could not draw it yet */
        CHECK_EQUAL(widget.streamed, name);
        CHECK_EQUAL(widget.dictionary, 0U);

        lookups.sizeOf->state = CodeHookBox::State::Installed;
        CHECK(Lookups::goesOn(hook, registers));
        CHECK_EQUAL(widget.dictionary, name);
        CHECK_EQUAL(widget.texture, 5U);
        CHECK_EQUAL(widget.streamed, 0U);
        CHECK(Lookups::goesOn(hook, registers));
        CHECK_EQUAL(widget.dictionary, name);

        widget.streamed = 0x8d2f'0011'2233'4455; /* one of the game, in the same place */
        CHECK(Lookups::goesOn(hook, registers));
        CHECK_EQUAL(widget.streamed, 0x8d2f'0011'2233'4455);
        CHECK_EQUAL(widget.dictionary, 0U);
        CHECK_EQUAL(widget.texture, 0U);
    }
}

TEST(leavesTheOtherPicturesOfTheGameAlone) {
    test::start();
    addStation("Jazz", 1, 5);
    const Lookups lookups;
    lookups.made->state = CodeHookBox::State::Installed;
    lookups.sizeOf->state = CodeHookBox::State::Installed;
    ImageWidget widget = {.dictionary = 7, .texture = 8, .streamed = 9};
    Registers registers = {.rdi = reinterpret_cast<uint64_t>(&widget)};
    CHECK(Lookups::goesOn(lookups.widgetUpdate, registers));
    CHECK_EQUAL(widget.dictionary, 7U);
    CHECK_EQUAL(widget.texture, 8U);
    CHECK_EQUAL(widget.streamed, 9U);

    widget = {.streamed = ownPictureName(6)}; /* not there any more */
    CHECK(Lookups::goesOn(lookups.widgetUpdate, registers));
    CHECK_EQUAL(widget.streamed, ownPictureName(6));
    CHECK_EQUAL(widget.dictionary, 0U);
}

TEST(tellsAboutTheStationsOfThePlayer) {
    test::start();
    CHECK_EQUAL(Music::stationCount(), 0);
    CHECK_EQUAL(Music::stationName(0), "");
    addStation("", 2, 0);
    addStation("Jazz", 1, 0);
    CHECK_EQUAL(Music::stationCount(), 2);
    CHECK_EQUAL(Music::stationName(1), "Jazz");
    CHECK_EQUAL(Music::songCountOf(0), 2);
    CHECK_EQUAL(Music::songCountOf(2), 0);

    const MusicBox::Wanted &wanted = test::game.host.shared->music.wanted;
    Music::chooseStation(0);
    Music::chooseStation(2);
    CHECK(!Music::isReadingFolder());
    Music::chooseStation(1);
    CHECK_EQUAL(Music::station(), 1);
    CHECK(Music::isReadingFolder());
    CHECK_EQUAL(wanted.stations, 0U);
    Music::readFolder();
    CHECK_EQUAL(wanted.stations, 1U);
    CHECK_EQUAL(wanted.list, 2U);
}
