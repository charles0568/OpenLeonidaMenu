#pragma once

#include "ol/events.hpp"
#include "ol/menu.hpp"
#include "ol/settings.hpp"

namespace ol {

/*
 * Something the menu does besides showing its pages. Every hook is optional and runs on the game's
 * script thread, where natives can be called, unless it says otherwise. Keep them short: the game waits
 * for them.
 */
struct Feature {
    List<const Setting> settings;

    void (*init)() = nullptr;       /* once, after the settings are loaded */
    void (*background)() = nullptr; /* every frame, also in loading screens, before `frame` */
    void (*frame)() = nullptr;      /* every frame while the player is in control */
    const Events *events = nullptr; /* when something happens, such as a death: see events.hpp */

    /* These two run on the game's render thread, where gfx.hpp works and natives cannot be called. */
    void (*render)() = nullptr;  /* each time the game draws its HUD */
    void (*hudGone)() = nullptr; /* the HUD went, with every object that was opened or made in it */

    /* For when another build of the menu takes the place of this one while the game runs. */

    /* Gives the game back as it was. It is called again in each frame until it returns true, for what takes a while.
     * `frame` goes on, also for about a second afterwards, so it is enough to switch off what `frame` undoes by itself.
     * Without this, the feature's saved switches that are off at first are switched off. */
    bool (*stop)() = nullptr;

    /* On the render thread, some time after `stop`: to take out of the HUD, and release, what was put in it. */
    void (*leaveHud)() = nullptr;
};

/* What the menu is made of. */
struct MenuDefinition {
    const Page &firstPage;
    List<const Feature *const> features;

    void (*prepare)() = nullptr; /* once, before anything looks at the pages: for pages that are put together first */
};

/* Provided by menu/main.cpp. */
extern const MenuDefinition menuDefinition;

} // namespace ol
