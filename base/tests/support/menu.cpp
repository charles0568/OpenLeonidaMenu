#include "menu.hpp"

namespace ol {

namespace {

constexpr uint32_t white = 0xFFFFFF;
constexpr uint32_t dark = 0x0A0A0A;
constexpr uint32_t quiet = 0x8C8C8C;

constexpr Fill plain(uint32_t color, int32_t opacity = 100) {
    return {.from = color, .to = color, .direction = Direction::Right, .opacity = opacity};
}

constexpr TextStyle textOf(int32_t size) {
    return {.font = TextFont::Condensed, .size = size};
}

constexpr RowLook rowWith(uint32_t controls, uint32_t behind) {
    return {
        .text = white,
        .value = white,
        .counter = quiet,
        .arrow = white,
        .icon = white,
        .changedDot = controls,
        .disabled = quiet,
        .sampleBorder = quiet,
        .circle = white,
        .checkmark = white,
        .switchOn = {.background = plain(controls), .border = controls, .knob = behind},
        .switchOff = {.background = plain(behind), .border = quiet, .knob = quiet},
        .slider = {.filled = controls, .empty = quiet, .knob = white},
    };
}

/* Most colors are the same, but for the ones that a test looks at. */
constexpr Look lookWith(uint32_t main, uint32_t other) {
    const Fill selection = {.from = main, .to = other, .direction = Direction::Right, .opacity = 100};
    const TextBarLook title = {.background = plain(main), .text = white, .style = textOf(34)};
    return {
        .header = {.height = 190, .align = Align::Center},
        .menu =
            {
                .background = plain(dark, 90),
                .gameBrightness = 45,
                .radius = 15,
                .border = {.color = main, .width = 0},
                .lines = {.color = main, .width = 0},
            },
        .title = {.bar = title, .counter = white, .previousPage = quiet},
        .rows = {.height = 56, .style = textOf(34), .switchRadius = 12, .sliderRadius = 12, .sliderKnob = 22},
        .row = rowWith(main, dark),
        .selectedRow = rowWith(white, other),
        .selection =
            {
                .background = selection,
                .radius = 0,
                .margin = 0,
                .edge = {.color = other, .width = 8},
                .flash = white,
                .flashStrength = 45,
            },
        .heading = {.text = white, .style = textOf(32), .lines = {.color = main, .width = 3}},
        .scrollbar = {.bar = main, .background = plain(dark, 75), .radius = 5},
        .buttonHints = {.background = plain(other), .text = white, .style = textOf(28)},
        .explanation = {.background = plain(dark, 95), .text = white, .style = textOf(28)},
        .message = {.background = plain(main, 97), .text = white, .style = textOf(36)},
        .problem = {.background = plain(0xC8281E, 97), .text = white, .style = textOf(36)},
        .card =
            {
                .background = plain(dark, 85),
                .title = title,
                .bars =
                    {
                        .text = white,
                        .value = white,
                        .style = textOf(28),
                        .filled = main,
                        .empty = quiet,
                        .radius = 4,
                    },
            },
        .colorPicker =
            {
                .marker = 0xFEFEFE,
                .markerEdge = 0x010101,
                .border = quiet,
                .text = white,
                .value = main,
                .style = textOf(28),
                .radius = 8,
            },
        .wheel =
            {
                .style = textOf(44),
                .slice =
                    {.background = plain(dark, 90), .text = white, .state = white, .disabled = quiet, .icon = white},
                .selectedSlice =
                    {
                        .background = selection,
                        .text = white,
                        .state = white,
                        .disabled = quiet,
                        .icon = white,
                    },
                .switchedOn = main,
                .page = quiet,
                .middle = {.background = plain(dark, 94), .text = white, .style = textOf(34)},
                .title = white,
                .titleStyle = textOf(56),
            },
    };
}

constexpr BuiltInTheme themes[] = {
    {.name = "Red", .look = lookWith(0xFF0000, 0x800000)},
    {.name = "Green", .look = lookWith(0x00FF00, 0x008000)},
    {.name = "Blue", .look = lookWith(0x0000FF, 0x000080)},
};

} // namespace

const List<const BuiltInTheme> builtInThemes = themes;

namespace test {

bool flag;
int32_t speed;
int32_t color;
float size;
uint32_t numbers[4];
char name[8];
uint32_t lamp;
uint32_t paint;
int32_t lampChanges;
int32_t inits;
int32_t prepares;
int32_t frameCalls;
int32_t backgroundCalls;
Events events;
void (*onFrame)();
void (*onRender)();
void (*onHudGone)();
void (*onPictures)();
void (*onFacts)(PictureFacts &out);
bool (*onStop)();
void (*onLeaveHud)();
bool plainSwitch;
bool frontDoor;
bool rearDoor;
Texture noCarPicture;
uint64_t car;
int32_t slot;
const char *slotNames[2] = {"", ""};
const char *const colorNames[] = {"Red", "Green", "Blue", nullptr};
int32_t usedSlot;
int32_t files;
const char *whyNotDelete;

namespace {

constexpr IntRange speedRange = {.min = 0, .max = 10, .step = 1, .initial = 3};
constexpr FloatRange sizeRange = {.min = 0.5F, .max = 2.0F, .step = 0.25F, .initial = 1.0F, .decimals = 2};

constexpr Setting settings[] = {
    {"flag", flag, true},      {"speed", speed, speedRange},
    {"size", size, sizeRange}, {"color", color, colorNames, 1},
    {"numbers", numbers},      {"name", name},
    {"lamp", lamp, 0xFF8000},  {"paint", paint},
};

LastUsed lastBoats;
constexpr Setting boatSettings[] = {{"last_boats", lastBoats.numbers()}};
const Feature boatFeature = {.settings = boatSettings};

const Feature feature = {
    .settings = settings,
    .init = [] { inits++; },
    .background = [] { backgroundCalls++; },
    .frame =
        [] {
            frameCalls++;
            if (onFrame) {
                onFrame();
            }
        },
    .events = &events,
    .render =
        [] {
            if (onRender) {
                onRender();
            }
        },
    .hudGone =
        [] {
            if (onHudGone) {
                onHudGone();
            }
        },
    .stop = [] { return !onStop || onStop(); },
    .leaveHud =
        [] {
            if (onLeaveHud) {
                onLeaveHud();
            }
        },
};

constexpr Setting plainSettings[] = {{"plain", plainSwitch, false}};
const Feature plainFeature = {.settings = plainSettings};
const Feature emptyFeature = {};

constexpr Item innerItems[] = {
    Toggle("Flag", flag),
    Number("Speed", speed, speedRange, "x"),
};
constexpr Page innerPage = {.title = "Inner Page", .items = innerItems};

/* The second one is square. */
constexpr Texture pictures[] = {{.name = 0xA1}, {.name = 0xB1, .square = true}, {.name = 0xC1, .ownShape = true}};

constexpr Item pictureItems[] = {
    Section("Cars"),
    Info("Car A", nullptr).with(&pictures[0]).color(0x1a2b3c),
    Info("Car B", nullptr).with(&pictures[1]).dotWhile([](const Item &item) { return item.hasContext(); }),
    Info("No car", nullptr).with(&noCarPicture),
    Info("Car C", nullptr).with(&pictures[2]),
};
constexpr Page picturePage = {
    .title = "Cars",
    .items = pictureItems,
    .opened =
        [](const Page & /*page*/) {
            if (onPictures) {
                onPictures();
            }
        },
    .picture = [](const Item &item) { return item.context<Texture>(); },
    .facts =
        [](PictureFacts &out, const Item & /*item*/) {
            if (onFacts) {
                onFacts(out);
            }
        },
    .hasFixedRows = true,
};

constexpr CatalogEntry fastCars[] = {{.name = "Rocket", .id = 11}, {.name = "Comet", .id = 12}};
constexpr CatalogEntry slowCars[] = {{.name = "Tractor", .id = 21}, {.name = "Truck", .id = 22}};
constexpr CatalogGroup carGroups[] = {{.name = "Fast", .entries = fastCars}, {.name = "Slow", .entries = slowCars}};
constexpr Catalog garage = {.groups = carGroups, .choose = [](const CatalogEntry &entry) { car = entry.id; }};
Page garagePage = {
    .title = "Garage",
    .opened = [](const Page & /*page*/) { garage.open(garagePage); },
    .keepsRows = true,
};

constexpr CatalogEntry spareParts[] = {{.name = "Anchor", .id = 41}};
constexpr CatalogGroup partGroups[] = {{.name = "Spare", .entries = spareParts}};
constexpr Catalog parts = {.groups = partGroups, .choose = [](const CatalogEntry &entry) { car = entry.id; }};
Page partsPage = {
    .title = "Boat parts",
    .opened = [](const Page & /*page*/) { parts.open(partsPage); },
    .keepsRows = true,
};
constexpr Item partsItem = Submenu("Boat parts", partsPage);

constexpr CatalogEntry smallBoats[] = {{.name = "Canoe", .id = 31, .picture = {.name = 0xD1}},
                                       {.name = "Raft", .id = 32}};
constexpr CatalogEntry bigBoats[] = {{.name = "Ferry", .id = 33}};
constexpr CatalogGroup boatGroups[] = {{.name = "Small", .entries = smallBoats}, {.name = "Big", .entries = bigBoats}};
constexpr Catalog harbor = {
    .groups = boatGroups,
    .choose =
        [](const CatalogEntry &entry) {
            car = 1000 + entry.id;
            lastBoats.add(entry);
        },
    .above = &partsItem,
    .lastUsed = &lastBoats,
};
Page harborPage = {
    .title = "Harbor",
    .opened = [](const Page & /*page*/) { harbor.open(harborPage); },
    .keepsRows = true,
};

constexpr Page nearbyPage = {.title = "Nearby", .items = innerItems, .opened = [](const Page & /*page*/) {}};

constexpr IntRange slotRange = {.min = 1, .max = 2, .step = 1, .initial = 1};
char slotLabels[2][16];
void useSlot(const Item &item) {
    usedSlot = item.context<int32_t>();
}
constexpr int32_t slotNumbers[] = {1, 2};
constexpr Item allSlotItems[] = {
    Action(slotLabels[0], useSlot).with(&slotNumbers[0]).id("slot_1"),
    Action(slotLabels[1], useSlot).with(&slotNumbers[1]).id("slot_2"),
};
constexpr Page allSlotsPage = {
    .title = "All slots",
    .items = allSlotItems,
    .opened =
        [](const Page & /*page*/) {
            for (int32_t i = 0; i < count(slotLabels); i++) {
                TextWriter(slotLabels[i]).append(slotNames[i]);
            }
        },
    .hasFixedRows = true,
};
constexpr Item slotItems[] = {
    Number("Slot", slot, slotRange),
    Action("Use the slot", [] { usedSlot = slot; }).addedAs([](TextWriter &out) {
        out.append("all_slots/slot_", slot);
    }),
    Submenu("All slots", allSlotsPage),
};
constexpr Page slotsPage = {.title = "Slots", .items = slotItems};

void askToDelete() {
    if (files == 0) {
        showProblem("There are no files.");
        return;
    }
    char text[64];
    TextWriter(text).append("There are ", files, ". They are gone for good.");
    ask("Delete the files?", text, [] { files = 0; });
}
constexpr Item fileItems[] = {
    Info("Number of files", [](TextWriter &out) { out.append(files); }),
    Action("Delete the files", askToDelete).disabledFor([] { return whyNotDelete; }),
    Submenu("Language", languagePage),
};
constexpr Page filesPage = {.title = "Files", .items = fileItems};

constexpr Item colorItems[] = {
    ColorPicker("Lamp", lamp).onChange([](const Item & /*item*/) { lampChanges++; }),
    ColorPicker("Paint", paint),
};
constexpr Page colorsPage = {.title = "Lamps", .items = colorItems};

constexpr bool *const doors[] = {&frontDoor, &rearDoor};
constexpr Item doorItems[] = {
    ToggleGroup("Both", doors),
    Toggle("Front", frontDoor),
    Toggle("Rear", rearDoor),
};
constexpr Page doorsPage = {.title = "Doors", .items = doorItems};

constexpr Item mainItems[] = {
    Submenu("Inner", innerPage),
    Number("Scale", config.theme.scale, layout::scale, "%"),
    Submenu("Pictures", picturePage),
    Submenu("Wheel", quickWheelPage),
    Submenu("Quick access", quickAccessPage),
    Submenu("Hotkeys", hotkeysPage),
    Submenu("Garage", garagePage),
    Submenu("Harbor", harborPage),
    Submenu("Nearby", nearbyPage),
    Submenu("Slots", slotsPage),
    Submenu("Files", filesPage),
    Submenu("Lamps", colorsPage),
    Submenu("Doors", doorsPage),
};
constexpr Page mainPage = {.title = "Main Page", .items = mainItems};

const Feature *features[] = {
    &emptyFeature, &feature, &emptyFeature, &emptyFeature, &emptyFeature, &emptyFeature, &boatFeature,
};

} // namespace

void usePlainSwitch(bool on) {
    features[0] = on ? &plainFeature : &emptyFeature;
}

void useQuickWheel(bool on) {
    features[2] = on ? &quickWheelFeature : &emptyFeature;
}

void useShortcuts(bool on) {
    useQuickWheel(on);
    features[3] = on ? &quickAccessFeature : &emptyFeature;
    features[4] = on ? &hotkeysFeature : &emptyFeature;
    features[5] = on ? &pinsFeature : &emptyFeature;
}

} // namespace test

const MenuDefinition menuDefinition = {
    .firstPage = test::mainPage,
    .features = test::features,
    .prepare = [] { test::prepares++; },
};

} // namespace ol
