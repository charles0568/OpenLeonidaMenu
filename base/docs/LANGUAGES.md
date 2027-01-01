# The menu in your language

All texts of the menu are in one file for each language. You need no programming to make one, or to change words in one
that is there: it is a text file, which you copy to the console.

```
/data/openleonida/languages/
  spanish.toml
```

## Make one

1. Copy [english.toml](../../menu/languages/english.toml), which has all texts, and give it the name of your language in
   English and small letters, such as `spanish.toml`. When there is a file for your language in
   [`menu/languages/`](../../menu/languages) already, copy that one.
2. Write what the language calls itself at the top, and translate what is on the right of each `=`.
3. Copy the file to `/data/openleonida/languages/` with FTP. The menu makes this folder when it starts. In another menu
   that was made from this one, `openleonida` has another name.
4. Send the menu to the console again. It looks for new files only when it starts, but the game can stay open.
5. In the menu, go to *Settings > Language* and choose yours.

Until you choose one, the menu is in the language of the game when that is Chinese, Japanese or Korean and there is a file
for it. In other languages it starts in English, as their letters do not tell which one it is.

When you change the file later, choose the language again. The menu reads it each time, and shows the new texts at once.

A file with the name of a built-in language takes its place as a whole. English has a file too, so you can also change
the English words: put an `english.toml` with only those on the console.

## The file

```toml
name = "Español"

[texts]
"God mode" = "Modo dios"
"Door {1}" = "Puerta {1}"
"{1} of {2} places taken" = "{1} de {2} plazas ocupadas"
" km/h" = " km/h"

[texts.tattoos]             # only on this page
"Back" = "Espalda"
```

- **The left side** is the English text, exactly as in `english.toml`. The menu finds yours by it, so do not change it.
- **What you leave out** or leave empty is shown in English. So you can start with a few texts and go on later.
- **Save the file in UTF-8**, as nearly every editor does.
- **`{1}`, `{2}`** stand for a number or a name. They may come in another order, and you may leave one out.
- **Spaces** at the start or the end of a text belong to it.
- **`~b~`, `~s~`, `~n~`** and others between two `~` are colours, line breaks and buttons of the game. Your text needs the
  same ones.
- **A quote inside a text** is written `\"`, as in the English one.
- **Length:** the menu makes a label that is too long smaller, and cuts it off in the end. So keep labels about as short
  as the English ones. Explanations may be longer.
- Lines that start with `#` tell which page the texts below them are on.

### A word with two meanings

"Back" is a button, and a part of the body. Below `[texts]` stands what fits most places, and a section for one page has
what fits there. Its name is the English title of the page in small letters, with `_` for everything else: `[texts.tattoos]`
is for the page *Tattoos*, and `[texts.doors_lights_seats]` for *Doors, lights & seats*. You can add a section for any
page. `[texts.buttons]` is for what the buttons do, at the bottom of the menu.

### Other letters

The game has the letters of all European languages. Those of Chinese, Japanese and Korean it only has while it runs in
one of them. The menu sees in the `name` which letters your language needs, or you say so below it:

```toml
name = "简体中文"
letters = "chinese"         # or "japanese" or "korean"
```

Give a file in traditional Chinese the name "繁體中文", as the menu tells the two kinds of Chinese apart by it.

While the game does not have them, the language cannot be chosen, and its row says why. If it was chosen before, the menu
is in English until the game has them again. Other letters, such as Arabic ones, cannot be shown.

## What stays as it is

Not in the file, as they are the same in every language or come from the game: vehicles, people, weapons and places, the
names that you type, songs and stations. Programs that use the menu [over the network](HTTP_API.md) get the English texts
in every language.

In this Chinese edition, a file can have a section `[texts.names]` for them, such as `"'{1} Cheetah" = "'{1} 獵豹"`. Names are
only looked up there. One with two parts, such as "Baller - Style 2", is found as a whole or by each part, and
`build/tests/menu --names` lists them all.

The search finds a row by your words and by the English ones.

## When it does not work

Look into `/data/openleonida/loader.log`. The lines with `languages:` say what was found and what is wrong, such as:

```
languages: spanish.toml, line 12: "Door 3" has a number, which has to be {1}
```

| What you see | Why |
|---|---|
| Your language is not in the list | The menu has to be sent again after you copy a new file. Its name has to end with `.toml`. |
| One text is in English | It is missing, its left side is not as in `english.toml`, or the log names its line. |
| All of it is in English | The game does not have the letters, or the file is gone. |

A bad line cannot harm the menu or the game: that text is in English, and all others work.

## Give it to everybody

Send your file to the project as `menu/languages/<language>.toml`, and it comes with the next version of the menu. If you
have the sources, `make texts` tells for each language what is missing and what the menu does not use any more. This
writes the missing texts, to paste into the file:

```sh
make texts MISSING=spanish
```
