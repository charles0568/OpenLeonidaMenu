# Player

`player.hpp`

The one with the controller. A `Player` is a [Person](person.md) who also has a wanted level and money, and who can
teleport.

```cpp
void helpOut() {
    const Player player = Player::current();
    player.heal();
    player.setWantedLevel(0);
    if (!player.addMoney(500, Account::Bank)) {
        showHelp("The bank did not take it.");
    }
}

constexpr Item items[] = {
    Action("Help me out", helpOut).needs(needs<Person::healthNeeds, Player::wantedNeeds, Player::moneyNeeds>),
};
```

The story changes who the player is, so ask for `Player::current()` again in every frame. It is empty in loading
screens.

| | |
|---|---|
| `lastVehicle()` | the vehicle they are in, or else the one they used last |
| `Player::teleport(place, arrival)`, `Player::isTeleporting()` | |
| `Player::teleportBack()` | to where the last teleport started; false when there was none |
| `wantedLevel()`, `setWantedLevel(stars)` | 0 to `Player::mostStars` |
| `money(account)`, `addMoney(amount, account)`, `takeMoney(amount, account)` | `Account::Cash` or `Account::Bank` |
| `mostToAdd(account)` | the game takes limited amounts at once |

## Teleporting

This loads the world there, and takes the vehicle along. `Arrival` says where it ends: at the exact place, on the
ground, or only where there is something to stand on.

`Arrival::Nearby` is for places that are meant for people, such as the one before a door. A person goes to the exact
place, and a vehicle to the nearest one around it where it can stand, turned so that it fits in. With the others, that
only happens to a vehicle when something is in its way. If there is no room anywhere, it goes to the place itself.

`Arrival::Level` is for a short way at the height where the player is, also through walls. They come to the floor of the
same storey, or go up and down with the ground. Where there is no such floor, they go down to the next one, or up when
the place is in the ground. Who flies, floats or dives keeps the height. It also needs `rayNeeds`:

```cpp
void goThroughTheWall() {
    const Player player = Player::current();
    Player::teleport(player.position() + (player.forward().horizontal() * 5.0F), Arrival::Level);
}

constexpr Item wallItem = Action("Through the wall", goThroughTheWall).needs(needs<Player::teleportNeeds, rayNeeds>);
```

A trailer comes along too, unless there is no room for it. What hangs on the hook of a tow truck stays where it is.

```cpp
Vec3 saved;

constexpr Item placeItems[] = {
    Action("Remember this place", [] { saved = Player::current().position(); }),
    Action("Go back", [] { Player::teleport(saved, Arrival::Ground); }).needs(needs<Player::teleportNeeds>),
};
```
