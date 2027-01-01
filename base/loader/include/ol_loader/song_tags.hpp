#pragma once

#include <string>

namespace ol::loader {

/* What a song file says about itself. Empty for what it does not say, or what the game cannot show. */
struct SongTags {
    std::string title;
    std::string artist;

    [[nodiscard]] bool isComplete() const { return !title.empty() && !artist.empty(); }
};

/* Reads only a few kilobytes, whatever the size of the file and of the pictures in it. */
SongTags readSongTags(const std::string &path);

} // namespace ol::loader
