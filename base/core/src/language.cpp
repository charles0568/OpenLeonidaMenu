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

int32_t chosenPlace() {
    return findLanguage(chosenLanguage[0] != '\0' ? chosenLanguage : english);
}

/* --- What the game can show ------------------------------------------------------------------- */

Letters lettersOfGame = Letters::European;
bool areLettersKnown;
bool canShow(const LanguageName &language);

enum class Script : uint8_t { Unknown, Simplified, Traditional };

/* Characters that exist only on one side: a word may share most of its letters (撬棍 is both), so read many names. */
constexpr uint16_t codepointOf(uint8_t a, uint8_t b, uint8_t c) {
    return static_cast<uint16_t>(((a & 0x0F) << 12) | ((b & 0x3F) << 6) | (c & 0x3F));
}

struct ScriptPair {
    uint16_t simplified;
    uint16_t traditional;
};

constexpr ScriptPair scriptPairs[] = {
    {codepointOf(0xE8, 0xBD, 0xA6), codepointOf(0xE8, 0xBB, 0x8A)}, /* 车 車 */
    {codepointOf(0xE9, 0x97, 0xA8), codepointOf(0xE9, 0x96, 0x80)}, /* 门 門 */
    {codepointOf(0xE5, 0x9B, 0xBD), codepointOf(0xE5, 0x9C, 0x8B)}, /* 国 國 */
    {codepointOf(0xE4, 0xBD, 0x93), codepointOf(0xE9, 0xAB, 0x94)}, /* 体 體 */
    {codepointOf(0xE5, 0xBC, 0x80), codepointOf(0xE9, 0x96, 0x8B)}, /* 开 開 */
    {codepointOf(0xE5, 0x85, 0xB3), codepointOf(0xE9, 0x97, 0x9C)}, /* 关 關 */
    {codepointOf(0xE8, 0xBF, 0x99), codepointOf(0xE9, 0x80, 0x99)}, /* 这 這 */
    {codepointOf(0xE4, 0xB8, 0xAA), codepointOf(0xE5, 0x80, 0x8B)}, /* 个 個 */
    {codepointOf(0xE4, 0xBB, 0xAC), codepointOf(0xE5, 0x80, 0x91)}, /* 们 們 */
    {codepointOf(0xE6, 0x97, 0xB6), codepointOf(0xE6, 0x99, 0x82)}, /* 时 時 */
    {codepointOf(0xE9, 0x97, 0xB4), codepointOf(0xE9, 0x96, 0x93)}, /* 间 間 */
    {codepointOf(0xE9, 0x97, 0xAE), codepointOf(0xE5, 0x95, 0x8F)}, /* 问 問 */
    {codepointOf(0xE4, 0xBC, 0x9A), codepointOf(0xE6, 0x9C, 0x83)}, /* 会 會 */
    {codepointOf(0xE6, 0x9C, 0xBA), codepointOf(0xE6, 0xA9, 0x9F)}, /* 机 機 */
    {codepointOf(0xE6, 0x9E, 0xAA), codepointOf(0xE6, 0xA7, 0x8D)}, /* 枪 槍 */
    {codepointOf(0xE5, 0xBC, 0xB9), codepointOf(0xE5, 0xBD, 0x88)}, /* 弹 彈 */
    {codepointOf(0xE8, 0x8D, 0xAF), codepointOf(0xE8, 0x97, 0xA5)}, /* 药 藥 */
    {codepointOf(0xE5, 0x8C, 0xBB), codepointOf(0xE9, 0x86, 0xAB)}, /* 医 醫 */
    {codepointOf(0xE5, 0xA4, 0xB4), codepointOf(0xE9, 0xA0, 0xAD)}, /* 头 頭 */
    {codepointOf(0xE9, 0x93, 0x81), codepointOf(0xE9, 0x90, 0xB5)}, /* 铁 鐵 */
    {codepointOf(0xE9, 0x94, 0xA4), codepointOf(0xE9, 0x8C, 0x98)}, /* 锤 錘 */
    {codepointOf(0xE9, 0x94, 0xAF), codepointOf(0xE9, 0x8B, 0xB8)}, /* 锯 鋸 */
    {codepointOf(0xE4, 0xBC, 0xA4), codepointOf(0xE5, 0x82, 0xB7)}, /* 伤 傷 */
    {codepointOf(0xE6, 0x9D, 0x80), codepointOf(0xE6, 0xAE, 0xBA)}, /* 杀 殺 */
    {codepointOf(0xE7, 0xBC, 0x89), codepointOf(0xE7, 0xB7, 0x9D)}, /* 缉 緝 */
    {codepointOf(0xE8, 0xB5, 0x8F), codepointOf(0xE8, 0xB3, 0x9E)}, /* 赏 賞 */
    {codepointOf(0xE9, 0x92, 0xB1), codepointOf(0xE9, 0x8C, 0xA2)}, /* 钱 錢 */
    {codepointOf(0xE8, 0xA3, 0x85), codepointOf(0xE8, 0xA3, 0x9D)}, /* 装 裝 */
    {codepointOf(0xE5, 0xA4, 0x87), codepointOf(0xE5, 0x82, 0x99)}, /* 备 備 */
    {codepointOf(0xE6, 0x8A, 0xA4), codepointOf(0xE8, 0xAD, 0xB7)}, /* 护 護 */
    {codepointOf(0xE6, 0x88, 0x98), codepointOf(0xE6, 0x88, 0xB0)}, /* 战 戰 */
    {codepointOf(0xE5, 0x87, 0xBB), codepointOf(0xE6, 0x93, 0x8A)}, /* 击 擊 */
    {codepointOf(0xE9, 0x95, 0x9C), codepointOf(0xE9, 0x8F, 0xA1)}, /* 镜 鏡 */
};

