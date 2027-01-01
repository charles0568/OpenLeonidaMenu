#pragma once

#include "ol/vehicle_room.hpp"

namespace ol {

/* What the player's vehicle tows during a teleport. The game moves the vehicle alone and would leave it hanging on a
 * trailer far away. So the trailer is let go first, moved after it, and hooked on again. What hangs on the hook of a
 * tow truck stays where it is. */
class Rig {
  public:
    /* Before the vehicle moves or is frozen. */
    void start(const Vehicle &puller);

    /* The game takes some frames for it. */
    [[nodiscard]] bool isLettingGo() const;

    void hold() const;
    void stopFall() const;

    /* Once the vehicle is at its place. A trailer without room there stays behind. */
    void land();

    /* Puts the trailer where it belongs again. Returns false when it has to stay behind. */
    bool follow() const;

    /* Call it every frame. */
    void update();

  private:
    void hookOn();
    void rouse() const;

    Vehicle puller_;
    Vehicle trailer_;
    /* How the trailer was, seen from the vehicle: to the right, ahead and up. */
    Vec3 place_;
    Vec3 forward_;
    Vec3 right_;
    uint32_t landed_ = 0; /* a paced frame */
    uint8_t stays_ = 0;   /* of the hitch */
    bool hadLoad_ = false;
    bool comes_ = false;      /* along with the vehicle */
    bool isSettling_ = false; /* for a moment after it landed */
};

} // namespace ol
