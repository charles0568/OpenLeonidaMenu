#include "ol_loader/theme_text.hpp"

#include <algorithm>
#include <cctype>
#include <iterator>
#include <optional>
#include <span>

#include "ol/theme.hpp"
#include "ol_loader/toml.hpp"

namespace ol::loader {

namespace {

constexpr const char *colorSection = "colors";
constexpr const char *fontSection = "fonts";

constexpr std::string_view directions[] = {"right", "down"};           /* in the order of Direction */
constexpr std::string_view alignments[] = {"left", "center", "right"}; /* in that of Align */

struct FontWord {
    std::string_view word;
    TextFont font;
    TextFont bold; /* the same when the game has none */
};

constexpr FontWord fontWords[] = {
    {.word = "condensed", .font = TextFont::Condensed, .bold = TextFont::Condensed},
    {.word = "sans", .font = TextFont::Sans, .bold = TextFont::SansBold},
    {.word = "regular", .font = TextFont::Regular, .bold = TextFont::Bold},
    {.word = "book", .font = TextFont::Book, .bold = TextFont::Book},
    {.word = "machine", .font = TextFont::Machine, .bold = TextFont::Machine},
    {.word = "headline", .font = TextFont::Headline, .bold = TextFont::Headline},
    {.word = "handwriting", .font = TextFont::Handwriting, .bold = TextFont::Handwriting},
};

constexpr IntRange percentRange = {.min = 0, .max = 100};
constexpr IntRange widthRange = {.min = 1, .max = layout::border.max};
constexpr IntRange cornerRange = {.min = 0, .max = layout::radius.max};
constexpr IntRange textRange = {.min = 20, .max = 44};

/* As #RRGGBB. */
std::optional<uint32_t> colorIn(std::string_view text) {
    constexpr size_t length = 7;
    if (text.size() != length || !text.starts_with('#') || !std::ranges::all_of(text.substr(1), [](char digit) {
            return std::isxdigit(static_cast<uint8_t>(digit)) != 0;
        })) {
        return std::nullopt;
    }
    return static_cast<uint32_t>(std::stoul(std::string(text.substr(1)), nullptr, 16));
}

const FontWord *fontIn(std::string_view text) {
    const auto *const font = std::ranges::find(fontWords, text, &FontWord::word);
    return font != std::end(fontWords) ? font : nullptr;
}

/* Finds what a section says: in the file of the theme, or else in that of the default one. */
class LookReader {
  public:
    LookReader(const TomlFile &theme, const TomlFile &usual) : files_{&theme, &usual}, isUsed_(theme.lines.size()) {
        checkNames();
    }

    /* What is read from now on is in this one. */
    void section(const char *name) { section_ = name; }

    void color(const char *name, uint32_t &out) {
        read(name, [&](const TomlValue &value) -> const char * {
            const auto *const text = std::get_if<std::string>(&value);
            const std::optional<uint32_t> color = text ? named(*text) : std::nullopt;
            out = color.value_or(out);
            return color ? nullptr : colorProblem;
        });
    }

    /* With its gradient. */
    void background(Fill &out) {
        read("background", [&](const TomlValue &value) -> const char * {
            const auto *const text = std::get_if<std::string>(&value);
            const auto *const list = std::get_if<std::vector<std::string>>(&value);
            if (!text && (!list || list->size() != 2)) {
                return "is not a colour, or two of them such as [\"#E8705A\", \"#5A0C14\"]";
            }
            const std::optional<uint32_t> from = named(text ? *text : list->front());
            const std::optional<uint32_t> to = named(text ? *text : list->back());
            if (!from || !to) {
                return colorProblem;
            }
            out.from = *from;
            out.to = *to;
            return nullptr;
        });
        out.direction = Direction::Right;
        isOptional_ = true;
        choice("gradient", out.direction, directions);
        isOptional_ = false;
        out.opacity = percentRange.max;
    }

    /* One that the game can shine through. */
    void seeThroughBackground(Fill &out) {
        background(out);
        number("opacity", out.opacity, percentRange);
    }

    void number(const char *name, int32_t &out, const IntRange &range) {
        read(name, [&](const TomlValue &value) -> const char * {
            const auto *const number = std::get_if<int64_t>(&value);
            if (!number) {
                return "is not a whole number without quotes";
            }
            out = static_cast<int32_t>(clamp<int64_t>(*number, range.min, range.max));
            return out == *number ? nullptr : outside(range);
        });
    }

