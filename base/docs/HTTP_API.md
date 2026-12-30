# Using the menu from another program

Phone apps, web pages, scripts and payloads on the console can read and use the whole menu over HTTP, with JSON. It works
in every fork, and new pages and rows are there by themselves.

The player has to switch it on first: *Settings Menu > Allow external apps (HTTP API)*. Then the menu listens on port 8114, for the
whole local network and for programs on the console, which use `127.0.0.1`. There is no code to type in.

```sh
curl http://<console>:8114/v1/info
curl "http://<console>:8114/v1/page?path=settings_menu"
curl -d '{"path": "self_menu", "row": "god_mode", "value": true}' http://<console>:8114/v1/set
curl -N http://<console>:8114/v1/events
```

## Requests

### The menu on the TV

| Request | What it does |
|---|---|
| `GET /v1/menu` | What the TV shows: page, selected row and values |
| `POST /v1/menu/open` | Opens the menu, on a page when there is a `path` |
| `POST /v1/menu/close` | Closes it |
| `POST /v1/menu/button` | Presses a button of the menu, such as `{"button": "down"}` |

### Features, without touching the menu on the TV

| Request | What it does |
|---|---|
| `GET /v1/page?path=` | The rows of any page. No path is the first page |
| `POST /v1/set` | Gives a switch, number or choice a value |
| `POST /v1/press` | What Cross does on a row |
| `POST /v1/teleport` | Takes the player to a place. Without `z` it lands on the ground |

### What the player added: quick access, wheel, hotkeys, pins

| Request | What it does |
|---|---|
| `GET /v1/shortcuts` | All of them |
| `POST /v1/shortcuts/add` | Adds a row to one, or moves it there |
| `POST /v1/shortcuts/remove` | Takes a row off one |

### Everything else

| Request | What it does |
|---|---|
| `GET /v1/info` | Version of the API, name and version of the menu, whether the player is in the game |
| `GET /v1/events` | Live updates |
| `GET /v1/picture?name=` | The picture of a car, a weapon, a rim, a hair style and so on, as a PNG. The name is the `picture` of its row |

## What the TV shows

`GET /v1/menu`

```json
{
  "inGame": true,
  "open": true,
  "layout": "categories",
  "buttons": [
    {"button": "up"}, {"button": "down"}, {"button": "left"}, {"button": "right"},
    {"button": "cross", "does": "Open"}, {"button": "circle", "does": "Close"}, {"button": "r3", "does": "Search"},
    {"button": "l1"}, {"button": "r1"}
  ],
  "path": "self_menu",
  "title": "Self Menu",
  "selected": "god_mode",
  "rows": [
    {"id": "god_mode", "kind": "toggle", "label": "God mode", "about": "Nothing can hurt you", "value": true},
    {"id": "speed", "kind": "number", "label": "Speed", "value": 3, "min": 0, "max": 10, "step": 1, "decimals": 0, "unit": "x"},
    {"id": "style", "kind": "choice", "label": "Style", "value": 1, "names": ["Normal", "Fast"]},
    {"id": "health_body", "kind": "page", "label": "Health & body", "path": "self_menu/health_body"}
  ]
}
```

`GET /v1/page` gives the same rows for any page. A program follows the rows of kind `page` to list the whole menu, so new
features show up by themselves.

| Field | Meaning |
|---|---|
| `kind` | `section`, `action`, `toggle`, `number`, `choice`, `page` or `info` |
| `value` | What it is set to, or the text of an `info`. A `page` only has one when its row shows a text, such as what is chosen there |
| `about` | The explanation under the menu, when there is one |
| `available` | `false` when this version of the game does not have it. Left out otherwise |
| `disabled` | `true` while the row is disabled in the menu, because another switch takes its place. Left out otherwise |
| `decimals` | How many digits to show after the point |
| `picture` | The name of its picture, such as `"0x1b9c4d02"`. Only on rows that have one |
| `color` | The color that the row stands for now, such as `"#1E5BFF"`. Only on rows that have one |
| `press` | `true` on a number or choice where Cross does something of its own |
| `changes` | `true` for a page that is filled when it opens, such as people nearby. Do not keep its rows |

