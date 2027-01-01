#include "ol_loader/song_tags.hpp"

#include <algorithm>
#include <array>
#include <cctype>
#include <optional>
#include <span>
#include <string_view>
#include <utility>
#include <vector>

#include "ol_loader/byte_stream.hpp"
#include "ol_loader/tag_text.hpp"

namespace ol::loader {

namespace {

constexpr size_t mostText = 512;    /* bytes of a title or an artist. The rest is not read */
constexpr int32_t mostParts = 1000; /* of a file or a tag, so that damaged ones come to an end */

/* The first one of each stays. */
void fill(std::string &field, std::string text) {
    if (field.empty()) {
        field = std::move(text);
    }
}

std::string_view textOf(std::span<const uint8_t> bytes) {
    return {reinterpret_cast<const char *>(bytes.data()), bytes.size()};
}

/* With the lowest byte first. */
uint32_t littleNumber(std::span<const uint8_t> bytes) {
    uint32_t number = 0;
    for (size_t i = bytes.size(); i > 0; i--) {
        number = (number << 8U) | bytes[i - 1];
    }
    return number;
}

/* With the highest byte first. */
uint32_t bigNumber(std::span<const uint8_t> bytes) {
    uint32_t number = 0;
    for (const uint8_t byte : bytes) {
        number = (number << 8U) | byte;
    }
    return number;
}

/* The start of a text that has so many bytes. Goes on after all of it. */
std::vector<uint8_t> takeText(ByteStream &in, uint32_t size) {
    std::vector<uint8_t> bytes(std::min<size_t>(size, mostText));
    bytes.resize(in.read(bytes));
    in.skip(size - bytes.size());
    return bytes;
}

/* --- ID3, version 2 -------------------------------------------------------------------------- */

/* Leaves out each zero after a 255, which was put there so that nothing in a tag looks like sound. */
class ZeroFilter {
  public:
    [[nodiscard]] bool keeps(uint8_t byte) {
        const bool isExtra = isAfterHighest_ && byte == 0;
        isAfterHighest_ = byte == 0xff;
        return !isExtra;
    }

  private:
    bool isAfterHighest_ = false;
};

/* A tag with such zeros all over it. Its sizes do not count them, so it has to be read from the start. */
class FilteredPart final : public ByteStream {
  public:
    explicit FilteredPart(FilePart part) : part_(part.part(mostBytes)) {}

    size_t read(std::span<uint8_t> out) override {
        size_t count = 0;
        while (count < out.size()) {
            const auto byte = part_.take<1>();
            if (!byte) {
                break;
            }
            if (filter_.keeps(byte->front())) {
                out[count++] = byte->front();
            }
        }
        return count;
    }

    bool skip(uint64_t count) override {
        std::array<uint8_t, 256> unused = {};
        while (count > 0) {
            const size_t wanted = std::min<uint64_t>(count, unused.size());
            if (read(std::span(unused).first(wanted)) < wanted) {
                return false;
            }
            count -= wanted;
        }
        return true;
    }

  private:
    static constexpr uint64_t mostBytes = 0x40000;

    FilePart part_;
    ZeroFilter filter_;
};

constexpr size_t id3HeaderSize = 10;

/* Seven bits in each byte. Nothing when it is not written this way. */
std::optional<uint32_t> smallBytesNumber(std::span<const uint8_t> bytes) {
    uint32_t number = 0;
    for (const uint8_t byte : bytes) {
        if (byte >= 0x80) {
            return std::nullopt;
        }
        number = (number << 7U) | byte;
    }
    return number;
}

class Id3Tag {
  public:
    /* When a tag starts here, goes on after it. */
    static void read(FilePart &file, SongTags &tags) {
        constexpr uint8_t hasFooter = 0x10;
        FilePart start = file;
        const auto header = start.take<id3HeaderSize>();
        if (!header || !textOf(*header).starts_with("ID3")) {
            return;
        }
        const auto size = smallBytesNumber(std::span(*header).subspan<6>());
        const Id3Tag tag((*header)[3], (*header)[5]);
        if (!size || tag.version_ < 2 || tag.version_ > 4) {
            return;
        }
        file = start;
        const FilePart body = file.part(*size);
        if (tag.version_ == 4 && tag.has(hasFooter)) {
            file.skip(id3HeaderSize);
        }
        tag.readBody(body, tags);
    }

  private:
    struct Frame {
        std::string_view name;
        uint32_t size;
        uint8_t flags;
    };

    /* What the flags of a frame mean, which differs between the versions. */
    struct FrameFlags {
        uint8_t unreadable; /* packed or encrypted */
        uint8_t hasGroup;   /* one more byte at the start */
        uint8_t hasSize;    /* four more bytes */
        uint8_t isFiltered; /* see ZeroFilter */
    };