void scoreScript(const char *text, int32_t &simplified, int32_t &traditional) {
    for (const uint8_t *p = reinterpret_cast<const uint8_t *>(text); p[0] != 0; ++p) {
        if (p[0] >= 0xE0 && p[0] < 0xF0 && p[1] != 0 && p[2] != 0) {
            const uint16_t cp = codepointOf(p[0], p[1], p[2]);
            for (const ScriptPair &pair : scriptPairs) {
                if (cp == pair.simplified) {
                    simplified++;
                } else if (cp == pair.traditional) {
                    traditional++;
                }
            }
            p += 2;
        }
    }
}

Script scriptOfName(const char *name) {
    int32_t simplified = 0;
    int32_t traditional = 0;
    scoreScript(name, simplified, traditional);
    if (simplified > traditional) {
        return Script::Simplified;
    }
    if (traditional > simplified) {
        return Script::Traditional;
    }
    return Script::Unknown;
}

Script chineseScriptOfGame;
bool chineseScriptKnown;

Script scriptOfLanguage(const LanguageName &language) {
    const Script byName = scriptOfName(language.name);
    if (byName != Script::Unknown) {
        return byName;
    }
    return sameText(language.file, "chinese") ? Script::Simplified : Script::Unknown;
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
        chineseScriptOfGame = scriptOfName(name);
        chineseScriptKnown = chineseScriptOfGame != Script::Unknown;
        if (lettersOfGame == Letters::Chinese) {
            int32_t simplified = 0;
            int32_t traditional = 0;
            int32_t looked = 0;
            for (const WeaponInfo &info : allWeapons()) {
                if (info.textKey == 0 || looked >= 24) {
                    continue;
                }
                if (const char *const text = gameText(info.textKey)) {
                    scoreScript(text, simplified, traditional);
                    looked++;
                }
            }
            if (simplified > traditional) {
                chineseScriptOfGame = Script::Simplified;
                chineseScriptKnown = true;
            } else if (traditional > simplified) {
                chineseScriptOfGame = Script::Traditional;
                chineseScriptKnown = true;
            }
        }
        areLettersKnown = true;
    }
}

int32_t placeForChineseScript() {
    if (!chineseScriptKnown || lettersOfGame != Letters::Chinese) {
        return none;
    }
    for (int32_t i = 0; i < languageCount(); i++) {
        const LanguageName &language = box().languages[i];
        if (language.letters == Letters::Chinese && canShow(language) &&
            scriptOfLanguage(language) == chineseScriptOfGame) {
            return language.isAsInCode == 0 ? i : none;
        }
    }
    return none;
}

bool canShow(const LanguageName &language) {
    return language.letters == Letters::European || language.letters == lettersOfGame;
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
    /* With no choice of its own, follow the game's letters when a matching language file is there — never another
     * script. */
    if (chosenLanguage[0] == '\0' && areLettersKnown && lettersOfGame != Letters::European) {
        if (lettersOfGame == Letters::Chinese) {
            const int32_t autoChinese = placeForChineseScript();
            return autoChinese != none ? autoChinese : findLanguage(english);
        }
        for (int32_t i = 0; i < languageCount(); i++) {
            const LanguageName &language = box().languages[i];
            if (language.letters == lettersOfGame && canShow(language)) {
                return language.isAsInCode == 0 ? i : none;
            }
        }
        return findLanguage(english);
    }
    const int32_t chosen = chosenPlace();
    if (chosen != none && canShow(box().languages[chosen])) {
        return box().languages[chosen].isAsInCode == 0 ? chosen : none;
    }
    const int32_t place = findLanguage(english);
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
        const int32_t shown = placeToUse();
        return shown != none && &box().languages[shown] == &item.context<LanguageName>();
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
    if (chosenLanguage[0] == '\0') {
        const int32_t place = placeToUse();
        if (place != none) {
            writeNameOf(out, box().languages[place]);
        } else {
            writeEnglishName(out, english);
        }
        return;
    }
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
    areLettersKnown = false;
    chineseScriptOfGame = Script::Unknown;
    chineseScriptKnown = false;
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
