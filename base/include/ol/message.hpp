#pragma once

#include "ol/text.hpp"

namespace ol {

/*
 * What the menu tells the player, for showHelp(), showProblem() and ask(). A text alone is enough for most of them. One
 * that is put together has its parts behind it, as for TextWriter::write():
 *
 *     showHelp("Vehicle saved.");
 *     showHelp({"{1} is yours now.", nameOf(vehicle)});
 *     showHelp([&](TextWriter &out) {
 *         out.write("The code is {1}.", code);
 *         ...
 *     });
 */
class Message {
  public:
    explicit(false) Message(const char *text) { write(MenuText{text}); }
    explicit(false) Message(Name name) { write(name); }

    template <typename... Parts>
        requires(sizeof...(Parts) > 0)
    explicit(false) Message(const char *english, const Parts &...parts) {
        TextWriter(english_).write(english, parts...);
        ShownWriter(shown_).write(english, parts...);
    }

    /* The function is called twice, once for each language. */
    template <typename Write>
        requires requires(Write write, TextWriter &out) { write(out); }
    explicit(false) Message(Write write) {
        TextWriter english(english_);
        write(english);
        ShownWriter shown(shown_);
        write(shown);
    }

    /* What other programs get. */
    [[nodiscard]] const char *english() const { return english_; }

    /* What the player sees. */
    [[nodiscard]] const char *shown() const { return shown_; }

  private:
    template <typename Text> void write(const Text &text) {
        TextWriter(english_).append(text);
        ShownWriter(shown_).append(text);
    }

    char english_[200];
    char shown_[300];
};

} // namespace ol
