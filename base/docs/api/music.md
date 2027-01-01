# Music

`music.hpp`

Plays the songs in `/data/<id>/music/` on the console, which the loader makes when it is not there. They take the place
of some of the game's radio stations, so they sound like the radio does and stop when it is off.

```cpp
constexpr uint16_t stationNumbers[] = {64};

void playFirst() {
    Music::replaceStations(stationNumbers);
    Music::play(0);
}

void playNext() {
    static int32_t song;
    if (Music::state() == Music::State::Ended) {
        song = (song + 1) % Music::songCount();
        Music::play(song);
    }
}

const Feature musicFeature = {.background = playNext};

constexpr Item items[] = {
    Action("Play my music", playFirst).needs(needs<musicNeeds>),
};
```

The number of a station of the game is the 16 bits at `+0x08` of the game's data about it. The player still has to tune
to it, and it has to play something itself: only sounds that the game makes can be replaced.

## Stations of the player

Each folder in the music folder that has songs is a station with the name of the folder. Songs that are in no folder are
one too, which comes first and has an empty name. The first PNG or JPEG in a folder, by name, is the picture of its
station. A page can show it like a texture of the game:

```cpp
Texture pictureOf(const Item &item) {
    return {.name = Music::stationPicture(item.context<int32_t>()), .square = true};
}
```

The songs are those of one station at a time. After `chooseStation`, wait until `isReadingFolder()` is false.

| | |
|---|---|
| `stationCount()`, `stationName(station)`, `songCountOf(station)` | sorted by name, at most `mostStations` |
| `stationPicture(station)` | 0 until it is read. A station without a picture has one of a record |
| `lendPictures()` | from then on the game itself draws these pictures too, where it is told to show a texture with such a name |
| `station()`, `chooseStation(station)` | the one that the songs are of |
| `songCount()` | at most 160, sorted by the names of the files |
| `songName(song)` | the name of the file, without its ending |
| `songTitle(song)`, `songArtist(song)` | what the file says about itself; without a title the name of the file, and without an artist an empty text |
| `readFolder()`, `isReadingFolder()` | looks for new stations and songs |
| `play(song)`, `stop()`, `setPaused(paused)` | one song; another follows without a gap when it is asked for at the end |
| `state()` | `Stopped`, `Loading`, `Playing`, `Ended`, or `Failed` for a file that cannot be read |
| `time()`, `length()` | in seconds |
| `replaceStations(numbers)` | at most `mostStations`; an empty list gives them back to the game |
| `replaceStation(number)` | only one, or 0 for none |

Files can be MP3, FLAC, OGG (Vorbis), or WAV with 16, 24 or 32 bits. The title and the artist come from the ID3 tag of an
MP3 file, the comments of a FLAC or OGG file, and the `INFO` list or the ID3 tag of a WAV file. Symbols that the fonts of
the game do not have are left out. A title in letters that they do not have, such as Arabic ones, counts as none, and so
does a Chinese, Japanese or Korean one while the game runs in another language.

Pictures can have up to 8 MB and 4 million pixels, such as 2048 x 2048. What is wider or higher than a square is cut off
on both sides. loader.log says why one is not used.
