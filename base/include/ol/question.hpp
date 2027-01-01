#pragma once

#include "ol/kept_function.hpp"
#include "ol/message.hpp"

/*
 * Asks the player before something that cannot be undone, or that would be bad to do by mistake:
 *
 *     void deleteCar(const Item &row) {
 *         const int32_t car = row.context<Slot>().number;
 *         ask("Delete this car?", "It is gone for good.", [car] { cars[car] = {}; });
 *     }
 *
 * The question stands in the middle of the screen, with Yes and No, and the game nearly stands still meanwhile. The
 * function only runs after Yes. It may be long after the question, so check again what may have changed.
 */

namespace ol {

namespace detail {

void ask(const Message &title, const Message &text, const KeptFunction &yes);

} // namespace detail

/* `title` is the question, in up to about 30 letters. `text` says what matters about it, in up to about 90.
 *
 * Ask while the row is used, not some frames later: only then do its circle and check mark wait for the answer, and
 * another program that uses the row gets the question.
 *
 * `yes` is a function or a lambda. It may remember a few things by value, such as [vehicle]. */
template <typename Yes> void ask(const Message &title, const Message &text, Yes yes) {
    detail::ask(title, text, detail::KeptFunction(yes));
}

} // namespace ol