    /* One of the words, which are in the order of an enum. */
    template <typename Enum> void choice(const char *name, Enum &out, std::span<const std::string_view> words) {
        read(name, [&](const TomlValue &value) -> const char * {
            const auto *const text = std::get_if<std::string>(&value);
            const auto place = text ? std::ranges::find(words, *text) : words.end();
            if (place == words.end()) {
                return notOneOf(words);
            }
            out = static_cast<Enum>(place - words.begin());
            return nullptr;
        });
    }

    /* A section with a line that can be hidden. */
    void line(const char *section, Line &out, const IntRange &widths = widthRange) {
        this->section(section);
        bool isShown = false;
        flag("show", isShown);
        color("color", out.color);
        number("width", out.width, widths);
        out.width = isShown ? out.width : 0;
    }

    void style(TextStyle &out, const IntRange &sizes = textRange) {
        const FontWord *font = fontWords;
        bool isBold = false;
        read("font", [&](const TomlValue &value) -> const char * {
            const auto *const text = std::get_if<std::string>(&value);
            const FontWord *const found = text ? namedFont(*text) : nullptr;
            font = found ? found : font;
            return found ? nullptr : fontProblem;
        });
        flag("bold", isBold);
        number("text_size", out.size, sizes);
        out.font = isBold ? font->bold : font->font;
    }

    /* A text with something behind it. */
    void bar(const char *section, TextBarLook &out, const IntRange &sizes = textRange) {
        this->section(section);
        seeThroughBackground(out.background);
        color("text", out.text);
        style(out.style, sizes);
    }

    /* Once everything was read. */
    std::vector<std::string> takeProblems() {
        const std::vector<TomlLine> &lines = files_[0]->lines;
        for (size_t i = 0; i < lines.size(); i++) {
            if (!isUsed_[i]) {
                const std::string &section = lines[i].section;
                add(lines[i], excerpt(lines[i].name) +
                                  (section.empty() ? " is in no section" : " is not known in [" + section + "]"));
            }
        }
        std::ranges::copy(files_[0]->problems, std::back_inserter(problems_));
        std::ranges::stable_sort(problems_, {}, &TomlProblem::line);
        std::vector<std::string> texts;
        for (const auto &[line, text] : problems_) {
            texts.push_back("line " + std::to_string(line) + ": " + text);
        }
        return texts;
    }

    std::vector<std::string> takeMissing() { return std::move(missing_); }

  private:
    static constexpr const char *colorProblem = "is not a colour like \"#E8705A\" or a name from [colors]";
    static constexpr const char *fontProblem = "is not a font of the game or a name from [fonts]";

    void add(const TomlLine &line, std::string problem) {
        problems_.push_back({.line = line.number, .text = std::move(problem)});
    }

    static std::string shown(const TomlValue &value) {
        if (const auto *const text = std::get_if<std::string>(&value)) {
            return excerpt(*text);
        }
        if (const auto *const number = std::get_if<int64_t>(&value)) {
            return std::to_string(*number);
        }
        if (const auto *const flag = std::get_if<bool>(&value)) {
            return *flag ? "true" : "false";
        }
        std::string list;
        for (const std::string &text : std::get<std::vector<std::string>>(value)) {
            list += (list.empty() ? "" : ", ") + excerpt(text);
        }
        return "[" + list + "]";
    }

    const char *outside(const IntRange &range) {
        problem_ = "has to be from " + std::to_string(range.min) + " to " + std::to_string(range.max);
        return problem_.c_str();
    }

    const char *notOneOf(std::span<const std::string_view> words) {
        problem_ = "is not one of these:";
        for (const std::string_view word : words) {
            problem_ += ' ' + excerpt(word);
        }
        return problem_.c_str();
    }

    /* `use` takes the value and returns nullptr, or else the problem. */
    template <typename Use> void read(const char *name, const Use &use) {
        for (const TomlFile *file : files_) {
            const TomlLine *const line = file->find(section_, name);
            if (!line) {
                continue;
            }
            const char *const problem = use(line->value);
            if (file == files_[0]) {
                isUsed_[static_cast<size_t>(line - file->lines.data())] = true;
                if (problem) {
                    add(*line, shown(line->value) + " " + problem);
                }
            }
            if (!problem) {
                return;
            }
        }
        if (!isOptional_) {
            missing_.push_back(std::string(name) + " in [" + section_ + "]");
        }
    }

