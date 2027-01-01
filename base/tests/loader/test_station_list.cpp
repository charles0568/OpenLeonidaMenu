#include "check.hpp"
#include "wave_file.hpp"

#include "ol_loader/music_player.hpp"
#include "ol_loader/record_picture.hpp"
#include "ol_loader/station_list.hpp"

#include <algorithm>
#include <memory>

using namespace ol;
using namespace ol::loader;

namespace {

/* A music folder with other folders in it. */
struct MusicFolder : SongFolder {
    void add(const std::string &station, std::initializer_list<const char *> songs) const {
        std::filesystem::create_directory(path(station));
        for (const char *const song : songs) {
            write(station + "/" + song, "");
        }
    }

    void copyPicture(const std::string &from, const std::string &to) const {
        std::filesystem::copy_file("base/tests/loader/" + from, path(to));
    }
};

struct Core {
    std::unique_ptr<MusicBox> box = std::make_unique<MusicBox>();
    StationBox &stations = box->stations;

    [[nodiscard]] uint64_t address() const { return reinterpret_cast<uint64_t>(box.get()); }

    [[nodiscard]] bool showsRecord(size_t place) const {
        return stations.stations[place].picture != 0 &&
               std::ranges::equal(stations.pictures[place], recordPicture(StationBox::pictureSide));
    }

    [[nodiscard]] std::string name(size_t place) const { return stations.stations[place].name; }
};

} // namespace

TEST(findsAStationInEachFolder) {
    const MusicFolder folder;
    folder.add("techno", {"a.mp3"});
    folder.add("Jazz", {"a.mp3", "b.FLAC", "notes.txt"});
    folder.add("Empty", {"cover.png"});
    folder.add(".hidden", {"a.mp3"});
    std::vector<StationFolder> stations = stationsIn(folder.path());
    CHECK_EQUAL(stations.size(), 2U);
    CHECK_EQUAL(stations[0].name, "Jazz");
    CHECK_EQUAL(stations[0].songCount, 2U);
    CHECK_EQUAL(stations[1].name, "techno");

    folder.write("Single.wav", "");
    stations = stationsIn(folder.path());
    CHECK_EQUAL(stations.size(), 3U);
    CHECK_EQUAL(stations[0].name, "");
    CHECK_EQUAL(stations[0].songCount, 1U);
    CHECK_EQUAL(stations[0].path, folder.path());
    CHECK(stationsIn(folder.path("nowhere")).empty());
}

TEST(readsThePictureOfAStation) {
    const MusicFolder folder;
    CHECK_EQUAL(pictureIn(folder.path()), "");
    folder.write("b.txt", "");
    folder.write("png", "");
    CHECK_EQUAL(pictureIn(folder.path()), "");
    folder.copyPicture("rgb.png", "z.PNG");
    folder.copyPicture("progressive.jpg", "Cover.JPEG");
    CHECK_EQUAL(pictureIn(folder.path()), folder.path("Cover.JPEG"));

    for (const char *const name : {"z.PNG", "Cover.JPEG"}) {
        const StationPicture picture = readStationPicture(folder.path(name));
        CHECK_EQUAL(picture.problem, "");
        CHECK_EQUAL(picture.pixels.size(), size_t{StationBox::pictureSize});
    }
    folder.copyPicture("plain.jpg", "wrong_name.png");
    CHECK_EQUAL(readStationPicture(folder.path("wrong_name.png")).problem, "");
    folder.write("broken.png", "nothing");
    CHECK_EQUAL(readStationPicture(folder.path("broken.png")).problem, "it is not a PNG file");
    folder.write("large.jpg", std::string(0x800001, 'x'));
    CHECK_EQUAL(readStationPicture(folder.path("large.jpg")).problem, "it cannot be read or is larger than 8 MB");
    folder.add("folder.png", {});
    CHECK_EQUAL(readStationPicture(folder.path("folder.png")).problem, "it cannot be read or is larger than 8 MB");
}

TEST(drawsARecordForAStationWithoutAPicture) {
    constexpr size_t side = 64;
    const std::vector<uint8_t> pixels = recordPicture(side);
    CHECK_EQUAL(pixels.size(), side * side * 3);
    const auto redAt = [&](size_t x, size_t y) { return pixels[((y * side) + x) * 3]; };
    CHECK(redAt(side / 2, side / 2) < 40);        /* the hole */
    CHECK(redAt((side / 2) + 7, side / 2) > 230); /* the label */
    CHECK(redAt((side / 2) + 12, side / 2) < 40);
    CHECK(redAt(0, 0) > redAt(0, side - 1));
}

