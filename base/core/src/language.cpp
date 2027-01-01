#include "core/language.hpp"

#include "core/host.hpp"
#include "core/row_id.hpp"
#include "core/translation.hpp"
#include "ol/game.hpp"
#include "ol/game_text.hpp"
#include "ol/icons.hpp"
#include "ol/weapon_list.hpp"

namespace ol {

char chosenLanguage[LanguageName::fileSize];

namespace {

constexpr char english[] = "english";
constexpr int32_t none = -1;

LanguageBox &box() {
    return host()->shared->languages;
}

int32_t languageCount() {
    return clamp(box().count, 0, LanguageBox::most);
}

int32_t findLanguage(const char *file) {
    for (int32_t i = 0; i < languageCount(); i++) {
        if (sameText(box().languages[i].file, file)) {
            return i;
        }
    }
    return none;
}

/* --- What the game can show ------------------------------------------------------------------- */

Letters lettersOfGame = Letters::European;
bool isGameTraditional; /* in the Chinese of Taiwan and Hong Kong */
bool areLettersKnown;

/* For the words "basketball" and "traditional Chinese", which mainland China writes in another way. */
bool isTraditional(const char *text) {
    constexpr const char *letters[] = {"籃", "體", "繁"};
    for (; *text != '\0'; text += letterSize(text)) {
        for (const char *const letter : letters) {
            if (sameBytes(text, letter, static_cast<size_t>(letterSize(letter)))) {
                return true;
            }
        }
    }
    return false;
}

/* The name of any common thing tells which language the game runs in. The game unloads its texts for a loading screen,
 * and a look at them then could crash it. Its language only changes there, so one look after each is enough. */
void learnLetters() {
    areLettersKnown = areLettersKnown && isInPlay();
    if (areLettersKnown || !isInPlay()) {
        return;
    }
    if (const char *const name = gameText(infoOf(Weapon::Crowbar)->textKey)) {
        lettersOfGame = lettersOf(name);
        const char *const ball = gameText(infoOf(Weapon::Basketball)->textKey);
        isGameTraditional = ball && isTraditional(ball);
        areLettersKnown = true;
    }
}

bool canShow(const LanguageName &language) {
    return language.letters == Letters::European || language.letters == lettersOfGame;
}

/* European letters do not tell which language it is. */
bool isLikeGame(const LanguageName &language) {
    return language.letters != Letters::European && language.letters == lettersOfGame &&
           isTraditional(language.name) == isGameTraditional;
}

/* Until the player chooses one, it is that of the game when it is there, or else English. */
int32_t chosenPlace() {
    if (chosenLanguage[0] != '\0') {
        return findLanguage(chosenLanguage);
    }
    for (int32_t i = 0; i < languageCount(); i++) {
        if (isLikeGame(box().languages[i])) {
            return i;
        }
    }
    return findLanguage(english);
}

/* --- Its texts -------------------------------------------------------------------------------- */

constexpr int32_t framesUntilUnused = 10; /* what a render started with may still be on its way */
constexpr int32_t framesBetweenLooks = 30;

Translation texts;
int32_t usedPlace; /* whose texts are there or on the way, or `none` for those in the code */
int32_t looksIn;   /* frames */
int32_t asksIn;    /* the same, or 0 when nothing is to be asked */
uint32_t requests;
bool isWaiting;

int32_t placeToUse() {
    const int32_t chosen = chosenPlace();
    const int32_t place = chosen != none && canShow(box().languages[chosen]) ? chosen : findLanguage(english);
    return place != none && box().languages[place].isAsInCode == 0 ? place : none;
}

void goTo(int32_t place) {
    useTranslation(nullptr);
    usedPlace = place;
    isWaiting = false;
    asksIn = place != none ? framesUntilUnused : 0;
}

void ask() {
    constexpr uint32_t mostRequests = 0xffff;
    requests = (requests % mostRequests) + 1;
    const uint32_t place = static_cast<uint32_t>(usedPlace) + 1;
    __atomic_store_n(&box().wanted, (requests << LanguageBox::placeBits) | place, __ATOMIC_RELEASE);
    isWaiting = true;
}

void takeAnswer() {
    if (__atomic_load_n(&box().answer.wanted, __ATOMIC_ACQUIRE) != box().wanted) {
        return;
    }
    isWaiting = false;
    texts = Translation::in(box().table, clamp<size_t>(box().answer.size, 0, LanguageBox::tableSize));
    useTranslation(texts.isEmpty() ? nullptr : &texts);
}

/* --- The page --------------------------------------------------------------------------------- */

Item items[LanguageBox::most];
char labels[LanguageBox::most][LanguageName::nameSize];

template <Letters letters> const char *whyNot() {
    if (lettersOfGame == letters) {
        return nullptr;
    }
    switch (letters) {
    case Letters::Chinese:
        return "The game only has these letters while it runs in Chinese";
    case Letters::Japanese:
        return "The game only has these letters while it runs in Japanese";
    default:
        return "The game only has these letters while it runs in Korean";
    }
}

/* Also for the one that is chosen already, which is then read again. */
void choose(const Item &row) {
    TextWriter(chosenLanguage).append(row.context<LanguageName>().file);
    goTo(placeToUse());
}

/* The name of its file with a capital, such as "Chinese". */
void writeEnglishName(TextWriter &out, const char *file) {
    const char first = file[0];
    out.append(static_cast<char>(first >= 'a' && first <= 'z' ? first - 'a' + 'A' : first), &file[1]);
}

/* The game would only show boxes for the own name of one whose letters it does not have. */
void writeNameOf(TextWriter &out, const LanguageName &language) {
    if (canShow(language)) {
        out.append(language.name);
    } else {
        writeEnglishName(out, language.file);
    }
}

Item rowOf(const LanguageName &language, char (&label)[LanguageName::nameSize]) {
    TextWriter out(label);
    writeNameOf(out, language);
    const Item row = Action(Name{label}, choose).id(language.file).with(&language).checkedWhile([](const Item &item) {
        const int32_t chosen = chosenPlace();
        return chosen != none && &box().languages[chosen] == &item.context<LanguageName>();
    });
    switch (language.letters) {
    case Letters::Chinese:
        return row.disabledFor(whyNot<Letters::Chinese>);
    case Letters::Japanese:
        return row.disabledFor(whyNot<Letters::Japanese>);
    case Letters::Korean:
        return row.disabledFor(whyNot<Letters::Korean>);
    default:
        return row;
    }
}

void writeLanguage(TextWriter &out) {
    const int32_t chosen = chosenPlace();
    if (chosen == none) {
        writeEnglishName(out, chosenLanguage[0] != '\0' ? chosenLanguage : english);
    } else {
        writeNameOf(out, box().languages[chosen]);
    }
}

void openLanguages(const Page & /*page*/) {
    const int32_t size = languageCount();
    for (int32_t i = 0; i < size; i++) {
        items[i] = rowOf(box().languages[i], labels[i]);
    }
    languagePage.items = {items, size};
}

} // namespace

Page languagePage = {
    .title = "Language",
    .opened = openLanguages,
    .hasFixedRows = true,
    .note = writeLanguage,
};

void resetLanguage() {
    useTranslation(nullptr);
    texts = {};
    lettersOfGame = Letters::European;
    isGameTraditional = false;
    areLettersKnown = false;
    usedPlace = none;
    looksIn = 0;
    asksIn = 0;
    requests = 0;
    isWaiting = false;
    languagePage.items = {};
}

void updateLanguage() {
    if (!isInPlay() || looksIn-- <= 0) {
        looksIn = isInPlay() ? framesBetweenLooks : 0; /* and again as soon as the player can play */
        learnLetters();
        if (const int32_t place = placeToUse(); place != usedPlace) {
            goTo(place);
        }
    }
    if (asksIn > 0) {
        asksIn--;
        if (asksIn == 0) {
            ask();
        }
    }
    if (isWaiting) {
        takeAnswer();
    }
}

bool hasLettersFor(const char *text) {
    return !hasAsianLetters(text) || lettersOfGame != Letters::European;
}

TextContext contextOf(const char *title) {
    const Translation *const translation = currentTranslation();
    if (!translation || !translation->hasContexts()) {
        return {};
    }
    char name[rowIdCapacity];
    TextWriter out(name);
    writeNameAsId(out, title);
    const TextContext context = hashOfContext(name);
    return translation->hasContext(context) ? context : TextContext();
}

} // namespace ol
