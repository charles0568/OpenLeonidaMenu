# Pages

`menu.hpp`, `icons.hpp`, `catalog.hpp`

A page is a title and an array of items. The menu does the rest: moving, scrolling and changing values.

```cpp
bool godMode;
int32_t speed;
int32_t weather;

constexpr IntRange speedRange = {.min = 100, .max = 500, .step = 50, .initial = 100};
constexpr const char *weatherNames[] = {"Sunny", "Rain", "Fog", nullptr};

constexpr Item items[] = {
    Section("Player"),
    Toggle("God mode", godMode).icon(icons::heart),
    Number("Speed", speed, speedRange, "%"),
    Action("Heal", [] { Player::current().heal(); }).needs(needs<Person::healthNeeds>),
    Section("World"),
    Choice("Weather", weather, weatherNames),
};

const Page examplePage = {.title = "Example", .items = items};
```

To show it, add `Submenu("Example", examplePage)` to another page, such as the first one in `menu/main.cpp`.

## Items

| Item | Row |
|---|---|
| `Section("Health")` | a heading |
| `Action("Heal", heal)` | runs `void heal()` or `void heal(const Item &item)` |
| `Toggle("God mode", godMode)` | a `bool` |
| `Number("Speed", speed, speedRange, "%")` | an `int32_t` with an `IntRange`, or a `float` with a `FloatRange` |
| `Choice("Weather", weather, weatherNames)` | one of a list of names that ends with `nullptr` |
| `Submenu("Vehicle", vehiclePage)` | opens another page |
| `Info("Position", write)` | text from `void write(TextWriter &out)` |

Add to an item what it needs, in any order:

| | |
|---|---|
| `.icon(icons::car)` | an icon, then optionally another color than its own, and another icon behind it |
| `.icons(list)` | for a choice whose icon depends on its value: an `Icon` for each name |
| `.color(0xE8705A)` | a small sample of that color on the row, or of what a function returns: see below |
| `.withoutPosition()` | for a choice between numbers: no "2 / 5" after the name |
| `.shows(write)` | for a submenu: a short text beside its arrow, such as what is chosen on its page. `write` gets a `TextWriter`, and the item when it asks for it |
| `.onChange(fn)` | after the user changes the value |
| `.onConfirm(fn)` | when the user presses Cross on a value, which then does not change |
| `.about("Cars drive over water")` | a sentence that is shown under the menu while the item is selected |
| `.with(&data)` | for the item's own functions, which get it back with `item.context<Data>()` |
| `.needs(needs<...>)` | greys the item out in game versions without these: see [natives.md](natives.md) |
| `.disabledWhile(isRandom)` | disables the item while this `bool` is on, for one that would do nothing then |

An explanation is for a name that does not say it all: what the item needs, which button works it, what stays when it is
switched off. It has room for two lines, about 90 characters, and gets smaller when it is longer. It stands above the menu
when there is no room below, and is left out when there is none at all. The user can switch it off with
`config.theme.showsExplanations`. An `Item` has the pointer in any case, so only the text itself takes memory. The text
has to stay in memory, like the label.

A sample is for a row that stands for a color, so that the player sees it before choosing. When it depends on the value,
give `color` a function, which returns `noColor` where there is no single honest one:

```cpp
constexpr const char *smokeNames[] = {"Natural", "Red", "Blue", nullptr};
constexpr uint32_t smokeColors[] = {noColor, 0xE02020, 0x2040E0};
int32_t smoke;

uint32_t smokeColor(const Item &item) {
    return smokeColors[*item.choice().index];
}

const Item smokeItems[] = {Choice("Smoke", smoke, smokeNames).color(smokeColor)};
```

The function is only called for rows in sight, but in every frame. The sample is at the right end, or beside the control,
so it leaves the icon alone. `rgb(red, green, blue)` makes a color from numbers up to 255, and `rgbOf` from parts up to 1.
`colorOf(part)` is the game's own color of a part of a [vehicle](vehicle.md#parts) or a [gun](inventory.md).

The names in `icons` say what they show. The game has many more for its map, which work by their name:
`icons::named("blip_store_tattoo")`.

