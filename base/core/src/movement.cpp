#include "core/movement.hpp"

#include "core/notice.hpp"
#include "core/view.hpp"

namespace ol {

namespace {

constexpr float barSeconds = 0.08F;
constexpr float pageSeconds = 0.12F;
constexpr float fadeSeconds = 0.1F;
constexpr float longestFrame = 0.09F; /* what was moving before a longer one is over */

/* `stepSeconds` is the time until a held direction goes on, or 0 without one. */
void moveTo(Glide &glide, float goal, float stepSeconds) {
    if (stepSeconds > 0.0F) {
        glide.goEvenlyTo(goal, stepSeconds);
    } else {
        glide.goTo(goal);
    }
}

/* The bars of a list of rows. */
class ListMovement {
  public:
    void follow(const Navigation::Level &level, float stepSeconds);

    /* Starts at the selected row next time. */
    void forget() { page_ = nullptr; }

    template <typename Change> void forEach(const Change &change) {
        change(bar_);
        change(scroll_);
    }

    [[nodiscard]] float bar() const { return bar_.at(); }
    [[nodiscard]] float scroll() const { return scroll_.at(); }

  private:
    const Page *page_ = nullptr;
    int32_t size_ = 0;
    int32_t cursor_ = 0;
    Glide bar_{barSeconds};
    Glide scroll_{barSeconds};
};

/* When the rows themselves have changed, the bar stays on the selected one. */
void ListMovement::follow(const Navigation::Level &level, float stepSeconds) {
    const RowOrder order = level.order();
    const auto bar = static_cast<float>(order.placeOf(level.cursor) - level.scroll);
    const auto scroll = static_cast<float>(level.scroll);
    const bool isSameList = page_ == level.page && size_ == order.size();
    const bool isPushed = cursor_ == level.cursor && bar != bar_.goal();
    if (isSameList && !isPushed) {
        moveTo(bar_, bar, stepSeconds);
        moveTo(scroll_, scroll, stepSeconds);
    } else {
        bar_.jumpTo(bar);
        scroll_.jumpTo(scroll);
    }
    page_ = level.page;
    size_ = order.size();
    cursor_ = level.cursor;
}

/* What the control of an item changes, or nullptr. */
const void *valueOf(const Item &item) {
    switch (item.kind()) {
    case ItemKind::Toggle:
        return &item.toggle();
    case ItemKind::ToggleGroup:
        return static_cast<const void *>(item.switches().begin());
    case ItemKind::Number:
        return item.number().value;
    case ItemKind::Decimal:
        return item.decimal().value;
    default:
        return nullptr;
    }
}

class MenuMovement {
  public:
    Movement update(const Navigation &navigation, const Theme &theme, float seconds);

  private:
    void follow(const Navigation &navigation, float seconds);
    void followPage(const Navigation &navigation);
    void followControl(const Navigation::Level &level, float stepSeconds);
    void forget();
    [[nodiscard]] float sideOf(int32_t depth, const Navigation::Level *categories) const;

    template <typename Change> void forEach(const Change &change) {
        change(opacity_);
        change(slide_);
        change(control_);
        rows_.forEach(change);
        categories_.forEach(change);
    }

    const Page *page_ = nullptr; /* that was on the screen in the last frame */
    int32_t depth_ = 0;
    int32_t category_ = 0;
    const void *value_ = nullptr;
    Glide opacity_{fadeSeconds};
    Glide slide_{pageSeconds};
    Glide control_{barSeconds};
    ListMovement rows_;
    ListMovement categories_;
};

/* The side that a new page comes from. L1 and R1 go on at the other end of the categories. */
float MenuMovement::sideOf(int32_t depth, const Navigation::Level *categories) const {
    if (categories && categories->cursor != category_) {
        const int32_t rows = categories->page->items.size();
        const int32_t distance = categories->cursor - category_;
        const bool isAround = distance * 2 > rows || distance * -2 > rows;
        return (distance > 0) != isAround ? 1.0F : -1.0F;
    }
    return depth < depth_ ? -1.0F : 1.0F;
}

void MenuMovement::followPage(const Navigation &navigation) {
    const Page *const page = navigation.top().page;
    const int32_t depth = navigation.levels().size();
    const Navigation::Level *const categories = navigation.categories();
    if (!page_) {
        slide_.jumpTo(0.0F);
    } else if (page != page_ || depth != depth_) {
        slide_.go(sideOf(depth, categories), 0.0F);
    }
    page_ = page;
    depth_ = depth;
    category_ = categories ? categories->cursor : 0;
}

void MenuMovement::followControl(const Navigation::Level &level, float stepSeconds) {
    const List<const Item> items = level.page->items;
    if (!items.contains(level.cursor)) {
        value_ = nullptr;
        return;
    }
    const Item &item = items[level.cursor];
    const void *const value = valueOf(item);
    if (value == value_) {
        moveTo(control_, controlPosition(item), stepSeconds);
    } else {
        control_.jumpTo(controlPosition(item));
    }
    value_ = value;
}

void MenuMovement::follow(const Navigation &navigation, float seconds) {
    const float toNext = navigation.secondsToNextStep();
    const float stepSeconds = toNext > 0.0F ? seconds + toNext : 0.0F; /* this frame counts too */
    opacity_.goTo(1.0F);
    followPage(navigation);
    followControl(navigation.top(), stepSeconds);
    rows_.follow(navigation.top(), stepSeconds);
    if (const Navigation::Level *const categories = navigation.categories()) {
        categories_.follow(*categories, 0.0F);
    } else {
        categories_.forget();
    }
}

void MenuMovement::forget() {
    page_ = nullptr;
    value_ = nullptr;
    rows_.forget();
    categories_.forget();
}

Movement MenuMovement::update(const Navigation &navigation, const Theme &theme, float seconds) {
    if (isMenuShown(navigation)) {
        follow(navigation, seconds);
    } else {
        forget();
        opacity_.goTo(0.0F);
        if (currentNotice()) { /* which takes the place of the menu */
            opacity_.finish();
        }
    }
    if (theme.movesSmoothly && seconds < longestFrame) {
        forEach([seconds](Glide &glide) { glide.advance(seconds); });
    } else {
        forEach([](Glide &glide) { glide.finish(); });
    }
    return {
        .opacity = opacity_.at(),
        .slide = slide_.at(),
        .bar = rows_.bar(),
        .categoryBar = categories_.bar(),
        .scroll = rows_.scroll(),
        .control = control_.at(),
    };
}

MenuMovement movement;

} // namespace

void Glide::goTo(float goal) {
    if (goal != to_) {
        go(to_, goal);
    }
}

void Glide::go(float from, float goal) {
    from_ = age_ < length_ ? goal : from;
    to_ = goal;
    length_ = usual_;
    age_ = 0.0F;
    isEven_ = false;
}

void Glide::goEvenlyTo(float goal, float seconds) {
    if (goal != to_) {
        from_ = at();
        to_ = goal;
        length_ = seconds;
        age_ = 0.0F;
        isEven_ = true;
    }
}

void Glide::jumpTo(float goal) {
    from_ = goal;
    to_ = goal;
    finish();
}

/* Slower and slower towards the end, if not evenly. */
float Glide::at() const {
    if (age_ >= length_) {
        return to_;
    }
    const float left = 1.0F - (age_ / length_);
    return to_ + ((from_ - to_) * (isEven_ ? left : left * left));
}

void resetMovement() {
    movement = {};
}

Movement updateMovement(const Navigation &navigation, const Theme &theme, float seconds) {
    return movement.update(navigation, theme, seconds);
}

} // namespace ol
