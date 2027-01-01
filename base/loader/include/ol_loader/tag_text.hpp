#pragma once

#include <cstdint>
#include <span>
#include <string>

namespace ol::loader {

/* How the letters of a text in a song file are written. */
enum class TagEncoding : uint8_t {
    Unknown,     /* UTF-8 when it can be that, or else that of old Windows programs, which has Latin-1 in it */
    Utf16,       /* the low byte comes first, unless it starts with a mark that says otherwise */
    Utf16BigEnd, /* the high byte comes first, unless it starts with such a mark */
};

/*
 * The text as UTF-8, up to the first zero. Without line breaks, symbols and pictures that the fonts of the game do not
 * have. It is empty when it has letters that they do not have, such as Arabic ones, as only a part of it would be
 * wrong. Chinese, Japanese and Korean stay, as the game has them in some languages.
 */
std::string readTagText(std::span<const uint8_t> bytes, TagEncoding encoding);

} // namespace ol::loader
