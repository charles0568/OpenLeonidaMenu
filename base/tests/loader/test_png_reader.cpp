#include "check.hpp"

#include "ol_loader/inflate.hpp"
#include "ol_loader/picture_fit.hpp"
#include "ol_loader/png_reader.hpp"

#include <algorithm>
#include <fstream>
#include <iterator>
#include <string>

using namespace ol::loader;

namespace {

std::string fileOf(const std::string &name) {
    std::ifstream file("base/tests/loader/" + name, std::ios::binary);
    return {std::istreambuf_iterator<char>(file), {}};
}

PictureFile read(std::string_view bytes) {
    return readPng({reinterpret_cast<const uint8_t *>(bytes.data()), bytes.size()});
}

std::string problemOf(std::string_view bytes) {
    const PictureFile file = read(bytes);
    return file.problem ? file.problem : "none";
}

void putNumber(std::string &bytes, size_t place, uint32_t number) {
    for (size_t i = 0; i < 4; i++) {
        bytes[place + i] = static_cast<char>(number >> (24 - (8 * i)));
    }
}

/* Makes the checksums right again, as somebody who wants to do harm would. */
std::string withRightChecksums(std::string bytes) {
    size_t place = 8;
    while (place + 12 <= bytes.size()) {
        size_t length = 0;
        for (size_t i = 0; i < 4; i++) {
            length = (length << 8U) | static_cast<uint8_t>(bytes[place + i]);
        }
        if (length > bytes.size() - place - 12) {
            break;
        }
        putNumber(bytes, place + 8 + length, checksum(std::string_view(bytes).substr(place + 4, 4 + length)));
        place += 12 + length;
    }
    return bytes;
}

/* The header starts after the signature, a length and a name. */
constexpr size_t headerAt = 16;

std::string withHeader(size_t place, uint8_t value) {
    std::string bytes = fileOf("rgb.png");
    bytes[headerAt + place] = static_cast<char>(value);
    return withRightChecksums(bytes);
}

Image plainImage(uint32_t width, uint32_t height, const Color &color) {
    return {.width = width, .height = height, .pixels = std::vector<Color>(size_t{width} * height, color)};
}

} // namespace

TEST(readsAllKindsOfPng) {
    const PictureFile rgb = read(fileOf("rgb.png"));
    const PictureFile rgba = read(fileOf("rgba.png"));
    const PictureFile palette = read(fileOf("palette.png"));
    constexpr Color colors[] = {{255, 0, 0, 255}, {0, 255, 0, 128}, {0, 0, 255, 255}};
    for (const PictureFile *file : {&rgb, &rgba, &palette}) {
        CHECK(!file->problem);
        CHECK_EQUAL(file->image.width, 32U);
        CHECK_EQUAL(file->image.height, 25U);
        CHECK_EQUAL(file->image.pixels.size(), 32U * 25U);
    }
    bool areSame = true;
    for (uint32_t y = 0; y < 25; y++) {
        for (uint32_t x = 0; x < 32; x++) {
            const size_t place = (y * 32) + x;
            const Color color = {static_cast<uint8_t>(x * 8), static_cast<uint8_t>(y * 10), static_cast<uint8_t>(x * y),
                                 255};
            Color clear = color;
            clear[3] = static_cast<uint8_t>(255 - x);
            areSame = areSame && rgb.image.pixels[place] == color && rgba.image.pixels[place] == clear &&
                      palette.image.pixels[place] == colors[(x + y) % 3];
        }
    }
    CHECK(areSame);
}

TEST(readsWhatTheLoaderWrites) {
    Image image = plainImage(300, 100, {1, 2, 3, 4});
    image.pixels.back() = {5, 6, 7, 8};
    const PictureFile file = read(writePng(image));
    CHECK(!file.problem);
    CHECK(file.image.pixels == image.pixels);
}

