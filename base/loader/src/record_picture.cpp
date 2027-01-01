#include "ol_loader/record_picture.hpp"

#include <algorithm>
#include <array>
#include <cmath>

namespace ol::loader {

namespace {

using Color = std::array<float, 3>;

constexpr Color top = {0x5A, 0x2A, 0x55};
constexpr Color bottom = {0x24, 0x12, 0x2A};
constexpr Color vinyl = {0x12, 0x0A, 0x16};
constexpr Color shine = {0x6B, 0x50, 0x6C};
constexpr Color label = {0xF5, 0x8A, 0x6C};
constexpr Color labelRing = {0xFF, 0xCD, 0xB8};

Color mix(const Color &from, const Color &to, float part) {
    Color mixed = {};
    for (size_t i = 0; i < mixed.size(); i++) {
        mixed[i] = std::lerp(from[i], to[i], part);
    }
    return mixed;
}

/* The picture is 2 wide and 2 high, with 0 in the middle. */
Color colorAt(float x, float y, float pixel) {
    constexpr float grooves = 9;
    constexpr float grooveStart = 0.36F;
    constexpr float edge = 0.8F;
    const float distance = std::hypot(x, y);
    const auto inside = [&](float radius) { return std::clamp(((radius - distance) / pixel) + 0.5F, 0.0F, 1.0F); };

    const Color background = mix(top, bottom, (y + 1) / 2);
    /* The light falls on two opposite sides, as on a real one. */
    const float light = std::pow(std::abs(std::sin(std::atan2(y, x) + 0.6F)), 10.0F);
    const float groove = std::abs(std::sin((distance - grooveStart) / (edge - grooveStart) * grooves * 3.1416F));
    const Color disc = mix(vinyl, shine, (0.12F + (0.75F * light)) * (0.35F + (0.65F * groove)));

    Color color = mix(background, disc, inside(edge));
    color = mix(color, vinyl, inside(grooveStart));
    color = mix(color, label, inside(0.32F));
    color = mix(color, labelRing, inside(0.12F));
    return mix(color, vinyl, inside(0.05F));
}

} // namespace

std::vector<uint8_t> recordPicture(uint32_t side) {
    std::vector<uint8_t> pixels;
    pixels.reserve(size_t{side} * side * 3);
    const float pixel = 2.0F / static_cast<float>(side);
    const auto place = [pixel](uint32_t number) { return ((static_cast<float>(number) + 0.5F) * pixel) - 1; };
    for (uint32_t y = 0; y < side; y++) {
        for (uint32_t x = 0; x < side; x++) {
            for (const float light : colorAt(place(x), place(y), pixel)) {
                pixels.push_back(static_cast<uint8_t>(std::lround(light)));
            }
        }
    }
    return pixels;
}

} // namespace ol::loader
