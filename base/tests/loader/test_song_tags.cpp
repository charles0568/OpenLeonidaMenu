#include "check.hpp"
#include "wave_file.hpp"

#include "ol_loader/song_tags.hpp"

#include <chrono>
#include <initializer_list>
#include <string>
#include <string_view>
#include <utility>

using namespace ol::loader;
using namespace std::string_literals;

namespace {

/* --- Numbers in files ------------------------------------------------------------------------ */

std::string highFirst(uint32_t number, uint32_t bytes) {
    std::string out;
    for (uint32_t i = bytes; i > 0; i--) {
        out += static_cast<char>((number >> (8 * (i - 1))) & 0xffU);
    }
    return out;
}

std::string lowFirst(uint32_t number, uint32_t bytes = 4) {
    const std::string turned = highFirst(number, bytes);
    return {turned.rbegin(), turned.rend()};
}

std::string smallBytes(uint32_t number) {
    std::string out;
    for (uint32_t shift = 28; shift > 0; shift -= 7) {
        out += static_cast<char>((number >> (shift - 7)) & 0x7fU);
    }
    return out;
}

/* --- ID3 ------------------------------------------------------------------------------------- */

struct Id3 {
    char version = 3;
    char flags = 0;

    [[nodiscard]] std::string frame(const std::string &name, const std::string &content, char frameFlags = 0) const {
        const auto size = static_cast<uint32_t>(content.size());
        if (version == 2) {
            return name + highFirst(size, 3) + content;
        }
        return name + (version == 4 ? smallBytes(size) : highFirst(size, 4)) + '\0' + frameFlags + content;
    }

    [[nodiscard]] std::string tag(const std::string &frames) const {
        return "ID3"s + version + '\0' + flags + smallBytes(static_cast<uint32_t>(frames.size())) + frames;
    }

    /* The title and the artist, and a picture before them. */
    [[nodiscard]] std::string usual(size_t pictureSize = 0) const {
        const bool isShort = version == 2;
        std::string frames = pictureSize > 0 ? frame(isShort ? "PIC" : "APIC", std::string(pictureSize, 'P')) : ""s;
        frames += frame(isShort ? "TT2" : "TIT2", "\0My Song"s);
        frames += frame(isShort ? "TP1" : "TPE1", "\0The Band"s);
        return tag(frames);
    }
};

std::string field(const std::string &text, size_t size) {
    std::string out = text;
    out.resize(size, '\0');
    return out;
}

std::string oldId3(const std::string &title, const std::string &artist) {
    return "TAG" + field(title, 30) + field(artist, 30) + std::string(65, '\0');
}

std::string withExtraZeros(const std::string &text) {
    std::string out;
    for (const char letter : text) {
        out += letter;
        if (letter == '\xff') {
            out += '\0';
        }
    }
    return out;
}

const std::string sound(5000, '\x55');

/* --- FLAC and OGG ---------------------------------------------------------------------------- */

std::string comments(std::initializer_list<std::string> texts) {
    std::string out = lowFirst(5) + "maker" + lowFirst(static_cast<uint32_t>(texts.size()));
    for (const std::string &text : texts) {
        out += lowFirst(static_cast<uint32_t>(text.size())) + text;
    }
    return out;
}

std::string flacBlock(char kind, const std::string &content) {
    return kind + highFirst(static_cast<uint32_t>(content.size()), 3) + content;
}

std::string oggPage(const std::string &pieces, const std::string &content, uint32_t serial = 7) {
    return "OggS"s + std::string(10, '\0') + lowFirst(serial) + std::string(8, '\0') +
           static_cast<char>(pieces.size()) + pieces + content;
}

/* A packet on pages of its own, each with so many pieces at most. */
std::string oggPacket(const std::string &content, size_t piecesInPage = 255) {
    constexpr size_t whole = 255;
    std::string out;
    std::string pieces;
    size_t start = 0;
    for (size_t place = 0;; place += whole) {
        const size_t size = std::min(whole, content.size() - place);
        pieces += static_cast<char>(size);
        const size_t end = place + size;
        if (size < whole || pieces.size() == piecesInPage) {
            out += oggPage(pieces, content.substr(start, end - start));
            pieces.clear();
            start = end;
        }
        if (size < whole) {
            return out;
        }
    }
}

std::string oggFile(const std::string &list, size_t piecesInPage = 255) {
    return oggPacket("\x01vorbis" + std::string(23, 'x')) + oggPacket("\x03vorbis" + list, piecesInPage) +
           oggPacket(sound);
}

/* --- WAV ------------------------------------------------------------------------------------- */

std::string chunk(const std::string &name, const std::string &content) {
    return name + lowFirst(static_cast<uint32_t>(content.size())) + content + (content.size() % 2 != 0 ? "\0"s : ""s);
}

std::string wave(const std::string &after) {
    return waveFile({}, {1, 2, 3, 4}) + after;
}

/* --- Reading them ---------------------------------------------------------------------------- */

SongTags tagsOf(const std::string &bytes) {
    const SongFolder folder;
    folder.write("song", bytes);
    return readSongTags(folder.path("song"));
}

void checkTags(const std::string &bytes, const std::string &title = "My Song", const std::string &artist = "The Band") {
    const SongTags tags = tagsOf(bytes);
    CHECK_EQUAL(tags.title, title);
    CHECK_EQUAL(tags.artist, artist);
}

/* The title of a tag with this content of its frame. */
std::string titleOf(const std::string &content, char version = 3, char frameFlags = 0) {
    const Id3 id3 = {.version = version};
    return tagsOf(id3.tag(id3.frame("TIT2", content, frameFlags)) + sound).title;
}

} // namespace