    static constexpr uint8_t isFiltered = 0x80;
    static constexpr uint8_t hasMoreHeader = 0x40; /* in version 2, that the tag is packed */

    Id3Tag(uint8_t version, uint8_t flags) : version_(version), flags_(flags) {}

    [[nodiscard]] bool has(uint8_t flag) const { return (flags_ & flag) != 0; }

    void readBody(FilePart body, SongTags &tags) const {
        if (version_ == 2 && has(hasMoreHeader)) {
            return;
        }
        if (version_ < 4 && has(isFiltered)) {
            FilteredPart filtered(body);
            if (skipMoreHeader(filtered)) {
                readFrames(filtered, false, tags);
            }
        } else if (skipMoreHeader(body)) {
            /* Some programs write the sizes of version 3 into version 4. Only one kind leads from frame to frame. */
            const bool isPlain = version_ == 4 && !leadsThrough(body, false) && leadsThrough(body, true);
            readFrames(body, isPlain, tags);
        }
    }

    bool skipMoreHeader(ByteStream &in) const {
        if (version_ == 2 || !has(hasMoreHeader)) {
            return true;
        }
        const auto bytes = in.take<4>();
        if (!bytes) {
            return false;
        }
        if (version_ == 3) {
            return in.skip(bigNumber(*bytes));
        }
        const auto size = smallBytesNumber(*bytes); /* with these four */
        return size && *size >= bytes->size() && in.skip(*size - bytes->size());
    }

    [[nodiscard]] size_t nameSize() const { return version_ == 2 ? 3 : 4; }
    [[nodiscard]] size_t frameHeaderSize() const { return version_ == 2 ? 6 : 10; }

    /* The header of a frame. Its name is empty at the end, and nothing when it is not a frame. */
    [[nodiscard]] std::optional<Frame> takeFrame(ByteStream &in, bool isPlain,
                                                 std::array<uint8_t, id3HeaderSize> &header) const {
        const auto isNameLetter = [](char letter) {
            return (letter >= 'A' && letter <= 'Z') || (letter >= '0' && letter <= '9');
        };
        const std::span<uint8_t> bytes = std::span(header).first(frameHeaderSize());
        const std::string_view name = textOf(bytes.first(nameSize()));
        if (in.read(bytes) < bytes.size() || std::ranges::all_of(name, [](char letter) { return letter == '\0'; })) {
            return Frame{};
        }
        const std::span<const uint8_t> sizeBytes = bytes.subspan(nameSize(), nameSize());
        const auto size = version_ == 4 && !isPlain ? smallBytesNumber(sizeBytes) : std::optional(bigNumber(sizeBytes));
        if (!size || !std::ranges::all_of(name, isNameLetter)) {
            return std::nullopt;
        }
        return Frame{.name = name, .size = *size, .flags = version_ == 2 ? uint8_t{0} : bytes.back()};
    }

    [[nodiscard]] bool leadsThrough(FilePart frames, bool isPlain) const {
        std::array<uint8_t, id3HeaderSize> header = {};
        for (int32_t i = 0; i < mostParts; i++) {
            const std::optional<Frame> frame = takeFrame(frames, isPlain, header);
            if (!frame || frame->name.empty()) {
                return frame.has_value();
            }
            if (!frames.skip(frame->size)) {
                return false;
            }
        }
        return true;
    }

    void readFrames(ByteStream &in, bool isPlain, SongTags &tags) const {
        std::array<uint8_t, id3HeaderSize> header = {};
        for (int32_t i = 0; i < mostParts && !tags.isComplete(); i++) {
            const std::optional<Frame> frame = takeFrame(in, isPlain, header);
            if (!frame || frame->name.empty()) {
                return;
            }
            if (frame->name == (version_ == 2 ? "TT2" : "TIT2")) {
                fill(tags.title, takeFrameText(in, *frame));
            } else if (frame->name == (version_ == 2 ? "TP1" : "TPE1")) {
                fill(tags.artist, takeFrameText(in, *frame));
            } else if (!in.skip(frame->size)) {
                return;
            }
        }
    }

    [[nodiscard]] FrameFlags frameFlags() const {
        if (version_ == 4) {
            return {.unreadable = 0x0c, .hasGroup = 0x40, .hasSize = 0x01, .isFiltered = 0x02};
        }
        return {.unreadable = 0xc0, .hasGroup = 0x20, .hasSize = 0, .isFiltered = 0};
    }