TEST(tellsTheCoreAboutTheStations) {
    const MusicFolder folder;
    const std::string longName(62, 'x');
    folder.add(longName + "\xc3\xa9t\xc3\xa9", {"a.mp3"});
    folder.add("\xe9\x9f\xb3\xe6\xa5\xbd", {"a.mp3", "b.mp3"});
    folder.copyPicture("rgb.png", "\xe9\x9f\xb3\xe6\xa5\xbd/p.png");
    const Core core;
    MusicPlayer player(Process(1), core.address(), folder.path());
    player.poll();
    CHECK_EQUAL(core.stations.count, 2U);
    CHECK_EQUAL(core.name(0), longName);
    CHECK_EQUAL(core.name(1), "\xe9\x9f\xb3\xe6\xa5\xbd");
    CHECK_EQUAL(core.stations.stations[1].songCount, 2U);
    CHECK_EQUAL(core.box->songCount, 1U);
    player.poll();
    CHECK(core.showsRecord(0));
    CHECK(!core.showsRecord(1));
    const uint32_t picture = core.stations.stations[1].picture;
    CHECK(picture != 0);
    CHECK(picture != core.stations.stations[0].picture);
    CHECK(std::ranges::any_of(core.stations.pictures[1], [](uint8_t light) { return light > 200; }));

    core.box->wanted.station = 1;
    player.poll();
    CHECK_EQUAL(core.box->songCount, 1U); /* not before the list changes */
    core.box->wanted.list++;
    player.poll();
    CHECK_EQUAL(core.box->songCount, 2U);
    CHECK_EQUAL(core.box->list, core.box->wanted.list);
    CHECK_EQUAL(core.stations.stations[1].picture, picture);
}

TEST(readsTheStationsAgainWhenAsked) {
    const MusicFolder folder;
    folder.add("Jazz", {"a.mp3"});
    folder.copyPicture("rgb.png", "Jazz/p.png");
    const Core core;
    MusicPlayer player(Process(1), core.address(), folder.path());
    player.poll();
    const uint32_t first = core.stations.stations[0].picture;

    std::filesystem::remove(folder.path("Jazz/p.png"));
    folder.copyPicture("rgba.png", "Jazz/p.png");
    folder.add("Blues", {"a.mp3"});
    folder.write("Blues/p.jpg", "nothing");
    const auto readAgain = [&] {
        core.box->wanted.stations++;
        core.box->wanted.list++;
        player.poll();
        player.poll();
        player.poll();
    };
    readAgain();
    CHECK_EQUAL(core.stations.count, 2U);
    CHECK_EQUAL(core.name(0), "Blues");
    CHECK(core.showsRecord(0)); /* its file is broken */
    CHECK(core.stations.stations[1].picture != 0);
    CHECK(core.stations.stations[1].picture != first);

    std::filesystem::remove_all(folder.path("Blues"));
    std::filesystem::remove_all(folder.path("Jazz"));
    readAgain();
    CHECK_EQUAL(core.stations.count, 0U);
    CHECK_EQUAL(core.box->songCount, 0U);
    CHECK_EQUAL(core.name(0), "");
}

TEST(usesOnlyAsManyStationsAsThereIsRoomFor) {
    const MusicFolder folder;
    for (char letter = 'a'; letter < 'a' + 12; letter++) {
        folder.add(std::string(1, letter), {"song.wav"});
    }
    const Core core;
    MusicPlayer player(Process(1), core.address(), folder.path());
    player.poll();
    CHECK_EQUAL(core.stations.count, uint32_t{StationBox::most});
    CHECK_EQUAL(core.name(StationBox::most - 1), "h");
}

/* Its file stays open. */
TEST(aSongPlaysOnWhenItsStationIsGone) {
    const MusicFolder folder;
    folder.add("Jazz", {});
    folder.write("Jazz/a.wav", {}, std::vector<int16_t>(size_t{MusicBox::ringSize} * 4, 1000));
    const Core core;
    MusicPlayer player(Process(1), core.address(), folder.path());
    player.poll();
    core.box->wanted.song = (1U << 16U) | 1;
    player.poll();
    CHECK(player.isPlaying());
    std::filesystem::remove_all(folder.path("Jazz"));
    core.box->wanted.stations++;
    core.box->wanted.list++;
    core.box->wanted.framesRead = 4000;
    player.poll();
    CHECK(player.isPlaying());
    CHECK_EQUAL(core.box->framesWritten, 4000 + MusicBox::ringSize);
    core.box->wanted.song = (2U << 16U) | 1;
    player.poll();
    CHECK(core.box->answer.state == MusicBox::SongState::Failed);
}
