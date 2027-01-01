#pragma once

#include "core/nav.hpp"
#include "ol/question.hpp"

/* What the core does with a question for the player: see ol/question.hpp. */

namespace ol {

/* The window with Yes and No. */
extern const Page questionPage;

/* What matters about it, as the player sees it. */
const char *shownQuestionText();

void resetQuestion();

/* Whether one was asked in this frame and is not on the screen yet. */
bool isQuestionAsked();

/* The row that asked, to count as used after Yes. */
void noteUseAfterYes(const RowPath &path);

/* Every frame, after the navigation: shows a question, and does what the player answered. Returns whether the menu,
 * which was only open for the question, is closed again. */
bool followQuestion(Navigation &navigation, bool canShow);

/* Exists while a row is used. The question goes away when the row is disabled in the meantime. */
class RowInUse {
  public:
    explicit RowInUse(const Item &row);
    ~RowInUse();
    RowInUse(const RowInUse &) = delete;
    RowInUse &operator=(const RowInUse &) = delete;

  private:
    const Item *before_;
};

/* Exists while another program uses a row. It gets the question instead of the TV, where nobody may be. */
class ProgramInUse {
  public:
    /* `saysYes` when it knows the question already. */
    explicit ProgramInUse(bool saysYes);
    ~ProgramInUse();
    ProgramInUse(const ProgramInUse &) = delete;
    ProgramInUse &operator=(const ProgramInUse &) = delete;

    /* What was asked, or nullptr. It stays until the next one. */
    [[nodiscard]] static const char *question();
};

} // namespace ol
