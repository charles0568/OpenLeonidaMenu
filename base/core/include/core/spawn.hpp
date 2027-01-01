#pragma once

/* The work behind requestPerson, requestProp, requestVehicle and changes of clothes, which takes some frames. */

namespace ol {

class Entity;

/* Adds one to madeEntities(). When that is full, the oldest one is no longer in it. */
void rememberMade(const Entity &entity);
void forgetMade();

void resetPersonSpawning();
void resetPropSpawning();
void resetVehicleSpawning();
void resetClothes();

/* Gives up what is not done yet, and what the game holds for it. Nobody is told. */
void stopPersonSpawning();
void stopPropSpawning();
void stopVehicleSpawning();
void stopClothes();

/* Whether a person, an object or a vehicle is on its way. */
bool isSpawning();
bool isPersonSpawning();
bool isPropSpawning();
bool isVehicleSpawning();

/* Call once per game frame while the player can play. */
void updatePersonSpawning();
void updatePropSpawning();
void updateVehicleSpawning();
void updateClothes();

} // namespace ol
