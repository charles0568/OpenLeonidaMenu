#include "core/color_picker.hpp"

#include "core/notice.hpp"
#include "ol/color.hpp"
#include "ol/keyboard.hpp"

namespace ol {

uint32_t recentColors[mostRecentColors];

namespace {

constexpr uint32_t white = 0xFFFFFF;

/* A short press is one small step. */
constexpr float fieldStep = 0.01F;
constexpr RepeatSpeed fieldSpeeds[] = {{.after = 0.25F, .rate = 30.0F}, {.after = 0.9F, .rate = 60.0F}};
constexpr float hueStep = 1.0F;
constexpr RepeatSpeed hueSpeeds[] = {{.after = 0.25F, .rate = 60.0F}, {.after = 0.9F, .rate = 150.0F}};

/* How far a stick is pushed, from -1 to 1. Slightly is slower than that, to hit a color. */
float pushOf(int8_t axis) {
    constexpr float untouched = 24.0F; /* worn sticks are never quite in the middle */
    constexpr float farthest = 127.0F;
    const auto way = static_cast<float>(axis);
    const float length = way < 0.0F ? -way : way;
    if (length <= untouched) {
        return 0.0F;
    }
    const float part = clamp((length - untouched) / (farthest - untouched), 0.0F, 1.0F);
    return way < 0.0F ? -part * part : part * part;
}

int32_t countRecent() {
    int32_t size = 0;
    while (size < mostRecentColors && recentColors[size] != 0) {
        size++;
    }
    return size;
}

void remember(uint32_t color) {
    const uint32_t kept = color + 1;
    int32_t place = 0;
    while (place < mostRecentColors - 1 && recentColors[place] != kept) {
        place++;
    }
    for (; place > 0; place--) {
        recentColors[place] = recentColors[place - 1];
    }
    recentColors[0] = kept;
}

class Picker {
  public:
    void open(const Item &item, const RowPath &path, const Navigation &navigation);
    NavigationEvents update(const Input &input, float seconds);
    void cancel();

    /* From the keyboard or from those that were used before. */
    void take(uint32_t color);

    void fill(ColorPickerView &out) const;

    [[nodiscard]] bool isOpen() const { return isOpen_; }
    [[nodiscard]] bool isFor(const Navigation &navigation) const {
        const Navigation::Level &level = navigation.top();
        return navigation.isOpen() && level.page == page_ && level.cursor == row_;
    }

  private:
    enum Direction : uint8_t { Left, Right, Up, Down, Back, Forward, DirectionCount };

    [[nodiscard]] uint32_t &value() const { return item_.pickedColor(); }

    int32_t steps(const Input &input, Direction less, uint32_t lessButton, Direction more, uint32_t moreButton,
                  List<const RepeatSpeed> speeds, float seconds);
    void move(const Input &input, float seconds);
    void takeRecent();
    void type() const;
    NavigationEvents keep();

    /* Something else, such as another program, may have changed it. */
    void followValue();
    void show(uint32_t color);

