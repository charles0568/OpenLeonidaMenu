#pragma once

/*
 * A message to the player. For a few seconds it stands where the selected row is explained, or where the menu would
 * start while that is closed. A new one takes the place of the last. The help texts of the game wait for each other
 * instead, so they would come too late for something done often.
 */

#include "ol/message.hpp"
#include "ol/types.hpp"

namespace ol {

enum class NoticeKind : uint8_t { None, News, Problem };

void showNotice(const Message &message, float seconds = 4.0F);

/* The same for why something did not work. */
void showProblemNotice(const Message &message);

/* None when there is no message. */
NoticeKind noticeKind();

/* From 1 to 0 in the moment after it came, so that it catches the eye. */
float noticeFlash();

/* nullptr when there is none any more. The first one is in English, and the other as the player sees it. */
const char *currentNotice();
const char *shownNotice();
void endNotice();

/* The player went on to another row. The message goes, unless it only just came. */
void endReadNotice();

/* Ends it with the menu it stood under, unless it only came as the menu closed. */
void endNoticeOfMenu();

} // namespace ol
