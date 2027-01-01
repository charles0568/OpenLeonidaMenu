#pragma once

#include <array>
#include <string>
#include <vector>

#include "core/station_box.hpp"
#include "ol_loader/picture.hpp"
#include "ol_loader/process.hpp"

namespace ol::loader {

struct StationFolder {
    std::string name; /* empty for the music folder itself */
    std::string path;
    uint32_t songCount = 0;
};

/* The music folder when it has songs itself, and then each folder in it that has some. */
std::vector<StationFolder> stationsIn(const std::string &folder);

/* The path of the first PNG or JPEG in a folder, or an empty text. */
std::string pictureIn(const std::string &folder);

/* As the menu shows it, or no pixels and the reason in `problem`. */
struct StationPicture {
    std::vector<uint8_t> pixels;
    std::string problem;
};
StationPicture readStationPicture(const std::string &path);

/* Tells the core about the stations, through the StationBox in the game. */
class StationList {
  public:
    StationList(const Process &process, uint64_t box, std::string folder)
        : process_(process), box_(box), folder_(std::move(folder)) {}

    /* Looks for them again. False when the game did not take them. */
    bool read();

    /* Reads one picture, if there is one to read. That can take longer than the rest, so call it after what cannot
     * wait. */
    void pollPictures();

    /* The folder of a station, or the music folder. */
    [[nodiscard]] const std::string &folderOf(uint32_t place) const;

  private:
    /* What a place has in the box, and what it should have. */
    struct Picture {
        uint32_t shown = 0;
        uint32_t wanted = 0;
        std::string path;
    };

    [[nodiscard]] bool writeNumber(size_t place, uint32_t number) const;

    Process process_;
    uint64_t box_;
    std::string folder_;
    std::vector<StationFolder> stations_;
    std::array<Picture, StationBox::most> pictures_ = {};
};

} // namespace ol::loader
