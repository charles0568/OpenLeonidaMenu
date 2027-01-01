# Texts in other languages

`language.hpp`, `text.hpp`, `message.hpp`

The texts in the code are English. The menu looks each one up in the file of the chosen language when it shows it, and
shows the English one when it is not there. [The menu in your language](../LANGUAGES.md) is about those files.

To let the player choose, put the page with the languages into your menu:

```cpp
constexpr Item languageItem = Submenu("Language", languagePage).icon(icons::people);
```

## What the menu translates by itself

Labels, explanations, units, reasons why a row is disabled, the names of a choice, titles of pages, messages, questions and
the names in a catalog. You write them as always:

```cpp
bool fly;

constexpr Item flyItem = Toggle("Fly", fly).about("Press Cross twice");
```

## Names

What is no text of your menu has to be a `Name`: what the player typed, a song, or a text of the game. Without it, a saved
place with the name "Clear" would be translated.

```cpp
char placeName[32];
constexpr const char *const carNames[] = {"Comet", "Rocket", nullptr};
int32_t chosenCar;

void openPlaces(Item (&rows)[2]) {
    rows[0] = Action(Name{placeName}, [] { showHelp(Name{placeName}); });
    rows[1] = Choice("Car", chosenCar, Names::asTheyAre(carNames));
}
```

A `Catalog` with names has `.areNames = true`.

## Texts that are put together

Other languages have another order of words. So write the whole sentence, with `{1}`, `{2}` and so on for its parts, and
not one piece after the other:

```cpp
int32_t taken = 3;
LabelRoom<48> placesLabel;

constexpr Item placesItem = Info("Garage", [](TextWriter &out) { out.write("{1} of {2} places taken", taken, 10); });

Item savedItem(const char *typedName, bool isEmpty) {
    if (isEmpty) {
        return Info(placesLabel.write("{1}: {2}", Name{typedName}, MenuText{"nothing saved"}), nullptr);
    }
    return Info(Name{typedName}, nullptr);
}

void sell(const VehicleInfo &car) {
    showHelp({"{1} is sold.", nameOf(car)});
}
```

- `append` writes everything as it is, and `write` a text of the menu.
- A part that is a text of the menu too needs `MenuText`. A plain `const char *` is a name there.
- A label needs room that stays, and `LabelRoom` has it for both languages.
- A number in a text counts as `{1}`, too: "Door 3" is found as "Door {1}". One line in the file is for all doors.
- For a word that means something else here, `MenuText{"Back", "tattoos"}` names the section of the language files. On a
  page, the section with its title comes first by itself.

## Your own text on the screen

What you draw yourself with `showOverlayText` or in a card needs a `ShownWriter`, or `shownText` for a text without parts.
A `TextWriter` that you make is in English:

```cpp
void drawHeight(float height) {
    constexpr TextBox box = {.x = 1620.0F, .y = 1900.0F, .width = 600.0F, .height = 80.0F, .align = Align::Center};
    char text[64];
    ShownWriter(text).write("Height: {1} m", Decimal{height, 1});
    const TextSpan spans[] = {{.text = text, .size = 40, .color = 0xFFFFFF}};
    showOverlayText(box, spans);
}
```

The writer that the menu gives to your function, such as for an `Info`, has the right language already. It is English when
another program asks. Settings, ids, the log and [what other programs get](../HTTP_API.md) are always in English.

## The files in `menu/languages/`

They are built into the menu. `english.toml` has all texts, and is what translators copy. Run this after you changed texts:

```sh
make texts
```

It goes through all pages and sources, adds and removes lines, and keeps the words that you changed on the right side. Then
it tells what each language lacks. `make check` fails when `english.toml` is not up to date, but never because of a missing
translation.

- It finds what stands in a row, a message or a `write`, and what looks like a sentence or a label. A text that only starts
  with a small letter needs `MenuText{"..."}` around it.
- A file with names in tables, such as those of vehicles, needs this comment, or they all end up in the list: `/* The names
  here are the same in every language. */`
- What a language says exactly as the code takes no room in the menu.
- A menu without any file in `menu/languages/` is in English, and players can still add theirs.
