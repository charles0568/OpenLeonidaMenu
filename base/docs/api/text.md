# Text

`text.hpp`, `game_text.hpp`, `hash.hpp`, `log.hpp`

There is no `std::string` and no `printf`. A `TextWriter` builds a text in an array, and cuts it off when that is full.

```cpp
void tellPosition() {
    const Vec3 place = Player::current().position();
    char text[64];
    TextWriter out(text);
    out.append("You are at ").appendFixed(place.x, 1).append(", ").appendFixed(place.y, 1);
    showHelp(out.text());
}
```

`append` takes several texts and whole numbers at once. `appendFixed` is for numbers with decimals. `Hex{address}` and
`HexColor{color}` write a number in hexadecimal.

`write` is for a text of the menu with parts in it, which is [translated](languages.md) as a whole:
`out.write("{1} of {2} places taken", taken, places)`.

## Texts of the game

`gameText(key)` gives a text of the game in the player's language, or `nullptr` when it has not loaded it. For hundreds
of texts at once, `TextFile` is much faster. The game can unload its texts, so ask again instead of keeping one.

A `TextReplacement` makes the game show a text of yours for one of its own: `show(key, text)` until `undo()`. An
`AddedText` is for a key that the game has no text for. It goes into one of the game's files, such as the one with the
other texts of its kind: `show(TextFile::with(otherKey), key, text)`.

## Hashes

The game mostly knows things by a hash of their name.

```cpp
constexpr uint64_t coneModel = hashOf("prop_roadcone01a"); /* models and textures */
constexpr uint32_t sunny = textKeyOf("sunny");             /* texts, weapons and most other things */
constexpr uint32_t shopData = scriptNameOf("ShopData"); /* classes of the scripts and their fields: with capitals */
```

## The log

`log("text")` writes a line to `loader.log` on the console. Use it for things that happen now and then, not in every
frame.
