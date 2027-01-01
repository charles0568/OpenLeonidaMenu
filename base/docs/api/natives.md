# Beyond the classes

`native.hpp`, `memory.hpp`, `offsets.hpp`, `script_object.hpp`

For what has no function yet, you can call the game yourself. A **native** is a function that the game made for its own
scripts. The offsets files give it a name: `ol::natives` has those of the base, and `menu::natives` yours.

```cpp
void holdStill() {
    natives::entityFreeze.call(Player::current(), true);
}

void writeHealth(TextWriter &out) {
    out.append(natives::entityHealth.call<int32_t>(Player::current()));
}

constexpr Item items[] = {
    Info("Health", writeHealth).needs(needs<natives::entityHealth>),
    Action("Hold still", holdStill).needs(needs<natives::entityFreeze>),
};
```

Give `call` the type of the result, if you want it. Wrong arguments can crash the game: [NATIVES.md](../NATIVES.md) says
what fits, and how to find a native. [OFFSETS.md](../OFFSETS.md) shows how to add a name.

## What an item needs

A game version may not have everything. Most classes have a list of what they use, such as `particleNeeds` or
`Player::moneyNeeds`. Give it to the menu item, and the item is grey in a version without it:
`.needs(needs<Player::moneyNeeds, natives::entityFreeze>)`. In other code, ask with `areKnown(needs<...>)`, or with
`isKnown()` for a single name.

## Memory

```cpp
bool isLoading() {
    return memory::read<int32_t>(addresses::loading.get()) != 0;
}
```

`memory::write<float>(address, value)` writes, and `memory::follow(address, 0x10, 0x280)` follows a chain of pointers.
Null and wild addresses are refused: reads give 0, and writes give false. An address that looks right but is no longer
in use still crashes the game, so read pointers again each time instead of keeping them.

## Methods of the game's scripts

The game's own scripts are made of objects with methods, and offer some of them to each other under a name. For what no
native does, you can call such a method too:

```cpp
constexpr ScriptObject::Kind garageKind = {.id = 0x2c8cd7bd1508eaf5, .methods = 0xb9};

void showPlaces(const ScriptObject::Method &countPlaces) {
    const ScriptObject garage = ScriptObject::service(0x472d68eb, garageKind);
    uint64_t places = 0;
    if (garage.has(countPlaces) && garage.call(countPlaces, {}, &places)) {
        char text[64];
        TextWriter(text).append("Vehicles that have room: ", static_cast<int32_t>(places));
        showHelp(text);
    }
}
```

A method has its slot in the object, a name from the `values` of your offsets files for its place in the program, which
is different in every version, and its first 8 bytes: `{.slot = 0x33, .code = menu::values::garagePlaces, .starts = …}`.
Nothing is called unless the object is of that kind and the method is where you say. `call` also returns false while the
script is busy: ask `isReady()` and try again in the next frame. The game moves its objects, so look for them again each
time.