TEST(saysWhyAPngCannotBeUsed) {
    CHECK_EQUAL(problemOf(""), "it is not a PNG file");
    CHECK_EQUAL(problemOf("\xff\xd8\xff\xe0 a photo with the wrong name"), "it is not a PNG file");
    CHECK_EQUAL(problemOf(withHeader(0, 0x7f)), "it has too many pixels");
    CHECK_EQUAL(problemOf(withHeader(6, 0x20)), "it has too many pixels");
    CHECK_EQUAL(problemOf(withHeader(8, 16)), "save it with 8 bits per colour (RGB or RGBA)");
    CHECK_EQUAL(problemOf(withHeader(9, 0)), "save it with 8 bits per colour (RGB or RGBA)");
    CHECK_EQUAL(problemOf(withHeader(12, 1)), "save it without interlacing");
    CHECK_EQUAL(problemOf(withHeader(3, 0)), "the file is damaged");
    CHECK_EQUAL(problemOf(withHeader(3, 33)), "the file is damaged"); /* wider than what is there */
    CHECK_EQUAL(problemOf(withHeader(3, 31)), "the file is damaged");

    std::string both = fileOf("rgb.png");
    putNumber(both, headerAt, 4096);
    putNumber(both, headerAt + 4, 4096); /* each side alone would do */
    CHECK_EQUAL(problemOf(withRightChecksums(both)), "it has too many pixels");
}

/* The tests run with checks for every access outside of an array. */
TEST(survivesBrokenFiles) {
    for (const char *name : {"rgb.png", "rgba.png", "palette.png"}) {
        const std::string whole = fileOf(name);
        for (size_t length = 0; length < whole.size(); length++) {
            CHECK(read(whole.substr(0, length)).problem);
        }
        for (size_t place = 0; place < whole.size(); place++) {
            for (const uint8_t change : {0x01, 0x80, 0xff}) {
                std::string broken = whole;
                broken[place] = static_cast<char>(static_cast<uint8_t>(broken[place]) ^ change);
                CHECK(read(broken).problem);
                const PictureFile file = read(withRightChecksums(broken)); /* some of these are fine */
                CHECK(file.problem || file.image.pixels.size() == size_t{file.image.width} * file.image.height);
            }
        }
    }
}

TEST(unpacksOnlyWhatFitsExactly) {
    /* "aaaaaaaaaa", as Python's zlib packs it. */
    const std::vector<uint8_t> packed = {0x78, 0x9c, 0x4b, 0x4c, 0x84, 0x01, 0x00, 0x14, 0xe1, 0x03, 0xcb};
    std::vector<uint8_t> out(10);
    CHECK(inflate(packed, out));
    CHECK(std::ranges::all_of(out, [](uint8_t letter) { return letter == 'a'; }));
    for (const size_t size : {0U, 9U, 11U}) {
        std::vector<uint8_t> other(size);
        CHECK(!inflate(packed, other));
    }
    CHECK(!inflate({}, out));
    /* A copy from before the start: the first symbol repeats three bytes from one byte back. */
    const std::vector<uint8_t> tooFar = {0x78, 0x9c, 0x03, 0x02, 0x00, 0x00, 0x00, 0x00, 0x00};
    CHECK(!inflate(tooFar, out));
}

TEST(fitsAPictureIntoItsPlace) {
    const std::vector<uint8_t> same =
        fitPicture({.width = 2, .height = 1, .pixels = {{1, 2, 3, 255}, {4, 5, 6, 255}}}, 2, 1, 0);
    CHECK(same == (std::vector<uint8_t>{1, 2, 3, 4, 5, 6}));

    /* A plain picture stays plain in every size, also one that is a single line. */
    for (const auto &[width, height] : {std::pair(1U, 1U), {806U, 218U}, {1612U, 100U}, {3U, 900U}, {1U, 4096U}}) {
        const std::vector<uint8_t> plain = fitPicture(plainImage(width, height, {200, 100, 50, 255}), 80, 21, 0);
        CHECK_EQUAL(plain.size(), 80U * 21U * 3U);
        bool isPlain = true;
        for (size_t i = 0; i < plain.size(); i += 3) {
            isPlain = isPlain && plain[i] == 200 && plain[i + 1] == 100 && plain[i + 2] == 50;
        }
        CHECK(isPlain);
    }

    /* What is too wide is cut off on both sides. */
    Image wide = plainImage(30, 10, {0, 0, 0, 255});
    for (uint32_t y = 0; y < 10; y++) {
        std::fill_n(wide.pixels.begin() + (y * 30) + 10, 10, Color{255, 255, 255, 255});
    }
    const std::vector<uint8_t> middle = fitPicture(wide, 10, 10, 0);
    CHECK_EQUAL(std::ranges::count(middle, 255), 300);

    /* The background is behind it. */
    CHECK(fitPicture(plainImage(1, 1, {255, 255, 255, 0}), 1, 1, 0x0A141E) == (std::vector<uint8_t>{10, 20, 30}));
    CHECK(fitPicture(plainImage(1, 1, {255, 255, 255, 128}), 1, 1, 0)[0] == 128);
}
