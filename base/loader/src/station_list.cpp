#include "ol_loader/station_list.hpp"

#include <algorithm>
#include <cstddef>
#include <optional>
#include <string_view>

#include <sys/stat.h>

#include "ol/text.hpp"
#include "ol_loader/files.hpp"
#include "ol_loader/jpeg_reader.hpp"
#include "ol_loader/log.hpp"
#include "ol_loader/picture_fit.hpp"
#include "ol_loader/png_reader.hpp"
#include "ol_loader/record_picture.hpp"
#include "ol_loader/song.hpp"

namespace ol::loader {

namespace {

bool isPictureName(std::string_view name) {
    constexpr std::string_view endings[] = {".png", ".jpg", ".jpeg"};
    return std::ranges::any_of(endings, [name](std::string_view ending) {
        const std::string_view end = name.substr(name.size() - std::min(name.size(), ending.size()));
        return !comesBefore(end, ending) && !comesBefore(ending, end);
    });
}

constexpr uint32_t recordNumber = 1; /* of the picture for stations that have none */

/* Another one for another file and when the file changes, and never 0. The game may keep a picture by it. */
uint32_t numberOf(const std::string &path) {
    struct stat status = {};
    if (path.empty() || stat(path.c_str(), &status) != 0) {
        return recordNumber;
    }
    const std::string all =
        path + "/" + std::to_string(status.st_size) + "/" + std::to_string(static_cast<int64_t>(status.st_mtime));
    return std::max(checksum(all), recordNumber + 1);
}

} // namespace

std::vector<StationFolder> stationsIn(const std::string &folder) {
    std::vector<StationFolder> stations;
    const auto add = [&stations](const std::string &name, const std::string &path) {
        if (const size_t count = songsIn(path).size(); count > 0) {
            stations.push_back({.name = name, .path = path, .songCount = static_cast<uint32_t>(count)});
        }
    };
    add("", folder);
    for (const std::string &name : foldersIn(folder)) {
        add(name, folder + "/" + name);
    }
    return stations;
}

std::string pictureIn(const std::string &folder) {
    const std::vector<std::string> names = namesIn(folder);
    const auto name = std::ranges::find_if(names, isPictureName);
    return name != names.end() ? folder + "/" + *name : "";
}

StationPicture readStationPicture(const std::string &path) {
    constexpr off_t mostBytes = 0x800000;
    constexpr uint32_t background = 0x000000;
    constexpr uint32_t side = StationBox::pictureSide;
    const std::optional<std::string> file = readSmallFile(path, mostBytes);
    if (!file) {
        return {.pixels = {}, .problem = "it cannot be read or is larger than 8 MB"};
    }
    const Bytes bytes(reinterpret_cast<const uint8_t *>(file->data()), file->size());
    const PictureFile picture = isJpeg(bytes) ? readJpeg(bytes) : readPng(bytes);
    if (picture.problem) {
        return {.pixels = {}, .problem = picture.problem};
    }
    return {.pixels = fitPicture(picture.image, side, side, background), .problem = {}};
}

bool StationList::read() {
    stations_ = stationsIn(folder_);
    if (stations_.size() > StationBox::most) {
        log("music: only the first ", int{StationBox::most}, " of ", stations_.size(), " stations are used");
        stations_.resize(StationBox::most);
    }
    std::array<StationBox::Station, StationBox::most> all = {};
    for (size_t i = 0; i < all.size(); i++) {
        Picture &picture = pictures_[i];
        picture.path = i < stations_.size() ? pictureIn(stations_[i].path) : "";
        picture.wanted = i < stations_.size() ? numberOf(picture.path) : 0;
        picture.shown = picture.shown == picture.wanted ? picture.shown : 0;
        if (i < stations_.size()) {
            copyText(all[i].name, stations_[i].name.c_str());
            all[i].songCount = stations_[i].songCount;
            all[i].picture = picture.shown;
        }
    }
    const auto count = static_cast<uint32_t>(stations_.size());
    const bool isTold = process_.write(box_ + offsetof(StationBox, stations), bytesOf(all)) &&
                        process_.write(box_ + offsetof(StationBox, count), bytesOf(count));
    if (isTold) {
        log("music: ", count, " stations in ", folder_);
    }
    return isTold;
}

void StationList::pollPictures() {
    const auto next =
        std::ranges::find_if(pictures_, [](const Picture &picture) { return picture.shown != picture.wanted; });
    if (next == pictures_.end()) {
        return;
    }
    const auto place = static_cast<size_t>(next - pictures_.begin());
    StationPicture picture;
    if (next->wanted != recordNumber) {
        picture = readStationPicture(next->path);
    }
    if (!picture.problem.empty()) {
        log("music: ", next->path, " is not used: ", picture.problem);
    }
    if (picture.pixels.empty()) {
        next->wanted = recordNumber;
        picture.pixels = recordPicture(StationBox::pictureSide);
    }
    const uint64_t pictureAt = box_ + offsetof(StationBox, pictures) + (place * StationBox::pictureSize);
    const bool isUsed = process_.write(pictureAt, picture.pixels) && writeNumber(place, next->wanted);
    next->wanted = isUsed ? next->wanted : 0;
    next->shown = next->wanted;
}

bool StationList::writeNumber(size_t place, uint32_t number) const {
    const size_t stationAt = offsetof(StationBox, stations) + (place * sizeof(StationBox::Station));
    return process_.write(box_ + stationAt + offsetof(StationBox::Station, picture), bytesOf(number));
}

const std::string &StationList::folderOf(uint32_t place) const {
    return place < stations_.size() ? stations_[place].path : folder_;
}

} // namespace ol::loader