TEST(readsEachVersionOfId3) {
    for (const char version : {2, 3, 4}) {
        checkTags(Id3{.version = version}.usual() + sound);
    }
    checkTags(Id3{.version = 5}.usual() + sound, "", "");
    checkTags(Id3{.version = 2, .flags = 0x40}.usual() + sound, "", "");
}

TEST(stepsOverALargePicture) {
    constexpr size_t large = 3'000'000;
    for (const char version : {2, 3, 4}) {
        checkTags(Id3{.version = version}.usual(large) + sound);
    }
}

TEST(readsEachEncoding) {
    CHECK_EQUAL(titleOf("\0Caf\xe9"s), "Caf\u00e9");
    CHECK_EQUAL(titleOf("\0Caf\xc3\xa9"s), "Caf\u00e9");
    CHECK_EQUAL(titleOf("\x01\xff\xfe"s + "C\0\xe9\0\0\0x\0"s), "C\u00e9");
    CHECK_EQUAL(titleOf("\x01\xfe\xff\0C\0\xe9"s), "C\u00e9");
    CHECK_EQUAL(titleOf("\x01"s + "C\0\xe9\0"s), "C\u00e9");
    CHECK_EQUAL(titleOf("\x02\0C\0\xe9"s, 4), "C\u00e9");
    CHECK_EQUAL(titleOf("\x03"s + "Caf\xc3\xa9\0Other"s, 4), "Caf\u00e9");
    CHECK_EQUAL(titleOf("\x01\xff\xfe"s + "C\0x"s), "C");
    CHECK_EQUAL(titleOf("\x01\xff"s), "");
    CHECK_EQUAL(titleOf("\x01"s), "");
    CHECK_EQUAL(titleOf(""), "");
}

TEST(keepsOnlyWhatTheGameCanShow) {
    CHECK_EQUAL(titleOf("\0Don\x92t \x96 Stop\x85"s), "Don't - Stop...");
    CHECK_EQUAL(titleOf("\x03 Two\r\n lines\t "s, 4), "Two lines");
    CHECK_EQUAL(titleOf("\x03I \u2764\ufe0f You \U0001f600"s, 4), "I You");
    CHECK_EQUAL(titleOf("\x03\U0001f600"s, 4), "");
    CHECK_EQUAL(titleOf("\x03\u0645\u0631\u062d\u0628\u0627 (Remix)"s, 4), "");
    CHECK_EQUAL(titleOf("\x03\u041f\u0440\u0438\u0432\u0435\u0442"s, 4), "\u041f\u0440\u0438\u0432\u0435\u0442");
    CHECK_EQUAL(titleOf("\x03\u6771\u4eac"s, 4), "\u6771\u4eac");
    CHECK_EQUAL(titleOf("\x03~r~Red"s, 4), "-r-Red");
    CHECK_EQUAL(titleOf("\x01\xff\xfe\x3d\xd8\x00\xde"s + "A\0"s), "A");
    CHECK_EQUAL(titleOf("\x01\xff\xfe\x3d\xd8"s + "A\0"s), "A");
}