    /* The first byte says how the letters are written. */
    std::string takeFrameText(ByteStream &in, const Frame &frame) const {
        std::vector<uint8_t> bytes = takeText(in, frame.size);
        const FrameFlags flags = frameFlags();
        if ((frame.flags & flags.unreadable) != 0) {
            return {};
        }
        if (version_ == 4 && (has(isFiltered) || (frame.flags & flags.isFiltered) != 0)) {
            std::erase_if(bytes, [filter = ZeroFilter()](uint8_t byte) mutable { return !filter.keeps(byte); });
        }
        const size_t before =
            ((frame.flags & flags.hasGroup) != 0 ? 1U : 0U) + ((frame.flags & flags.hasSize) != 0 ? 4U : 0U);
        if (bytes.size() <= before) {
            return {};
        }
        const std::span<const uint8_t> text = std::span(bytes).subspan(before + 1);
        switch (bytes[before]) {
        case 1:
            return readTagText(text, TagEncoding::Utf16);
        case 2:
            return readTagText(text, TagEncoding::Utf16BigEnd);
        default:
            return readTagText(text, TagEncoding::Unknown); /* Latin-1 or UTF-8, and many programs mix them up */
        }
    }

    uint8_t version_;
    uint8_t flags_;
};

/* --- ID3, version 1 -------------------------------------------------------------------------- */

/* The last 128 bytes of a file. */
void readOldId3(BlockFile &file, SongTags &tags) {
    constexpr size_t fieldSize = 30;
    std::array<uint8_t, 128> bytes = {};
    if (file.size() < bytes.size() || file.read(file.size() - bytes.size(), bytes) < bytes.size() ||
        !textOf(bytes).starts_with("TAG")) {
        return;
    }
    const std::span<const uint8_t> fields = std::span(bytes).subspan<3>();
    fill(tags.title, readTagText(fields.first(fieldSize), TagEncoding::Unknown));
    fill(tags.artist, readTagText(fields.subspan(fieldSize, fieldSize), TagEncoding::Unknown));
}

/* --- FLAC and Ogg Vorbis --------------------------------------------------------------------- */

bool isSameWord(std::string_view a, std::string_view b) {
    return std::ranges::equal(a, b, [](char x, char y) {
        return std::toupper(static_cast<uint8_t>(x)) == std::toupper(static_cast<uint8_t>(y));
    });
}

/* A list of texts such as "TITLE=My song", which both kinds have. */
void readComments(ByteStream &in, SongTags &tags) {
    const auto maker = in.take<4>();
    if (!maker || !in.skip(littleNumber(*maker))) {
        return;
    }
    const auto count = in.take<4>();
    for (uint32_t i = 0; count && i < littleNumber(*count) && i < mostParts && !tags.isComplete(); i++) {
        const auto size = in.take<4>();
        if (!size) {
            return;
        }
        const std::vector<uint8_t> comment = takeText(in, littleNumber(*size));
        const std::string_view text = textOf(comment);
        const size_t nameSize = text.find('=');
        if (nameSize == std::string_view::npos) {
            continue;
        }
        const std::string_view name = text.substr(0, nameSize);
        const std::span<const uint8_t> value = std::span(comment).subspan(nameSize + 1);
        if (isSameWord(name, "TITLE")) {
            fill(tags.title, readTagText(value, TagEncoding::Unknown));
        } else if (isSameWord(name, "ARTIST")) {
            fill(tags.artist, readTagText(value, TagEncoding::Unknown));
        }
    }
}

void readFlac(FilePart file, SongTags &tags) {
    constexpr uint8_t isLast = 0x80;
    constexpr uint8_t comments = 4;
    for (int32_t i = 0; i < mostParts; i++) {
        const auto header = file.take<4>();
        if (!header) {
            return;
        }
        FilePart block = file.part(bigNumber(std::span(*header).subspan<1>()));
        const uint8_t kind = header->front();
        if ((kind & ~isLast) == comments) {
            readComments(block, tags);
            return;
        }
        if ((kind & isLast) != 0) {
            return;
        }
    }
}

/* What an Ogg file holds, one packet at a time. A packet can go on over many pages. */
class OggPacket final : public ByteStream {
  public:
    explicit OggPacket(FilePart file) : file_(file) {}

    size_t read(std::span<uint8_t> out) override {
        size_t count = 0;
        while (count < out.size() && hasMore()) {
            const size_t wanted = std::min<size_t>(out.size() - count, left_);
            const size_t now = file_.read(out.subspan(count, wanted));
            if (now == 0) {
                break;
            }
            left_ -= now;
            count += now;
        }
        return count;
    }

    bool skip(uint64_t count) override {
        while (count > 0 && hasMore()) {
            const uint64_t now = std::min<uint64_t>(count, left_);
            if (!file_.skip(now)) {
                return false;
            }
            left_ -= now;
            count -= now;
        }
        return count == 0;
    }