## Direct requests and buttons

| | For | Examples |
|---|---|---|
| **Direct requests** | Programs with their own screen | Open the menu on a page, set a value, press a row |
| **Buttons** | A remote control for the menu on the TV | `up`, `down`, `left`, `right`, `cross`, `circle`, `square`, `triangle`, `l1`, `r1`, `r3` |

**Direct requests** do not depend on the layout. To get to another category, a program opens its page with
`/v1/menu/open` and a path.

**Buttons** do exactly what they do on the controller, through the same code. `r1` does whatever R1 does in this layout and
this fork, so a new layout works without a change.

- They only reach the menu, never the game.
- `buttons` lists those that the menu uses now. `does` is the hint at the bottom of the TV, when there is one. A program
  draws these buttons and leaves out the others.
- When the menu is closed, or does not use the button, the request is refused with `not_now`.
- Opening and closing have their own requests, as the player can choose another shortcut for them.
- One request is one short press. To hold a button, send it again and again.

## Live updates

A program asks for `GET /v1/events` once. The answer never ends: a few lines are added each time something changes. This is
Server-Sent Events, a web standard.

```
event: value
data: {"path": "self_menu", "row": "god_mode", "label": "God mode", "value": true}

```

| Event | When | Data |
|---|---|---|
| `menu` | First, and when the menu opens, closes or changes page or layout | The same as `GET /v1/menu` |
| `selected` | The cursor moved | `selected`, `buttons` |
| `value` | A value changed, from the TV, a shortcut or a program | `path`, `row`, `label`, `value` |
| `message` | The menu told the player something | `text` |
| `shortcuts` | The player or a program changed quick access, the wheel, a hotkey or a pin | `list` |
| `game` | The player got into or out of the game | `inGame` |

- There is no event per feature. There are hundreds, and each fork has its own. A program looks at `row` instead.
- `value` covers every page, whether it is on the TV or not. Of the pages with `changes`, only the one on the TV.
- An empty comment line is sent every 15 seconds, so that both sides notice a lost connection.
- After a lost connection, the first event is the whole state again. Nothing has to be caught up.

**In a browser**

```js
const events = new EventSource(`http://${ps5}:8114/v1/events`);
events.addEventListener("value", e => {
    const change = JSON.parse(e.data);
    if (change.row === "god_mode") showGodMode(change.value);
});
```

**Anywhere else** it is text that is read line by line. `data:` is always a single line.

| Where | With |
|---|---|
| Android | OkHttp and its `okhttp-sse` add-on |
| Mac, iPhone | `URLSession`, reading the lines of the answer |
| Payload in C or C++ | A plain socket to `127.0.0.1` |
| Terminal | `curl -N http://.../v1/events` |

A browser connects again by itself. Other programs have to do that themselves.

## Using a row

```json
{"path": "self_menu", "row": "god_mode", "value": true}
{"x": -1200.5, "y": 700, "z": 30.25}
```

- A number is brought into its range. A choice takes the number of its name, from 0.
- The answer has the row as it is now, and what the menu told the player:

```json
{"ok": true, "message": "", "row": {"id": "god_mode", "kind": "toggle", "label": "God mode", "value": true}}
```

Some rows ask first, such as "Press again to clear this slot". The first press returns that text as `message`, and the
program sends the press again when the user agrees.

## Quick access, wheel, hotkeys and pins

`GET /v1/shortcuts` has the rows in their order. A menu without one of them leaves its list out.

```json
{
  "quick_access": [
    {"path": "self_menu", "row": "god_mode", "kind": "toggle", "label": "God mode", "value": true}
  ],
  "wheel": [
    {"path": "self_menu", "row": "full_heal", "kind": "action", "label": "Full heal", "wheelPage": 1}
  ],
  "hotkeys": [
    {"button": "up", "path": "self_menu", "row": "full_heal", "kind": "action", "label": "Full heal"},
    {"button": "down"}
  ],
  "pins": [{"path": "self_menu", "row": "old_row", "gone": true}]
}
```