TEST(cutsATextThatIsTooLong) {
    const std::string title = titleOf("\x03\u00e9"s + std::string(508, 'x') + "\u00e9" + std::string(100'000, 'x'), 4);
    CHECK_EQUAL(title, "\u00e9" + std::string(508, 'x'));
}

TEST(readsATagWithExtraZeros) {
    const Id3 plain = {.version = 3};
    const std::string frames = plain.frame("APIC", std::string(3000, '\xff')) +
                               plain.frame("TIT2", "\x01\xff\xfeM\0y\0"s) + plain.frame("TPE1", "\0The Band"s);
    checkTags(Id3{.version = 3, .flags = '\x80'}.tag(withExtraZeros(frames)) + sound, "My");

    const Id3 newer = {.version = 4};
    const std::string title = withExtraZeros("\x01\xff\xfe\xff\0y\0"s);
    checkTags(newer.tag(newer.frame("TIT2", title, 0x02)) + sound, "\u00ffy", "");
    checkTags(Id3{.version = 4, .flags = '\x80'}.tag(newer.frame("TIT2", title)) + sound, "\u00ffy", "");
}

TEST(stepsOverMoreHeaders) {
    const Id3 third = {.version = 3, .flags = 0x40};
    checkTags(third.tag(highFirst(6, 4) + std::string(6, '\0') + third.frame("TIT2", "\0One"s)), "One", "");
    const Id3 fourth = {.version = 4, .flags = 0x40};
    checkTags(fourth.tag(smallBytes(6) + "\x01\0"s + fourth.frame("TIT2", "\0One"s)), "One", "");
    checkTags(fourth.tag(smallBytes(2) + fourth.frame("TIT2", "\0One"s)), "", "");
    checkTags(third.tag(highFirst(0xffffffff, 4) + third.frame("TIT2", "\0One"s)), "", "");
}

TEST(readsFramesWithMoreInThem) {
    CHECK_EQUAL(titleOf("g\0One"s, 3, 0x20), "One");
    CHECK_EQUAL(titleOf("g\0\0\0\x04\0One"s, 4, 0x41), "One");
    CHECK_EQUAL(titleOf("\0One"s, 3, '\x80'), "");
    CHECK_EQUAL(titleOf("\0One"s, 4, 0x04), "");
    CHECK_EQUAL(titleOf("g", 3, 0x20), "");
}

TEST(readsVersionFourWithTheSizesOfVersionThree) {
    const Id3 wrong = {.version = 3};
    const std::string frames = wrong.frame("APIC", std::string(300, 'P')) + wrong.frame("TIT2", "\0My Song"s) +
                               wrong.frame("TPE1", "\0The Band"s) + std::string(50, '\0');
    checkTags(Id3{.version = 4}.tag(frames) + sound);
}

TEST(readsTheOldTagAtTheEnd) {
    checkTags(sound + oldId3("My Song", "The Band  "));
    checkTags(sound + oldId3(std::string(30, 'x'), "Caf\xe9"), std::string(30, 'x'), "Caf\u00e9");
    const Id3 id3;
    checkTags(id3.tag(id3.frame("TIT2", "\0Newer"s)) + sound + oldId3("My Song", "The Band"), "Newer");
}

TEST(readsTheCommentsOfFlac) {
    const std::string list = comments({"ALBUM=Other", "novalue", "title=My Song", "Artist=The Band", "ARTIST=Second"});
    const std::string start = flacBlock(0, std::string(34, 'x'));
    const std::string picture = flacBlock(6, std::string(2'000'000, 'P'));
    checkTags("fLaC" + start + picture + flacBlock('\x84', list) + sound);
    checkTags(Id3{}.tag("") + "fLaC" + start + flacBlock('\x84', list) + sound);
    checkTags("fLaC" + flacBlock('\x80', "") + flacBlock('\x84', list), "", "");
}

TEST(readsTheCommentsOfOgg) {
    const std::string list = comments({"TITLE=My Song", "ARTIST=The Band"});
    const std::string late =
        comments({"METADATA_BLOCK_PICTURE=" + std::string(1'000'000, 'P'), "TITLE=My Song", "ARTIST=The Band"});
    checkTags(oggFile(list));
    checkTags(oggFile(late));
    checkTags(oggFile(late, 17));
    checkTags(oggFile(comments({std::string(255 - 7 - 5 - 8 - 4, 'x'), "TITLE=My Song", "ARTIST=The Band"}), 1));

    const std::string first = oggPacket("\x01vorbis");
    checkTags(first + oggPage("\x03", "abc", 8) + oggPacket("\x03vorbis" + list));
    checkTags(first + oggPacket("\x05vorbis" + list), "", "");
    checkTags(oggPacket("OpusHead") + oggPacket("OpusTags" + list), "", "");
}

TEST(readsTheListOfAWavFile) {
    const std::string list = "INFO" + chunk("ISFT", "abc") + chunk("INAM", "My Song\0"s) + chunk("IART", "The Band");
    checkTags(wave(chunk("LIST", list)));
    checkTags(wave(chunk("LIST", "adtl")), "", "");
    checkTags(wave(chunk("id3 ", Id3{}.usual(5001))));

    const Id3 id3;
    checkTags(wave(chunk("LIST", list) + chunk("ID3 ", id3.tag(id3.frame("TIT2", "\0Better"s)))), "Better");
}

TEST(findsNothingInFilesWithoutTags) {
    for (const std::string &bytes : {""s, "ID3"s, "TAG"s, "fLaC"s, "OggS"s, "RIFF"s, sound, wave("")}) {
        checkTags(bytes, "", "");
    }
    const SongFolder folder;
    const SongTags missing = readSongTags(folder.path("missing.mp3"));
    CHECK(missing.title.empty() && missing.artist.empty());
    const SongTags directory = readSongTags(folder.path());
    CHECK(directory.title.empty() && directory.artist.empty());
}

TEST(survivesWrongSizes) {
    const Id3 id3;
    const std::string huge = "\xff\xff\xff\xff";
    checkTags("ID3\x03\0\0"s + "\x7f\x7f\x7f\x7f" + id3.frame("TIT2", "\0One"s), "One", "");
    checkTags("ID3\x03\0\0"s + huge + id3.frame("TIT2", "\0One"s), "", "");
    checkTags(id3.tag("TIT2" + huge + "\0\0\0One"s), "One", "");
    checkTags(id3.tag("APIC" + huge + "\0\0"s + id3.frame("TIT2", "\0One"s)), "", "");
    checkTags("fLaC" + flacBlock(4, huge + "maker"), "", "");
    checkTags("fLaC" + flacBlock(4, lowFirst(0) + huge + lowFirst(9) + "TITLE=One"), "One", "");
    checkTags("fLaC" + flacBlock(4, lowFirst(0) + huge + huge + "TITLE=One"), "One", "");
    checkTags("fLaC\x04" + huge, "", "");
    checkTags(oggPacket("\x01vorbis") + oggPacket("\x03vorbis" + lowFirst(0) + huge + huge), "", "");
    checkTags("RIFF____WAVELIST" + huge + "INFOINAM" + huge + "One", "One", "");
}

/* Wherever a file ends, and whatever one of its bytes is, reading it comes to an end inside of it. */
TEST(survivesDamagedFiles) {
    const std::string list = comments({"ALBUM=Other", "TITLE=My Song", "ARTIST=The Band"});
    const std::string info = "INFO" + chunk("INAM", "My Song") + chunk("IART", "The Band");
    const SongFolder folder;
    const auto read = [&folder](const std::string &bytes) {
        folder.write("song", bytes);
        const SongTags tags = readSongTags(folder.path("song"));
        CHECK(tags.title.size() < 1000 && tags.artist.size() < 1000);
    };
    for (const std::string &whole :
         {Id3{.version = 2}.usual(20), Id3{.version = 3, .flags = '\xc0'}.usual(20), Id3{.version = 4}.usual(20),
          "fLaC" + flacBlock(0, "x") + flacBlock('\x84', list), oggFile(list, 1).substr(0, 400),
          wave(chunk("LIST", info) + chunk("id3 ", Id3{}.usual()))}) {
        for (size_t i = 0; i < whole.size(); i++) {
            read(whole.substr(0, i));
            for (const char byte : {'\0', '\x01', '\x7f', '\xff'}) {
                std::string damaged = whole;
                damaged[i] = byte;
                read(damaged);
            }
        }
    }
}

TEST(comesToAnEndWithEndlessParts) {
    constexpr size_t large = 4'000'000;
    const Id3 id3;
    std::string empty;
    for (size_t i = 0; i < large / 10; i++) {
        empty += "TXXX\0\0\0\0\0\0"s;
    }
    std::string pages;
    for (size_t i = 0; i < large / 27; i++) {
        pages += oggPage("", "");
    }
    const auto start = std::chrono::steady_clock::now();
    checkTags(id3.tag(empty) + sound, "", "");
    checkTags("fLaC" + std::string(large, '\0'), "", "");
    checkTags(oggPacket("\x01vorbis") + pages, "", "");
    checkTags("RIFF____WAVE" + std::string(large, '\0'), "", "");
    checkTags(Id3{.version = 3, .flags = '\x80'}.tag(id3.frame("APIC", std::string(large, '\xff'))), "", "");
    CHECK(std::chrono::steady_clock::now() - start < std::chrono::seconds(2));
}
