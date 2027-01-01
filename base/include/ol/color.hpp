#pragma once

#include "ol/types.hpp"

namespace ol {

/* What a color is made of. */
struct Channels {
    uint8_t red = 0;
    uint8_t green = 0;
    uint8_t blue = 0;
};

constexpr Channels channelsOf(uint32_t color) {
    return {
        .red = static_cast<uint8_t>(color >> 16U),
        .green = static_cast<uint8_t>(color >> 8U),
        .blue = static_cast<uint8_t>(color),
    };
}

/* A color as people describe it, to change one part of it and keep the others. */
struct Hsv {
    float hue = 0.0F;        /* from 0 up to 360: red, yellow, green, cyan, blue, pink, and red again */
    float saturation = 0.0F; /* from 0 for a grey to 1 */
    float value = 0.0F;      /* from 0 for black to 1 */
};

inline constexpr float wholeHue = 360.0F;

/* Goes on at the other end. */
constexpr float wrapHue(float hue) {
    while (hue < 0.0F) {
        hue += wholeHue;
    }
    while (hue >= wholeHue) {
        hue -= wholeHue;
    }
    return hue;
}

/* A grey has no hue, and gets 0. */
constexpr Hsv hsvOf(uint32_t color) {
    constexpr float sector = 60.0F;
    const Channels channels = channelsOf(color);
    const float red = channels.red;
    const float green = channels.green;
    const float blue = channels.blue;
    const float larger = red > green ? red : green;
    const float smaller = red < green ? red : green;
    const float most = larger > blue ? larger : blue;
    const float range = most - (smaller < blue ? smaller : blue);
    if (range <= 0.0F) {
        return {.value = most / 255.0F};
    }
    float place = 4.0F + ((red - green) / range);
    if (most == red) {
        place = (green - blue) / range;
    } else if (most == green) {
        place = 2.0F + ((blue - red) / range);
    }
    return {.hue = wrapHue(place * sector), .saturation = range / most, .value = most / 255.0F};
}

/* Gives every color back as it was before hsvOf. */
constexpr uint32_t rgbOf(const Hsv &color) {
    constexpr float sector = 60.0F;
    const float place = wrapHue(color.hue) / sector;
    const auto whole = static_cast<int32_t>(place);
    const float part = place - static_cast<float>(whole);
    const auto shade = [&color](float without) {
        return static_cast<uint32_t>((color.value * (1.0F - (color.saturation * without)) * 255.0F) + 0.5F);
    };
    const uint32_t full = shade(0.0F);
    const uint32_t none = shade(1.0F);
    const uint32_t rising = shade(1.0F - part);
    const uint32_t falling = shade(part);
    switch (whole) {
    case 0:
        return rgb(full, rising, none);
    case 1:
        return rgb(falling, full, none);
    case 2:
        return rgb(none, full, rising);
    case 3:
        return rgb(none, falling, full);
    case 4:
        return rgb(rising, none, full);
    default:
        return rgb(full, none, falling);
    }
}

} // namespace ol
