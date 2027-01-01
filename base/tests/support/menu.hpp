#pragma once

#include "ol/ol.hpp"

/* The menu the base is tested with. */

namespace ol::test {

extern bool flag;
extern int32_t speed;
extern int32_t color;
extern float size;
extern uint32_t numbers[4];
extern char name[8];
extern uint32_t lamp;  /* 0xFF8000 at first */
extern uint32_t paint; /* noColor at first */
extern int32_t lampChanges;

/* How often its feature's hooks ran. */
extern int32_t inits;
extern int32_t prepares;
extern int32_t frameCalls;
extern int32_t backgroundCalls;

/* What its feature hears about. A test sets what it needs. */
extern Events events;

/* Called by the feature's frame hook, if set. */
extern void (*onFrame)();

/* The same for the hooks on the render thread. */
extern void (*onRender)();
extern void (*onHudGone)();
extern void (*onPictures)();               /* the page with the pictures is opened */
extern void (*onFacts)(PictureFacts &out); /* on that page */
extern bool (*onStop)();
extern void (*onLeaveHud)();

/* What the row "No car" on that page has. */
extern Texture noCarPicture;

/* The last car that was chosen from the catalog. */
extern uint64_t car;

/* A page with a row for the chosen slot, and one with a row for each. */
extern int32_t slot;
extern const char *slotNames[2];
extern const char *const colorNames[];
extern int32_t usedSlot;

/* What the row "Delete the files" asks about. With none it says so, and with a reason it is disabled. */
extern int32_t files;
extern const char *whyNotDelete;

/* The switch of a feature without a `stop`. Whether the menu has it, set before test::start. */
extern bool plainSwitch;

/* What the row "Both" on the page "Doors" switches together. */
extern bool frontDoor;
extern bool rearDoor;
void usePlainSwitch(bool on);

/* Whether the menu has the quick wheel. Set it before test::start. */
void useQuickWheel(bool on);

/* The same for all that a row can be added to. */
void useShortcuts(bool on);

} // namespace ol::test