`path` and `row` work in every other request too. `gone` is `true` for a row that the menu no longer has.

```json
{"list": "wheel", "path": "self_menu", "row": "god_mode", "place": 0}
{"list": "wheel", "path": "self_menu", "row": "god_mode", "wheelPage": 2}
{"list": "hotkeys", "path": "self_menu", "row": "god_mode", "button": "up"}
```

- `place` counts from 0. Without it, a new row comes last. With it, a row that is there already moves.
- The wheel has five pages of eight rows. Its list has them one after the other, and `wheelPage` is the number of the
  page, from 1. With `wheelPage` in a request, the row comes on that page, last or at `place` on it. The answer is `full`
  when the page has eight other rows. Without `wheelPage`, a new row comes on the first page with room, and `place` counts
  through the whole list: the rows in between move by one, also from one page to the next.
- A hotkey needs a `button`: `up`, `down`, `left`, `right`, `l1`, `l2`, `cross`, `circle`, `square` or `triangle`. **It
  replaces the row that was on it**, so ask the user first. The player holds R3 and R1 with it.
- `remove` takes the same fields. For a hotkey, `list` and `button` are enough.
- Both answer with all lists, as they are now.

## When it does not work

```json
{"ok": false, "error": "row_gone", "message": "This row is not there any more."}
```

| HTTP | `error` | When |
|---|---|---|
| 400 | `bad_request` | The request cannot be read |
| 404 | `page_gone`, `row_gone` | The path or row does not exist now |
| 404 | `picture_gone` | The game does not have this picture |
| 409 | `not_in_game` | A loading screen, or no save loaded |
| 409 | `not_now` | The menu is closed or does not use this button, or the player has the wheel open |
| 409 | `not_available` | Not in this version of the game |
| 409 | `not_addable` | A slider for a hotkey or the wheel, or a row of a page with `changes` |
| 409 | `full` | There is no room for more rows |
| 503 | `busy` | Too many requests wait, or the game did not answer in time, such as in its pause menu |

A program goes by `error`. `message` is for the user.

## How rows are found

By name, not by position, so that a new row does not break saved shortcuts. The IDs belong to the menu, not to the game:
they are the same in every version and language of the game, and in every fork with the same labels.

**From the label:** small letters, `_` for all that is not a letter or a digit, and nothing from brackets, so that a unit or
a count does not matter.

| Label | ID |
|---|---|
| God mode | `god_mode` |
| Health & body | `health_body` |
| Warn below (%, 0 = never) | `warn_below` |
| Spoilers (12) | `spoilers` |

**A fixed one**, where the label is not enough:

| When | How |
|---|---|
| A row is renamed | `Action("Restore health", heal).id("full_heal")` |
| Rows of a page have the same label | `Action("Reset", resetFront).id("reset_front")`. Without it, the second one is `reset_2` |
| Names in the player's language, such as cars and weapons | The English name, which the menu knows. "Pied-de-biche" is `crowbar` |

- A `path` is the IDs of the rows that lead to a page, with `/` between them. The first page is not part of it.
- A row that moves to another page gets another path. A program then gets `page_gone` or `row_gone`.
- A label without any letter or digit that can be used, such as a Japanese one, gets the number of its hash.

## Safety

- Off by default.
- When it is on, everything on the local network can use the menu: apps, scripts and web pages. The explanation of the
  setting says so.
- That includes any website that is open in a browser on the same network. Switch it off when it is not used.
- It must not be opened to the internet.
- Limits: 4 KB for a request, 8 connections of which 4 for events, 5 seconds for a request to come in.
- Every value is checked again in the core. Nothing gives direct access to game memory.

**For web pages:** a page from an `https://` site may not talk to an `http://` address in most browsers. A web program is
best served over `http://`, such as by a payload on the PS5.

## Versions

- The `v1` in the address only changes when old programs would break.
- New fields, events and requests can come at any time. Ignore what you do not know.

## Credit

The idea came from [ReSo72](https://github.com/ReSo72), who made [leonida-map](https://github.com/ReSo72/leonida-map), a
live map that works together with the menu. Have a look at it!
