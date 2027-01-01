# Your own themes

You can give the menu your own colours, shapes and picture at the top. You need no programming for it: a theme is a
folder with up to two files, which you copy to the console.

```
/data/openleonida/themes/
  Sunset beach/
    theme.toml     the colours and the rest of the look
    header.png     the picture at the top
```

The name of the folder is the name of the theme in the menu. Either file may be missing: without a picture, you see the
one of the default theme.

## Make one

1. Connect to the console with FTP, as you do for other files.
2. Open `/data/openleonida/themes/`. The menu makes this folder when it starts. In another menu that was made from this
   one, `openleonida` has another name.
3. Make a folder in it, such as `Sunset beach`, and put your files there.
4. Send the menu to the console again. It looks for themes only when it starts, but the game can stay open.
5. In the menu, go to *Settings > Theme*. Your themes come after the built-in ones. With D-pad Left you get to them faster.

## theme.toml

This is a text file. The quickest theme is nothing but new colours for the names that the menu uses:

```toml
# Sunset beach, my first theme

[colors]
dark = "#1C0C12"                # behind the rows
bar = "#4A1030"                 # behind the title and the button hints
light = "#FFF0E0"               # texts
soft = "#FFD080"                # values and arrows
accent = "#FF7A3C"              # switches, sliders and messages
highlight = "#FFE3C8"           # the highlighted row
highlight_text = "#2A0F18"
```

Everything else is then as in the default theme, but in your colours. If you want more, add the sections that you like to
change:

```toml
[colors]
dark = "#1C0C12"
accent = "#FF7A3C"

[fonts]
titles = "headline"

[menu]
background = ["#4A1030", "dark"]    # a gradient
gradient = "down"
corner_radius = 24

[menu.border]
show = true
color = "accent"

[switch]
corner_radius = 0               # square

[row.selected]                  # the highlighted row
corner_radius = 40              # a pill
```

**All that you can change is in the [theme.toml of Dusk Compact](../../menu/themes/Dusk%20Compact/theme.toml)**, the
default theme, with a note at each line. Copy from there. The other themes of the menu are in
[`menu/themes/`](../../menu/themes) too.

### How to read it

- Each `[section]` is one thing that you see in the menu, and the lines below it say how it looks.
- `[something.selected]` is the same thing on the highlighted row, such as `[slider.selected]`.
- **A colour** is `#` and six digits, as on web pages, or a name from `[colors]`. Search the web for "colour picker" to
  find yours. You can add names of your own.
- **A background** may also have two colours, for a gradient. `gradient` is `"right"` for left to right, or `"down"` for
  top to bottom. `opacity` is 0 when you see through it, and 100 when not.
- **A font** is `condensed`, `sans`, `regular`, `book`, `machine`, `headline` or `handwriting`, or a name from `[fonts]`.
  `bold = true` only works with `sans` and `regular`, as the game has no other bold letters.
- `show = false` hides a border or a line.
- Colours and words are in quotes. Numbers, `true` and `false` are not.
- What comes after a `#` outside of quotes is a note for yourself.
- This is [TOML](https://toml.io), so many editors show you mistakes in it. Keep each value on one line.

### Where things are

| Section | What it is |
|---|---|
| `[colors]`, `[fonts]` | names that the other sections use |
| `[menu]`, `[menu.border]`, `[menu.lines]` | the background, the corners, the edge, and the lines inside |
| `[header]`, `[title]` | the picture, and the bar with the name of the page |
| `[row]`, `[row.selected]`, `[row.selected.edge]` | the rows: height, letters and colours, and the highlighted one |
| `[heading]`, `[heading.lines]` | the names between groups of rows |
| `[feedback]` | the circle, the checkmark and the flash after a press |
| `[switch]`, `[switch.on]`, `[switch.off]` | switches |
| `[slider]`, `[scrollbar]` | sliders, and the bar beside long pages |
| `[button_hints]`, `[explanation]` | what the buttons do, and the box that explains the row |
| `[message]`, `[message.problem]` | what the menu tells you |
| `[card]`, `[card.title]`, `[card.bars]` | the picture beside the menu, its name, and the bars below it, such as how fast a car is |
| `[color_picker]` | the panel where you pick a colour |
| `[wheel]`, `[wheel.selected]`, `[wheel.middle]`, `[wheel.title]` | the quick wheel |

What you change yourself in *Settings > Colours & fonts* and *Settings > Layout* comes before the theme. To see all of a
theme, use *Reset colours and fonts* and *Reset layout* there.

## The picture

The best size for `header.png` depends on the `height` in `[header]`: 806 × 109 pixels for 95, and 806 × 218 for 190.
Write the height into your theme, or it is that of the default theme.

- Another size works too. The picture is made larger or smaller until it fills its place, and what is too wide or too high
  is cut off on both sides. So keep the important things in the middle.
- With *Categories* as the menu style, only a bit more than half of the width is seen. `align` in `[header]` says which
  part: `"left"`, `"center"` or `"right"`.
- Save it as a normal PNG: 8 bits per colour, RGB or RGBA, or with 256 colours, and not interlaced. A JPG does not work,
  not even with another name.
- Where the picture is transparent, you see the background colour of the theme.
- 4 million pixels, 4096 pixels on one side and 8 MB are the most.

Only use pictures that you may use, above all when you give your theme to others.

## When it does not work

Look into `/data/openleonida/loader.log`. The lines with `themes:` say what was found and what is wrong, such as:

```
themes: Sunset beach/theme.toml, line 4: "red" is not a colour like "#E8705A" or a name from [colors]
themes: Sunset beach/header.png is not used: save it without interlacing
```

| What you see | Why |
|---|---|
| Your theme is not in the list | The menu has to be sent again after you copy a theme. The folder has to be in `themes`, not in another folder there. Only the first 16 are used, in the order of the alphabet, and a name may have 63 letters at most. |
| `Sunset beach (missing)` | You chose this theme, but its folder is gone or has another name. The menu looks as with its default theme until the folder is back or you choose another one. |
| The picture of the menu instead of yours | The log says what is wrong with the file. |
| The new picture does not show | Choose another theme and then yours again, or send the menu again. |

A bad file cannot harm the game: the menu leaves out what it cannot use.
