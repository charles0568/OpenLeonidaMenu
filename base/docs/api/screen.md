# The screen

`overlay.hpp`, `game.hpp`, `feedback.hpp`, `question.hpp`, `theme.hpp`, `gfx.hpp`

## A message

`showHelp` shows a text at once: at the menu, or where that would be while it is closed. It takes the place of the last
one.

A text with the game's codes, such as `~b~` (blue), `~s~` (normal) and `~n~` (new line), goes to the game's own help box
instead. That shows one text after the other, so it can take a while. `showHelp` returns false while the text cannot be
shown.

## The answer to a press

A row lights up when the player presses it. A circle turns on it, at least for a moment, and longer while a person, a
vehicle, an object, clothes or a teleport is on its way. Then it has a check mark, which fades. A row that is disabled shakes and says why. All of that comes by itself.

What the menu cannot know is that something went wrong. Say so with `showProblem` instead of `showHelp`:

```cpp
void repair() {
    const Vehicle vehicle = Player::current().vehicle();
    if (!vehicle) {
        showProblem("Sit in a vehicle first.");
        return;
    }
    vehicle.repair();
}
```

`showHelp` is for the other messages, and the row still has its check mark. For other work that takes some frames, call
`showWorking()` in each of them, and the circle stays until you stop.

## A question before something bad

For something that cannot be undone, or that is saved with the game, ask first:

```cpp
int32_t savedCars;

void askToDeleteAll() {
    if (savedCars == 0) {
        showProblem("There are none.");
        return;
    }
    ask("Delete all saved cars?", {"{1} cars are gone for good then.", savedCars}, [] { savedCars = 0; });
}

constexpr Item carItem = Action("Delete all saved cars", askToDeleteAll);
```

The question stands in the middle of the screen, with *Yes* and *No*, and the game nearly stands still. *No* is selected
at first, and Circle means No too. It works the same from the menu, a hotkey, the quick wheel and a search. After Yes the
function runs, and the row has its circle and check mark.

- Keep the question to about 30 letters and the text to about 90. Both can have parts, as above, and are copied.
- The function may remember a few things by value, such as `[vehicle]` or `[slot]`. Do not use `[&]`. Check again in it
  what may have changed since the question, as the player can take their time.
- Nothing happens when the question ends in another way: the pause menu, a scene, a loading screen, the death of the
  player, another character, a closed menu, or a row that is disabled by then.
- Ask while the row is used, not some frames later. Then [another program](../HTTP_API.md#a-row-that-asks) that uses the
  row gets the question, and not the TV.
- There is one question at a time. While one is open, others are ignored. The function for Yes may ask the next one.

## Text on the screen

`showOverlayText` shows a line for one frame, so call it from `frame`:

```cpp
bool showSpeed;

void drawSpeed() {
    constexpr TextBox box = {.x = 1620.0F, .y = 1900.0F, .width = 600.0F, .height = 80.0F, .align = Align::Center};
    const Vehicle vehicle = Player::current().vehicle();
    if (!showSpeed || !vehicle) {
        return;
    }
    char number[16];
    TextWriter(number).append(static_cast<int32_t>(vehicle.speed() * 3.6F));
    const TextSpan spans[] = {
        {.text = number, .size = 60, .color = 0xFFFFFF},
        {.text = " km/h", .size = 30, .color = 0xB4B4B4},
    };
    showOverlayText(box, spans);
}

const Feature speedFeature = {.frame = drawSpeed};
```

Positions are on a stage of 3840 by 2160, on any TV. There is room for 16 lines.

## The look of the menu

`config` in `theme.hpp` is the look of the menu, which of its parts are shown, and the buttons that open it. Change it at
any time: the menu follows, and saves it.

```cpp
constexpr Item items[] = {
    Number("Size", config.theme.scale, layout::scale, "%"),
    Toggle("Pictures", config.theme.showsPictures),
    Action("Normal size and position", resetLayout),
};
```

## Drawing in the HUD

`gfx.hpp` makes shapes, texts and images in the HUD, and opens the ones of the game. It is not part of `ol.hpp`, because
it only works in a feature's `render` and `hudGone`. Read the rules in [RENDERING.md](../RENDERING.md) first.

`gfx::addBehindMenu(drawing)` shows a drawing of your own in front of the game's HUD and behind the menu, so that the
menu can always be read. Take it out with `gfx::removeBehindMenu(drawing)` in `leaveHud`.
