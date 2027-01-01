#pragma once

#include "ol/native.hpp"
#include "ol/types.hpp"

namespace ol {

/*
 * Plays songs from the folder `files::music` on the console, in the place of a radio station of the game. So it sounds
 * like the radio does, gets quiet when somebody talks, and only plays on while the station is heard:
 *
 *     Music::replaceStations(numbers);
 *     Music::play(0);
 *
 * Each folder in it with songs is a station of its own. The songs are those of the station that is chosen.
 */
class Music {
  public:
    enum class State : uint8_t { Stopped, Loading, Playing, Ended, Failed };

    static constexpr int32_t mostStations = 8;

    /* Looks for new stations and songs, which takes a moment. There are no songs meanwhile. A station can be at another
     * place then. */
    static void readFolder();
    [[nodiscard]] static bool isReadingFolder();

    /* The songs that are in no folder come first, with an empty name, and then the folders by their names. */
    [[nodiscard]] static int32_t stationCount();
    [[nodiscard]] static const char *stationName(int32_t station);
    [[nodiscard]] static int32_t songCountOf(int32_t station);

    /* The picture in its folder, or else one of a record, as the name of a texture for a page. 0 until it is read. */
    [[nodiscard]] static uint64_t stationPicture(int32_t station);

    /* Lets the game itself draw these pictures too, where it is told to show a texture with such a name. */
    static void lendPictures();

    /* The first one, until another is chosen. Its songs have to be read then: see isReadingFolder(). */
    [[nodiscard]] static int32_t station();
    static void chooseStation(int32_t station);

    /* Sorted by the names of the files. */
    [[nodiscard]] static int32_t songCount();

    /* Of its file, without the ending. */
    [[nodiscard]] static const char *songName(int32_t song);

    /* What the file says about itself. Without a title that the game can show, the name of the file. Without an artist,
     * an empty text. */
    [[nodiscard]] static const char *songTitle(int32_t song);
    [[nodiscard]] static const char *songArtist(int32_t song);

    /* A song that ends does not start another one: see state(). */
    static void play(int32_t song);
    static void stop();
    static void setPaused(bool paused);
    [[nodiscard]] static State state();

    /* Of the song that plays, in seconds. */
    [[nodiscard]] static int32_t time();
    [[nodiscard]] static int32_t length();

    /* The music is heard on all of these stations of the game, at most mostStations. The numbers are those that the
     * game gives to their sounds. */
    static void replaceStations(List<const uint16_t> numbers);

    /* The same for only one, or 0 for none. */
    static void replaceStation(uint16_t number);
};

inline constexpr auto musicNeeds = listOf<addresses::soundBuffers, addresses::soundClock>;

} // namespace ol
