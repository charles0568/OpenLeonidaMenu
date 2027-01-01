#pragma once

#include "core/nav.hpp"
#include "ol/theme.hpp"

/* How the menu moves from what it showed to what it shows now. Only the drawing takes that time: what is selected and
 * what the buttons do have changed already. */

namespace ol {

/* A number on its way to another one. It counts time and not frames, as those are not all as long. */
class Glide {
  public:
    explicit constexpr Glide(float seconds) : usual_(seconds), length_(seconds), age_(seconds) {}

    /* With a new goal on the way to the last one, it is there at once. So it never falls behind. */
    void goTo(float goal);
    void go(float from, float goal);

    /* From where it is now, always as fast. When it always gets there just as the next goal comes, it never stops. */
    void goEvenlyTo(float goal, float seconds);

    void jumpTo(float goal);
    void finish() { age_ = length_; }

    /* Every frame, after the above: the frame in which it starts counts too. */
    void advance(float seconds) { age_ += seconds; }

    [[nodiscard]] float at() const;
    [[nodiscard]] float goal() const { return to_; }

  private:
    float usual_;
    float length_;
    float age_;
    bool isEven_ = false;
    float from_ = 0.0F;
    float to_ = 0.0F;
};

/* Where things are in this frame. */
struct Movement {
    float opacity = 0.0F;     /* of the menu, 0 when nothing of it is on the screen */
    float slide = 0.0F;       /* of the page: from 1 (right) or -1 (left) to 0, its place */
    float bar = 0.0F;         /* of the selected row, in rows below the first one in sight */
    float categoryBar = 0.0F; /* the same beside the page */
    float scroll = 0.0F;      /* rows above the first one in sight, for the scroll bar */
    float control = 0.0F;     /* of the selected row: see controlPosition */
};

/* From now on, nothing of the menu is on the screen. */
void resetMovement();

/* Every frame, after the navigation. */
Movement updateMovement(const Navigation &navigation, const Theme &theme, float seconds);

} // namespace ol