    void flag(const char *name, bool &out) {
        read(name, [&](const TomlValue &value) -> const char * {
            const bool *const flag = std::get_if<bool>(&value);
            out = flag ? *flag : out;
            return flag ? nullptr : "is not true or false, without quotes";
        });
    }

    /* What stands behind a name in [colors] or [fonts], or nullptr. */
    [[nodiscard]] const std::string *behind(const char *section, std::string_view name) const {
        for (const TomlFile *file : files_) {
            const TomlLine *const line = file->find(section, name);
            const std::string *const text = line ? std::get_if<std::string>(&line->value) : nullptr;
            if (text && (section == colorSection ? colorIn(*text).has_value() : fontIn(*text) != nullptr)) {
                return text;
            }
        }
        return nullptr;
    }

    [[nodiscard]] std::optional<uint32_t> named(std::string_view text) const {
        const std::string *const color = behind(colorSection, text);
        return colorIn(color ? *color : text);
    }

    [[nodiscard]] const FontWord *namedFont(std::string_view text) const {
        const std::string *const font = behind(fontSection, text);
        return fontIn(font ? *font : text);
    }

    /* A name may have any name, but needs a color or a font of its own. */
    void checkNames() {
        for (size_t i = 0; i < files_[0]->lines.size(); i++) {
            const TomlLine &line = files_[0]->lines[i];
            const auto *const text = std::get_if<std::string>(&line.value);
            if (line.section == colorSection) {
                isUsed_[i] = true;
                if (!text || !colorIn(*text)) {
                    add(line, shown(line.value) + " is not a colour like \"#E8705A\"");
                }
            } else if (line.section == fontSection) {
                isUsed_[i] = true;
                if (!text || !fontIn(*text)) {
                    add(line, shown(line.value) + " is not a font of the game");
                }
            }
        }
    }

