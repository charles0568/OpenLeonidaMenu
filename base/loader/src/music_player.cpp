#include "ol_loader/music_player.hpp"

#include <algorithm>
#include <cstddef>
#include <utility>

#include <sys/stat.h>

#include "ol/text.hpp"
#include "ol_loader/log.hpp"
#include "ol_loader/song_tags.hpp"

namespace ol::loader {

namespace {

using Name = std::array<char, MusicBox::nameSize>;
static_assert(sizeof(MusicBox::names) == MusicBox::mostSongs * sizeof(Name));

/* The name of a file without its ending. */
Name nameOf(const std::string &file) {
    Name name = {};
    copyText(name.data(), name.size(), file.data(), file.rfind('.'));
    return name;
}

/* What does not fit is left out. */
MusicBox::Tags tagsOf(const std::string &path) {
    const SongTags tags = readSongTags(path);
    MusicBox::Tags out = {};
    copyText(out.title, tags.title.c_str());
    copyText(out.artist, tags.artist.c_str());
    return out;
}

template <typename T> Bytes bytesOfAll(const std::vector<T> &values) {
    return {reinterpret_cast<const uint8_t *>(values.data()), values.size() * sizeof(T)};
}

} // namespace

MusicPlayer::MusicPlayer(const Process &process, uint64_t box, std::string folder)
    : process_(process), box_(box), stations_(process, box + offsetof(MusicBox, stations), std::move(folder)) {
    folder_ = stations_.folderOf(0);
    mkdir(folder_.c_str(), 0777);
}

template <typename T> bool MusicPlayer::write(size_t place, const T &value) const {
    return process_.write(box_ + place, bytesOf(value));
}

void MusicPlayer::poll() {
    const auto wanted = process_.read<MusicBox::Wanted>(box_ + offsetof(MusicBox, wanted));
    if (!wanted) {
        return;
    }
    if (stationsRead_ != wanted->stations) {
        readStations(wanted->stations);
    }
    if (list_ != wanted->list && stationsRead_ == wanted->stations) {
        folder_ = stations_.folderOf(wanted->station);
        readFolder(wanted->list);
    }
    if (answer_.song != wanted->song) {
        start(*wanted);
    }
    if (song_) {
        fill(wanted->framesRead);
    }
    stations_.pollPictures();
}

void MusicPlayer::readStations(uint32_t number) {
    if (stations_.read()) {
        stationsRead_ = number;
    }
}

void MusicPlayer::readFolder(uint32_t number) {
    files_ = songsIn(folder_);
    if (files_.size() > MusicBox::mostSongs) {
        log("music: only the first ", int{MusicBox::mostSongs}, " of ", files_.size(), " songs are used");
        files_.resize(MusicBox::mostSongs);
    }
    std::vector<Name> names(MusicBox::mostSongs);
    std::ranges::transform(files_, names.begin(), nameOf);
    std::vector<MusicBox::Tags> tags(MusicBox::mostSongs);
    std::ranges::transform(files_, tags.begin(),
                           [this](const std::string &file) { return tagsOf(folder_ + "/" + file); });
    const auto count = static_cast<uint32_t>(files_.size());
    if (write(offsetof(MusicBox, songCount), uint32_t{0}) &&
        process_.write(box_ + offsetof(MusicBox, names), bytesOfAll(names)) &&
        process_.write(box_ + offsetof(MusicBox, tags), bytesOfAll(tags)) &&
        write(offsetof(MusicBox, songCount), count) && write(offsetof(MusicBox, list), number)) {
        log("music: ", count, " songs in ", folder_.c_str());
        list_ = number;
    }
}

void MusicPlayer::start(const MusicBox::Wanted &wanted) {
    const uint32_t place = wanted.song & 0xffffU;
    /* After a song that ended, the next one follows without a gap. In any other case the rest is dropped. */
    if (answer_.state != MusicBox::SongState::Ended || place == 0) {
        framesWritten_ = wanted.framesRead;
        static_cast<void>(write(offsetof(MusicBox, framesWritten), framesWritten_));
    }
    song_ = place > 0 && place <= files_.size() ? Song::open(folder_ + "/" + files_[place - 1]) : std::nullopt;
    if (place > 0 && !song_) {
        log("music: cannot play song ", place);
    }
    answer_ = {
        .songStart = framesWritten_,
        .songSeconds = song_ ? song_->seconds() : 0,
        .song = wanted.song,
    };
    tell(song_ || place == 0 ? MusicBox::SongState::Playing : MusicBox::SongState::Failed);
}

void MusicPlayer::fill(uint32_t framesRead) {
    auto ready = static_cast<int32_t>(framesWritten_ - framesRead);
    if (ready < 0) {
        framesWritten_ = framesRead;
        ready = 0;
    }
    std::vector<SoundFrame> frames(MusicBox::ringSize - static_cast<uint32_t>(ready));
    const size_t wanted = frames.size();
    frames.resize(song_->read(frames));
    const bool isWritten = writeFrames(frames);
    if (!isWritten || frames.size() < wanted) {
        song_.reset();
        tell(isWritten ? MusicBox::SongState::Ended : MusicBox::SongState::Failed);
    }
}

/* The ring starts over at its end, so they can be in two parts. */
bool MusicPlayer::writeFrames(std::span<const SoundFrame> frames) {
    const uint32_t place = framesWritten_ % MusicBox::ringSize;
    const size_t first = std::min<size_t>(frames.size(), MusicBox::ringSize - place);
    const auto writePart = [this](size_t at, std::span<const SoundFrame> part) {
        const Bytes bytes(reinterpret_cast<const uint8_t *>(part.data()), part.size_bytes());
        return part.empty() || process_.write(box_ + offsetof(MusicBox, ring) + (at * sizeof(SoundFrame)), bytes);
    };
    if (!writePart(place, frames.first(first)) || !writePart(0, frames.subspan(first))) {
        return false;
    }
    framesWritten_ += static_cast<uint32_t>(frames.size());
    return write(offsetof(MusicBox, framesWritten), framesWritten_);
}

/* The song comes last in the answer, and tells the core that the rest is there. */
void MusicPlayer::tell(MusicBox::SongState state) {
    answer_.state = state;
    static_cast<void>(write(offsetof(MusicBox, answer), answer_));
}

} // namespace ol::loader
