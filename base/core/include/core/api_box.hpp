#pragma once

#include "ol/types.hpp"

namespace ol {

/*
 * The part of the shared block for other programs. The loader is their server: it passes on what they ask, and the core
 * answers in its next frame. Each field is written by one side only.
 */
struct ApiBox {
    enum class Call : uint32_t {
        None,
        Menu,
        Open,
        Close,
        Button,
        Page,
        Set,
        Press,
        Teleport,
        Picture,
        Shortcuts,
        Add,
        Remove,
    };
    enum class Value : uint32_t { None, Switch, Number, Color };

    struct Request {
        static constexpr int32_t pathSize = 256;
        static constexpr int32_t rowSize = 64;
        static constexpr int32_t buttonSize = 16;
        static constexpr int32_t listSize = 16;

        uint32_t number; /* a request that is not complete yet, or was withdrawn, has another one than `asked` */
        Call call;
        Value kind; /* of the value */
        uint32_t hasHeight;
        uint32_t saysYes; /* to what the row asks */
        double value;     /* noColor for a color that is none */
        uint64_t picture;
        float x;
        float y;
        float z;
        char path[pathSize];
        char row[rowSize];
        char button[buttonSize];
        char list[listSize]; /* such as "wheel" */
        uint32_t hasPlace;
        int32_t place;      /* in the list, from 0 */
        uint32_t wheelPage; /* its number, or 0 for a place in the whole list */
    };

    /* An event without text is about the whole menu, which the loader then asks for. */
    struct Event {
        char name[16];
        char json[1008];
    };

    static constexpr int32_t answerSize = 0x80000;
    static constexpr uint32_t eventCount = 512;

    /* --- By the loader --- */
    Request request;
    volatile uint32_t asked;      /* the number of the request. It comes last, and tells that the rest is there. */
    volatile uint32_t listeners;  /* programs that wait for events. Without any, there are none. */
    volatile uint32_t eventsRead; /* so many in all */

    /* --- By the core --- */
    volatile uint32_t isAllowed; /* by the player, to have a server at all */
    volatile uint32_t isInGame;
    volatile uint32_t gameFrames; /* since the menu was loaded */
    volatile uint32_t menuFrames; /* those of them in which it had its turn */
    volatile uint32_t answered;   /* the number of the request, last */
    uint32_t status;              /* as in HTTP */
    uint32_t length;
    char answer[answerSize];
    volatile uint32_t eventsWritten; /* the place is this % eventCount */
    Event events[eventCount];
};

} // namespace ol