    Item item_; /* a copy, as its page may get other rows */
    RowPath path_;
    const Page *page_ = nullptr;
    int32_t row_ = 0;
    uint32_t old_ = noColor;
    uint32_t oldSample_ = noColor;
    char oldText_[24] = {};
    uint32_t shown_ = noColor; /* the value as the picker knows it */
    Hsv now_;
    HeldDirection held_[DirectionCount];
    int32_t recent_ = -1;
    bool isStickFree_ = false; /* it was in the middle, so it no longer steers the player */
    bool isOpen_ = false;
};

void Picker::open(const Item &item, const RowPath &path, const Navigation &navigation) {
    *this = {};
    item_ = item;
    path_ = path;
    page_ = navigation.top().page;
    row_ = navigation.top().cursor;
    old_ = value();
    oldSample_ = item.currentColor();
    ShownWriter text(oldText_);
    writeItemValue(item, text);
    shown_ = old_;
    now_ = hsvOf(oldSample_ != noColor ? oldSample_ : white);
    isOpen_ = true;
}

void Picker::show(uint32_t color) {
    shown_ = color;
    if (value() != color) {
        value() = color;
        item_.changeFunction()(item_);
    }
}

void Picker::take(uint32_t color) {
    const float hue = now_.hue;
    now_ = hsvOf(color);
    now_.hue = now_.saturation > 0.0F ? now_.hue : hue;
    show(color);
}

void Picker::cancel() {
    if (isOpen_) {
        isOpen_ = false;
        show(old_);
    }
}

NavigationEvents Picker::keep() {
    isOpen_ = false;
    if (value() == old_) {
        return {};
    }
    remember(value());
    NavigationEvents events;
    events.acted = true;
    events.page = page_;
    events.row = row_;
    events.path = path_;
    return events;
}

void Picker::followValue() {
    if (value() == shown_) {
        return;
    }
    shown_ = value();
    const uint32_t sample = item_.currentColor();
    now_ = hsvOf(sample != noColor ? sample : white);
}

int32_t Picker::steps(const Input &input, Direction less, uint32_t lessButton, Direction more, uint32_t moreButton,
                      List<const RepeatSpeed> speeds, float seconds) {
    const int32_t back = held_[less].update(input, lessButton, speeds, seconds);
    return held_[more].update(input, moreButton, speeds, seconds) - back;
}

void Picker::move(const Input &input, float seconds) {
    constexpr float stickSpeed = 1.1F; /* the whole field in a second */
    const int32_t right = steps(input, Left, buttons::padLeft, Right, buttons::padRight, fieldSpeeds, seconds);
    const int32_t up = steps(input, Down, buttons::padDown, Up, buttons::padUp, fieldSpeeds, seconds);
    const int32_t around = steps(input, Back, buttons::l1, Forward, buttons::r1, hueSpeeds, seconds);
    float stickRight = pushOf(input.leftStick.x);
    float stickUp = -pushOf(input.leftStick.y);
    isStickFree_ = isStickFree_ || (stickRight == 0.0F && stickUp == 0.0F);
    if (!isStickFree_) {
        stickRight = 0.0F;
        stickUp = 0.0F;
    }
    if (right == 0 && up == 0 && around == 0 && stickRight == 0.0F && stickUp == 0.0F) {
        return;
    }
    const float reach = stickSpeed * seconds;
    now_.saturation += (static_cast<float>(right) * fieldStep) + (stickRight * reach);
    now_.value += (static_cast<float>(up) * fieldStep) + (stickUp * reach);
    now_.saturation = clamp(now_.saturation, 0.0F, 1.0F);
    now_.value = clamp(now_.value, 0.0F, 1.0F);
    now_.hue = wrapHue(now_.hue + (static_cast<float>(around) * hueStep));
    recent_ = -1;
    show(rgbOf(now_));
}

void Picker::takeRecent() {
    if (const int32_t size = countRecent(); size > 0) {
        recent_ = (recent_ + 1) % size;
        take(recentColors[recent_] - 1);
    }
}

NavigationEvents Picker::update(const Input &input, float seconds) {
    followValue();
    if (input.isPressed(buttons::circle)) {
        cancel();
        return {};
    }
    if (input.isPressed(buttons::cross)) {
        return keep();
    }
    if (input.isPressed(buttons::square) && canTypeColor()) {
        type();
    } else if (input.isPressed(buttons::triangle)) {
        takeRecent();
    } else {
        move(input, seconds);
    }
    return {};
}

void Picker::fill(ColorPickerView &out) const {
    out.isOpen = isOpen_;
    if (!isOpen_) {
        return;
    }
    ShownWriter(out.title).append(item_.labelText());
    TextWriter(out.oldText).append(oldText_);
    out.oldColor = oldSample_;
    out.newColor = rgbOf(now_);
    if (shown_ == old_) {
        TextWriter(out.newText).append(oldText_);
    } else {
        TextWriter(out.newText).append(HexColor{out.newColor});
    }
    out.hue = now_.hue / wholeHue;
    out.x = now_.saturation;
    out.y = 1.0F - now_.value;
    out.hueColor = rgbOf(Hsv{.hue = now_.hue, .saturation = 1.0F, .value = 1.0F});
    out.recentCount = countRecent();
    out.recentPlace = recent_;
    for (int32_t i = 0; i < out.recentCount; i++) {
        out.recent[i] = recentColors[i] - 1;
    }
}

Picker picker;
RowPath requested; /* empty for none */

/* With or without the # at the start. */
bool readTyped(const char *text, uint32_t &out) {
    char color[8] = "#";
    TextWriter digits(&color[1], sizeof color - 1);
    size_t size = 0;
    for (; *text != '\0'; text++) {
        if (*text != ' ' && *text != '#') {
            digits.append(*text);
            size++;
        }
    }
    return size + 2 == sizeof color && parseColor(color, size + 1, out);
}

void Picker::type() const {
    char start[8];
    TextWriter(start).append(HexColor{rgbOf(now_)});
    typeText(item_.labelText(), start, [](const char *text) {
        uint32_t color = 0;
        if (!readTyped(text, color)) {
            showProblemNotice("Type six digits, such as #1E5BFF: 0 to 9 and A to F");
        } else if (picker.isOpen()) {
            picker.take(color);
        }
    });
}

} // namespace

void resetColorPicker() {
    picker = {};
    requested = {};
}

bool isPickingColor() {
    return picker.isOpen();
}

void pickColor(const Item &item, const RowPath &path, const Navigation &navigation) {
    picker.cancel();
    picker.open(item, path, navigation);
}

void requestColorPicker(const RowPath &path) {
    requested = path;
}

void followColorRequest(const Navigation &navigation) {
    const RowPath path = requested;
    requested = {};
    if (!path || !navigation.isOpen()) {
        return;
    }
    const ShownRows shown(navigation);
    const OpenedRow row = openRow(path);
    if (row && row.item->kind() == ItemKind::Color && row.item->isAvailable()) {
        pickColor(*row.item, path, navigation);
    }
}

NavigationEvents updateColorPicker(const Input &input, float seconds) {
    return picker.update(input, seconds);
}

void cancelColorPicker() {
    picker.cancel();
}

void followMenuWithColorPicker(const Navigation &navigation) {
    if (!picker.isFor(navigation)) {
        picker.cancel();
    }
}

uint32_t colorPickerButtons() {
    return navigationButtons | buttons::l1 | buttons::r1 | (canTypeColor() ? buttons::square : 0) |
           (hasRecentColors() ? buttons::triangle : 0);
}

bool canTypeColor() {
    return areKnown(needs<typingNeeds>);
}

bool hasRecentColors() {
    return countRecent() > 0;
}

void fillColorPicker(ColorPickerView &out) {
    picker.fill(out);
}

} // namespace ol