    const TomlFile *files_[2];
    std::vector<bool> isUsed_; /* the lines of the theme */
    std::string section_;
    std::string problem_; /* the last one that was put together */
    bool isOptional_ = false;
    std::vector<TomlProblem> problems_;
    std::vector<std::string> missing_;
};

void readSwitch(LookReader &reader, const char *section, SwitchLook &out) {
    reader.section(section);
    reader.background(out.background);
    reader.color("border", out.border);
    reader.color("knob", out.knob);
}

/* The colors that are there twice: for a usual row, and for the selected one in a section inside of it. */
struct RowSections {
    const char *row;
    const char *feedback;
    const char *switchOn;
    const char *switchOff;
    const char *slider;
};

void readRow(LookReader &reader, const RowSections &sections, RowLook &out) {
    reader.section(sections.row);
    reader.color("text", out.text);
    reader.color("value", out.value);
    reader.color("counter", out.counter);
    reader.color("arrow", out.arrow);
    reader.color("icon", out.icon);
    reader.color("changed_dot", out.changedDot);
    reader.color("disabled", out.disabled);
    reader.color("sample_border", out.sampleBorder);
    reader.section(sections.feedback);
    reader.color("circle", out.circle);
    reader.color("checkmark", out.checkmark);
    readSwitch(reader, sections.switchOn, out.switchOn);
    readSwitch(reader, sections.switchOff, out.switchOff);
    reader.section(sections.slider);
    reader.color("filled", out.slider.filled);
    reader.color("empty", out.slider.empty);
    reader.color("knob", out.slider.knob);
}

void readSlice(LookReader &reader, const char *section, SliceLook &out) {
    reader.section(section);
    reader.seeThroughBackground(out.background);
    reader.color("text", out.text);
    reader.color("state", out.state);
    reader.color("disabled", out.disabled);
    reader.color("icon", out.icon);
}

/* Everything that a theme can say. */
void readLook(LookReader &reader, Look &look) {
    constexpr IntRange headerRange = {.min = 70, .max = layout::header.max};
    constexpr IntRange rowRange = {.min = 44, .max = layout::row.max};
    constexpr IntRange controlRange = {.min = 0, .max = 12};
    constexpr IntRange scrollbarRange = {.min = 0, .max = 5};
    constexpr IntRange barRange = {.min = 0, .max = 4};
    constexpr IntRange knobRange = {.min = 4, .max = 30};
    constexpr IntRange pickerRange = {.min = 0, .max = 16};
    constexpr IntRange marginRange = {.min = 0, .max = 20};
    constexpr IntRange edgeRange = {.min = 1, .max = 20};
    constexpr IntRange wheelTextRange = {.min = 30, .max = 60};
    constexpr IntRange wheelTitleRange = {.min = 40, .max = 72};

    reader.section("menu");
    reader.seeThroughBackground(look.menu.background);
    reader.number("game_brightness", look.menu.gameBrightness, percentRange);
    reader.number("corner_radius", look.menu.radius, cornerRange);
    reader.line("menu.border", look.menu.border);
    reader.line("menu.lines", look.menu.lines);
    reader.section("header");
    reader.number("height", look.header.height, headerRange);
    reader.choice("align", look.header.align, alignments);
    reader.bar("title", look.title.bar);
    reader.color("counter", look.title.counter);
    reader.color("previous_page", look.title.previousPage);

    reader.section("row");
    reader.number("height", look.rows.height, rowRange);
    reader.style(look.rows.style);
    reader.section("switch");
    reader.number("corner_radius", look.rows.switchRadius, controlRange);
    reader.section("slider");
    reader.number("corner_radius", look.rows.sliderRadius, controlRange);
    reader.number("knob_width", look.rows.sliderKnob, knobRange);
    readRow(reader,
            {
                .row = "row",
                .feedback = "feedback",
                .switchOn = "switch.on",
                .switchOff = "switch.off",
                .slider = "slider",
            },
            look.row);
    readRow(reader,
            {
                .row = "row.selected",
                .feedback = "feedback.selected",
                .switchOn = "switch.on.selected",
                .switchOff = "switch.off.selected",
                .slider = "slider.selected",
            },
            look.selectedRow);

    SelectionLook &selection = look.selection;
    reader.section("row.selected");
    reader.seeThroughBackground(selection.background);
    reader.number("corner_radius", selection.radius, cornerRange);
    reader.number("margin", selection.margin, marginRange);
    reader.line("row.selected.edge", selection.edge, edgeRange);
    reader.section("feedback.selected");
    reader.color("flash", selection.flash);
    reader.number("flash_strength", selection.flashStrength, percentRange);

    reader.section("heading");
    reader.color("text", look.heading.text);
    reader.style(look.heading.style);
    reader.line("heading.lines", look.heading.lines);
    reader.section("scrollbar");
    reader.color("bar", look.scrollbar.bar);
    reader.seeThroughBackground(look.scrollbar.background);
    reader.number("corner_radius", look.scrollbar.radius, scrollbarRange);

    reader.bar("button_hints", look.buttonHints);
    reader.bar("explanation", look.explanation);
    reader.bar("message", look.message);
    look.problem = look.message;
    reader.section("message.problem");
    reader.seeThroughBackground(look.problem.background);
    reader.color("text", look.problem.text);

    reader.section("card");
    reader.seeThroughBackground(look.card.background);
    reader.bar("card.title", look.card.title);
    CardBarsLook &bars = look.card.bars;
    reader.section("card.bars");
    reader.color("text", bars.text);
    reader.color("value", bars.value);
    reader.style(bars.style);
    reader.color("filled", bars.filled);
    reader.color("empty", bars.empty);
    reader.number("corner_radius", bars.radius, barRange);

    ColorPickerLook &picker = look.colorPicker;
    reader.section("color_picker");
    reader.color("marker", picker.marker);
    reader.color("marker_edge", picker.markerEdge);
    reader.color("border", picker.border);
    reader.color("text", picker.text);
    reader.color("value", picker.value);
    reader.style(picker.style);
    reader.number("corner_radius", picker.radius, pickerRange);

    WheelLook &wheel = look.wheel;
    readSlice(reader, "wheel", wheel.slice);
    reader.style(wheel.style, wheelTextRange);
    reader.color("switched_on", wheel.switchedOn);
    readSlice(reader, "wheel.selected", wheel.selectedSlice);
    reader.bar("wheel.middle", wheel.middle);
    reader.color("page", wheel.page);
    reader.section("wheel.title");
    reader.color("text", wheel.title);
    reader.style(wheel.titleStyle, wheelTitleRange);
}

} // namespace

ThemeText readThemeText(std::string_view text, std::string_view defaultText) {
    const TomlFile theme = readToml(text);
    const TomlFile usual = readToml(defaultText);
    LookReader reader(theme, usual);
    ThemeText out = {};
    readLook(reader, out.look);
    out.problems = reader.takeProblems();
    out.missing = reader.takeMissing();
    return out;
}

} // namespace ol::loader
