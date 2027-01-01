#include "check.hpp"

#include "ol_loader/jpeg_reader.hpp"

#include <algorithm>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <string>

using namespace ol::loader;

namespace {

constexpr uint32_t width = 32;
constexpr uint32_t height = 25;
constexpr const char *names[] = {"plain.jpg", "progressive.jpg", "grey.jpg", "rgb.jpg"};

std::string fileOf(const std::string &name) {
    std::ifstream file("base/tests/loader/" + name, std::ios::binary);
    return {std::istreambuf_iterator<char>(file), {}};
}

PictureFile read(std::string_view bytes) {
    return readJpeg({reinterpret_cast<const uint8_t *>(bytes.data()), bytes.size()});
}

std::string problemOf(std::string_view bytes) {
    const PictureFile file = read(bytes);
    return file.problem ? file.problem : "none";
}

/* The largest difference to the colors that the picture was made with. */
int32_t errorOf(const Image &image, bool isGrey) {
    int32_t most = 0;
    for (uint32_t y = 0; y < height; y++) {
        for (uint32_t x = 0; x < width; x++) {
            const Color &pixel = image.pixels[(y * width) + x];
            const auto red = static_cast<int32_t>(x * 7);
            const auto green = static_cast<int32_t>(y * 9);
            const int32_t grey = ((299 * red) + (587 * green) + (114 * 128)) / 1000;
            const int32_t wanted[] = {isGrey ? grey : red, isGrey ? grey : green, isGrey ? grey : 128};
            for (size_t i = 0; i < 3; i++) {
                most = std::max(most, std::abs(wanted[i] - pixel[i]));
            }
        }
    }
    return most;
}

/* Puts another byte behind the marker that starts the picture. */
std::string withFrame(size_t place, uint8_t value) {
    std::string bytes = fileOf("plain.jpg");
    const size_t frame = bytes.find("\xff\xc0");
    bytes[frame + 2 + place] = static_cast<char>(value);
    return bytes;
}

} // namespace

TEST(readsAllKindsOfJpeg) {
    for (const char *const name : names) {
        const PictureFile file = read(fileOf(name));
        CHECK(!file.problem);
        CHECK_EQUAL(file.image.width, width);
        CHECK_EQUAL(file.image.height, height);
        CHECK_EQUAL(file.image.pixels.size(), size_t{width} * height);
        CHECK(errorOf(file.image, std::string(name) == "grey.jpg") <= 12);
    }
}

TEST(saysWhyAJpegCannotBeUsed) {
    CHECK_EQUAL(problemOf(""), "it is not a JPEG file");
    CHECK_EQUAL(problemOf(fileOf("rgb.png")), "it is not a JPEG file");
    CHECK_EQUAL(problemOf("\xff\xd8\xff"), "the file is cut off");
    CHECK_EQUAL(problemOf(withFrame(3, 0x20)), "it has too many pixels");
    CHECK_EQUAL(problemOf(withFrame(5, 0x20)), "it has too many pixels");
    CHECK_EQUAL(problemOf(withFrame(2, 12)), "save it as an ordinary JPEG in RGB");
    CHECK_EQUAL(problemOf(withFrame(7, 4)), "save it as an ordinary JPEG in RGB");
    CHECK_EQUAL(problemOf(withFrame(9, 0)), "the file is damaged");
    std::string packedOtherwise = fileOf("plain.jpg");
    packedOtherwise[packedOtherwise.find("\xff\xc0") + 1] = '\xc9';
    CHECK_EQUAL(problemOf(packedOtherwise), "save it as an ordinary JPEG in RGB");
}

/* The tests run with checks for every access outside of an array. */
TEST(survivesBrokenJpegs) {
    for (const char *const name : names) {
        const std::string whole = fileOf(name);
        for (size_t length = 0; length < whole.size(); length++) {
            CHECK(read(whole.substr(0, length)).problem);
        }
        for (size_t place = 0; place < whole.size(); place++) {
            for (const uint8_t change : {0x01, 0x10, 0x80, 0xff}) {
                std::string broken = whole;
                broken[place] = static_cast<char>(static_cast<uint8_t>(broken[place]) ^ change);
                const PictureFile file = read(broken); /* most of these are fine */
                CHECK(file.problem || file.image.pixels.size() == size_t{file.image.width} * file.image.height);
            }
        }
    }
}