`isMenuOpen()` tells whether the menu is open. `selectedItem()` is the row under the cursor, or `nullptr` while it is
closed. A feature can use it to show in the world what the row stands for.

## A list that changes

Make the page and its items without `const`, and fill them in the page's `opened` function.

```cpp
constexpr int32_t mostCars = 20;

Vehicle cars[mostCars];
Item carItems[mostCars];
int32_t carCount;

extern Page carsPage;

void repair(const Item &item) {
    item.context<Vehicle>().repair();
}

void findCars(const Page & /*page*/) {
    carCount = 0;
    eachNear(EntityKind::Vehicle, 50.0F, [](const Entity &entity) {
        if (carCount < mostCars) {
            cars[carCount] = entity.asVehicle();
            carItems[carCount] = Action("Repair this one", repair).with(&cars[carCount]);
            carCount++;
        }
    });
    carsPage.items = {carItems, carCount};
}

Page carsPage = {.title = "Cars nearby", .opened = findCars};
```

Cross on a number opens the console's keyboard to type one, which is brought into the range. A number with `onConfirm`
keeps Cross for that.

Square gives a number or a choice its normal value, when its variable is in a table of settings. A dot after the label
shows that the value is not the normal one.

R3 searches the shown page and the ones below it. It leaves out pages with an `opened` function, unless they say with
`keepsRows` that it fills them with the same rows each time, such as those of a catalog, or with `hasFixedRows` that it
only looks up the values of rows that are always there. Both are called again before a found row is used.

It looks for each word in the label of a row. Give a row more words to be found by with `.foundBy("banner ensign")`, and
an entry of a catalog with its `foundBy`, in a catalog with `usesFoundBy`: that is how `Karin` finds the cars that Karin
makes. When several catalogs have the same entries, give it to one of them, and such a search lists each entry once.
When the player types one of these words in full, the rows that have such words come first: `Karin` shows the cars to
spawn, and below them every other row with "Karin" in its label.

The player can only [add rows to something](shortcuts.md) from pages without that function, or with `hasFixedRows` or
`keepsRows`.

## Pictures

A page can show a picture of the selected item on a card beside the menu.

```cpp
Texture pictureOf(const Item &item) {
    return item.context<WeaponInfo>().picture;
}

Item weaponItems[1];

void fillWeapons(const Page & /*page*/) {
    const WeaponInfo &crowbar = *infoOf(Weapon::Crowbar);
    weaponItems[0] = Info(nameOf(crowbar), nullptr).with(&crowbar);
}

const Page weaponsPage = {.title = "Weapons", .items = weaponItems, .opened = fillWeapons, .picture = pictureOf};
```

The menu loads and releases the textures. A picture is shown twice as wide as high, or in the middle of the card when
it is `square`. One with `ownShape` gets the shape of the game's texture. A `name` of 0 is no picture, and neither is one
that the game does not have.

`pictureOf(part)` and `pictureOf(piece)` give the picture of a [vehicle part](vehicle.md#parts) or of
[clothes](clothes.md).

`.note` writes a short text beside the name of a page in the first list, when the user has chosen the *Categories* style:

```cpp
const Page notedPage = {.title = "About", .note = [](TextWriter &out) { out.append("v", version::menu); }};
```

## Long lists in groups

For a list such as all cars, a `Catalog` makes the pages: one with the groups, and one for each group with its entries
and their pictures.

```cpp
constexpr CatalogEntry guns[] = {
    {.name = "Crowbar", .id = static_cast<uint64_t>(Weapon::Crowbar)},
    {.name = "Sledgehammer", .id = static_cast<uint64_t>(Weapon::Sledgehammer)},
};
constexpr CatalogGroup groups[] = {{.name = "Heavy tools", .entries = guns}};

void give(const CatalogEntry &entry) {
    Player::current().inventory().giveWeapon(static_cast<Weapon>(entry.id));
}

extern Page toolsPage;

void openTools(const Page & /*page*/) {
    static Catalog catalog;
    catalog = {.groups = groups, .choose = give, .needs = needs<Inventory::weaponNeeds>};
    catalog.open(toolsPage);
}

Page toolsPage = {.title = "Tools", .opened = openTools};
```

With `gameNameOf` it shows the game's own names in the player's language.
