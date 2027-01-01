# Vehicle

`vehicle.hpp`, `vehicle_part.hpp`, `vehicle_list.hpp`, `vehicle_model.hpp`, `vehicle_room.hpp`, `towing.hpp`

Cars, boats, aircraft and trailers. A `Vehicle` is an [Entity](entity.md) that also has seats, an engine, fuel and
parts.

```cpp
void makeLikeNew() {
    if (const Vehicle vehicle = Player::current().lastVehicle()) {
        vehicle.repair();
        vehicle.wash();
        vehicle.setFuel(1.0F);
        vehicle.putOnGround();
    } else {
        showHelp("You have not used a vehicle yet.");
    }
}

constexpr Item items[] = {
    Action("Like new", makeLikeNew).needs(needs<Vehicle::repairNeeds, natives::vehicleWash, natives::vehicleSetFuel>),
};
```

| | |
|---|---|
| `seatCount()`, `insideSeatCount()`, `isSeatFree(seat)` | `seats::driver`, `seats::passenger`, then 1, 2 and so on |
| `repair()`, `repairEngine()`, `wash()`, `explode()` | |
| `startEngine()`, `letEngineStop()`, `setFuel(amount)` | |
| `putOnGround()` | on its wheels |
| `hasTrailer()`, `attachTrailer(trailer)`, `detachTrailer()` | the game lets go in its next frame |
| `dropLoad()` | what hangs on the hook of a tow truck |
| `Towing::of(vehicle)` | its hitch and hook in the memory of the game |
| `partIn(slot)`, `parts(room)`, `fittingParts(room)` | what it wears, and what it can wear |
| `fit(part)`, `takeOff(slot)`, `wear(parts)` | |

To make a new one, see [spawning.md](spawning.md).

## Parts

A `VehiclePart` is an engine, a bumper or a livery, for example, and `PartSlot` is where it goes. The lists are long,
so you give the room for them. This puts the first spoiler that fits on a car:

```cpp
void addSpoiler() {
    static VehiclePart room[mostFittingParts];
    const Vehicle vehicle = Player::current().vehicle();
    for (const VehiclePart &part : vehicle.fittingParts(room)) {
        if (part.slot == PartSlot::Spoiler) {
            vehicle.fit(part);
            return;
        }
    }
    showHelp("No spoiler fits on this one.");
}
```

`nameOf(part)` is its name in the player's language, or `nullptr` for the many parts without one. `part.id` is a number
that you can save in the settings, and `partOf(id)` gives the part again.

`colorOf(part)` is the color that the game's own shops show for a paint, a tint, a neon light and the like. It does not
depend on the language, and is `noColor` for all other parts and for those without a single color, such as a pattern.
Glass is shown as if it lay on white.

`pictureOf(part)` is the picture that those shops show for rims, tyres, plates and most liveries, for a page with
[pictures](pages.md#pictures). Its `name` is 0 for a part without one.

## Names and pictures

`vehicle_list.hpp` has what a menu shows about each vehicle.

```cpp
void logBoats() {
    for (const VehicleInfo &info : vehiclesOf(VehicleKind::Boat)) {
        log(nameOf(info));
    }
}

void writeVehicle(TextWriter &out) {
    const uint64_t model = Player::current().vehicle().model();
    const VehicleInfo *info = infoOf(static_cast<VehicleModel>(model));
    out.append(info ? nameOf(*info) : "-");
}

constexpr Item infoItems[] = {Info("Vehicle", writeVehicle)};
```

`nameOf(info)` is the name in the player's language, or the English one when the game has not loaded its own. It can
change while the game runs, so ask for it again instead of keeping it.

`info.make` is who makes it in the game, such as `Karin`, and empty for a vehicle without one. It is the same in every
language.

## Room

`vehicle_room.hpp` tells where a vehicle fits. A `VehicleSize` comes from its model, and a `VehiclePose` is how it stands
somewhere. This moves a car three metres to its right, if nothing is there:

```cpp
void stepAside() {
    const Vehicle vehicle = Player::current().vehicle();
    const VehicleSize size(vehicle);
    VehiclePose pose = size.poseOf(vehicle);
    pose = pose.movedBy(pose.right * 3.0F);
    if (size && findGround(pose.ground, vehicle, pose.ground) && size.fitsIn(pose, vehicle)) {
        putVehicle(vehicle, size, pose, true);
    }
}

constexpr Item roomItems[] = {Action("Step aside", stepAside).needs(needs<vehicleRoomNeeds>)};
```