    /* Goes to the start of the next one. */
    bool next() {
        while (hasMore()) {
            if (!file_.skip(left_)) {
                return false;
            }
            left_ = 0;
        }
        const bool isWhole = isLastPiece_;
        isLastPiece_ = false;
        return isWhole;
    }

  private:
    /* Whether the packet has bytes left. They are on the page that is open then. */
    bool hasMore() {
        while (left_ == 0 && !isLastPiece_) {
            if (piece_ == pieceCount_ && !openPage()) {
                return false;
            }
            findPieces();
        }
        return left_ > 0;
    }

    /* Those of the packet on this page. One with less than 255 bytes is its last one. */
    void findPieces() {
        constexpr uint8_t whole = 255;
        while (piece_ < pieceCount_ && !isLastPiece_) {
            const uint8_t size = pieces_[piece_++];
            left_ += size;
            isLastPiece_ = size < whole;
        }
    }

    /* Leaves out those of other streams, such as a video. */
    bool openPage() {
        constexpr size_t serialAt = 14;
        for (; pages_ < mostParts; pages_++) {
            const auto header = file_.take<27>();
            if (!header || !textOf(*header).starts_with("OggS")) {
                return false;
            }
            const uint8_t count = header->back();
            if (file_.read(std::span(pieces_).first(count)) < count) {
                return false;
            }
            const uint32_t serial = littleNumber(std::span(*header).subspan<serialAt, 4>());
            serial_ = pages_ == 0 ? serial : serial_;
            if (serial == serial_) {
                pages_++;
                piece_ = 0;
                pieceCount_ = count;
                return true;
            }
            uint32_t size = 0;
            for (const uint8_t piece : std::span(pieces_).first(count)) {
                size += piece;
            }
            file_.skip(size);
        }
        return false;
    }

    FilePart file_;
    std::array<uint8_t, 255> pieces_ = {}; /* their sizes */
    size_t piece_ = 0;
    size_t pieceCount_ = 0;
    size_t left_ = 0;
    bool isLastPiece_ = false;
    uint32_t serial_ = 0;
    int32_t pages_ = 0;
};

void readOgg(FilePart file, SongTags &tags) {
    using namespace std::string_view_literals;
    OggPacket packet(file);
    const auto first = packet.take<7>();
    if (!first || textOf(*first) != "\x01vorbis"sv || !packet.next()) {
        return;
    }
    const auto second = packet.take<7>();
    if (second && textOf(*second) == "\x03vorbis"sv) {
        readComments(packet, tags);
    }
}

/* --- WAV ------------------------------------------------------------------------------------- */

/* Calls `visit` with the name and the content of each part. One with an odd size has one more byte after it. */
template <typename Visit> void eachChunk(FilePart file, const Visit &visit) {
    for (int32_t i = 0; i < mostParts; i++) {
        const auto header = file.take<8>();
        if (!header) {
            return;
        }
        const uint32_t size = littleNumber(std::span(*header).subspan<4>());
        visit(textOf(std::span(*header).first<4>()), file.part(size));
        file.skip(size % 2);
    }
}

void readWave(FilePart file, SongTags &tags) {
    SongTags others; /* of the older kind, which cannot say how its letters are written */
    eachChunk(file, [&](std::string_view name, FilePart chunk) {
        if (name == "id3 " || name == "ID3 ") {
            Id3Tag::read(chunk, tags);
            return;
        }
        const auto kind = name == "LIST" ? chunk.take<4>() : std::nullopt;
        if (!kind || textOf(*kind) != "INFO") {
            return;
        }
        eachChunk(chunk, [&others](std::string_view field, FilePart value) {
            if (field == "INAM") {
                fill(others.title, readTagText(takeText(value, mostText), TagEncoding::Unknown));
            } else if (field == "IART") {
                fill(others.artist, readTagText(takeText(value, mostText), TagEncoding::Unknown));
            }
        });
    });
    fill(tags.title, others.title);
    fill(tags.artist, others.artist);
}

} // namespace

/* By what is in the file, as the name may be wrong. */
SongTags readSongTags(const std::string &path) {
    BlockFile file(path);
    SongTags tags;
    FilePart rest(file);
    Id3Tag::read(rest, tags); /* FLAC files can have one too */
    FilePart content = rest;
    const auto start = content.take<4>();
    const std::string_view kind = start ? textOf(*start) : std::string_view();
    if (kind == "fLaC") {
        readFlac(content, tags);
    } else if (kind == "OggS") {
        readOgg(rest, tags);
    } else if (kind == "RIFF") {
        content.skip(8);
        readWave(content, tags);
    } else if (!tags.isComplete()) {
        readOldId3(file, tags);
    }
    return tags;
}

} // namespace ol::loader
