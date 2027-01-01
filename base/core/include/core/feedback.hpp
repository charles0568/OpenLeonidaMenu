#pragma once

#include "core/nav.hpp"

/* What the menu shows on a row after the player used it; see ol/feedback.hpp. */

namespace ol {

enum class Mark : uint8_t { None, Working, Done };

/* How a row looks right now. */
struct RowAnswer {
    Mark mark = Mark::None;
    float markAlpha = 1.0F;
    float flash = 0.0F; /* how bright it is lit, 1 at first */
    float shift = 0.0F; /* to the side, in stage units at a scale of 100% */
    float turn = 0.0F;  /* of the circle, in radians */
};

void resetFeedback();

/* After the navigation: what the player did in this frame. */
void answerUse(const NavigationEvents &events);

/* Every frame, after that. */
void updateFeedback(float seconds);

/* What the player answered to the question of the row that was used last. */
void answerForUsedRow(bool isYes);

/* Tells the player why a row cannot be used now. */
void explainRefusal(const Item &item);

/* The reason to show for a row that is disabled. */
const char *whyDisabled(const Item &item);

RowAnswer answerOf(const Page &page, int32_t row);

} // namespace ol
