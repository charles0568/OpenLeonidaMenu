#include "core/color_picker_view.hpp"

#include "core/html.hpp"
#include "core/translation.hpp"
#include "core/widget.hpp"
#include "ol/angle.hpp"
#include "ol/color.hpp"

namespace ol {

namespace {

constexpr uint32_t white = 0xFFFFFF;
constexpr uint32_t black = 0;
constexpr IntRange widths = {.min = 270, .max = 460};

/* A text that gets smaller when it is too wide for its box. */
void placeText(const gfx::Text &field, const Box &box, const TextSpan &text) {
    constexpr float sizes[] = {1.0F, 0.85F, 0.7F, 0.55F};
    for (const float part : sizes) {
        TextSpan span = text;
        span.size = static_cast<int32_t>(static_cast<float>(text.size) * part);
        const float height = static_cast<float>(span.size) * textLineHeight;
        char html[htmlCapacity];
        TextWriter out(html);
        writeHtmlLine(out, Align::Center, {&span, 1});
        field.place(html, box.moved(0.0F, (box.height - height) * 0.5F));
        if (field.textWidth() <= box.width) {
            return;
        }
    }
}

Box leftHalf(Box box) {
    box.width *= 0.5F;
    return box;
}

Box rightHalf(const Box &box) {
    return leftHalf(box).moved(box.width * 0.5F, 0.0F);
}

/* Rings of the two colors of the marker around the color itself. */
template <typename Draw>
void drawRings(const Box &box, float line, const ColorPickerLook &look, uint32_t color, Draw draw) {
    draw(box.grown(line), look.markerEdge);
    draw(box, look.marker);
    draw(box.grown(-2.0F * line), look.markerEdge);
    draw(box.grown(-3.0F * line), color);
}

} // namespace

ColorPickerPlaces::ColorPickerPlaces(const Theme &theme, const Panel &panel, const ColorPickerLook &look,
                                     bool hasRecent)
    : line(panel.scale * 2.0F) {
    constexpr float fieldShape = 0.6F; /* its height, of the width */
    const float padding = panel.scale * 20.0F;
    const float gap = panel.scale * 16.0F;
    const float button = panel.content * 44.0F;
    const float bar = panel.content * 30.0F;
    const float textHeight = panel.content * static_cast<float>(look.style.size) * textLineHeight;

    frame = panel.beside(theme, widths);
    title = frame;
    title.height = panel.titleBar.height;
    field = {.x = frame.x + padding, .width = frame.width - (2.0F * padding)};
    field.height = field.width * fieldShape;
    recentStep = (field.width + (gap * 0.5F)) / static_cast<float>(mostRecentColors);
    firstRecent = {.x = field.x, .width = recentStep - (gap * 0.5F), .height = panel.content * 34.0F};

    const float recentHeight = hasRecent ? firstRecent.height + gap : 0.0F;
    frame.height = title.height + padding + field.height + gap + button + gap + button + (2.0F * textHeight) + gap +
                   recentHeight + (padding - gap);
    frame = onScreen(frame);

    title.y = frame.y;
    field.y = title.bottom() + padding;
    previousHue = {.x = field.x, .y = field.bottom() + gap, .width = button, .height = button};
    nextHue = previousHue.moved(field.width - button, 0.0F);
    hues = {
        .x = previousHue.right() + gap,
        .y = previousHue.y + ((button - bar) * 0.5F),
        .width = nextHue.x - previousHue.right() - (2.0F * gap),
        .height = bar,
    };
    const Box samples = {.x = field.x, .y = previousHue.bottom() + gap, .width = field.width, .height = button};
    oldSample = leftHalf(samples);
    newSample = rightHalf(samples);
    names = {.x = field.x, .y = samples.bottom(), .width = field.width, .height = textHeight};
    values = names.moved(0.0F, textHeight);
    firstRecent.y = values.bottom() + gap;
}

bool ColorPickerObjects::Drawn::isSame(const Drawn &other) const {
    return place.x == other.place.x && place.y == other.place.y && place.width == other.place.width &&
           place.height == other.place.height && color == other.color && border == other.border &&
           radius == other.radius;
}

bool ColorPickerObjects::create(const gfx::Object &menu) {
    const bool hasShapes = sheetLayer_.create(menu) && sheet_.create(sheetLayer_) && field_.create(menu) &&
                           hueBorder_.create(menu) && hueLayer_.create(menu) && hues_.create(hueLayer_) &&
                           marks_.create(menu) && gradient_.create();
    return hasShapes && title_.create(menu) && oldName_.create(menu) && newName_.create(menu) &&
           oldValue_.create(menu) && newValue_.create(menu) && buttonNames_[0].create(menu) &&
           buttonNames_[1].create(menu);
}

void ColorPickerObjects::release() {
    for (gfx::ButtonIcon &button : buttons_) {
        button.release();
    }
    for (gfx::Text &name : buttonNames_) {
        name.release();
    }
    newValue_.release();
    oldValue_.release();
    newName_.release();
    oldName_.release();
    title_.release();
    gradient_.release();
    marks_.releaseShape();
    hues_.releaseShape();
    hueLayer_.releaseLayer();
    hueBorder_.releaseShape();
    field_.releaseShape();
    sheet_.releaseShape();
    sheetLayer_.releaseLayer();
}

void ColorPickerObjects::setVisible(bool isVisible) const {
    sheetLayer_.setVisible(isVisible);
    field_.setVisible(isVisible);
    hueBorder_.setVisible(isVisible);
    hueLayer_.setVisible(isVisible);
    marks_.setVisible(isVisible);
    if (isVisible) { /* what places a text shows it too */
        return;
    }
    const gfx::Text *const texts[] = {&title_, &oldName_, &newName_, &oldValue_, &newValue_};
    for (const gfx::Text *text : texts) {
        text->setVisible(false);
    }
    for (int32_t i = 0; i < count(buttons_); i++) {
        buttons_[i].hide();
        buttonNames_[i].setVisible(false);
    }
}

void ColorPickerObjects::drawField(const Drawn &wanted, float line) {
    if (drawnField_.isSame(wanted)) {
        return;
    }
    drawnField_ = wanted;
    const auto &[box, hue, border, radius] = wanted;
    field_.clear();
    field_.drawRound(box.grown(line), radius + line, border);
    field_.drawRound(box, radius, hue);
    gradient_.setFade(white, 1.0, 0.0);
    gradient_.place(box);
    field_.drawRound(box, radius, gradient_);
    gradient_.setFade(black, 0.0, 1.0);
    gradient_.place(box, pi * 0.5F);
    field_.drawRound(box, radius, gradient_);
}

/* From one of the six strongest colors to the next. */
void ColorPickerObjects::drawHues(const Drawn &wanted, float line) {
    constexpr int32_t parts = 6;
    constexpr float partHue = wholeHue / static_cast<float>(parts);
    constexpr float overlap = 1.0F; /* so that no gap is seen between two of them */
    if (drawnHues_.isSame(wanted)) {
        return;
    }
    drawnHues_ = wanted;
    const Box &box = wanted.place;
    hueBorder_.clear();
    hueBorder_.drawRound(box.grown(line), wanted.radius + line, wanted.border);
    hueLayer_.mask().clear();
    hueLayer_.mask().drawRound(box, wanted.radius, white);
    hues_.clear();
    const auto strongest = [](int32_t part) {
        return rgbOf(Hsv{.hue = static_cast<float>(part) * partHue, .saturation = 1.0F, .value = 1.0F});
    };
    Box part = box;
    part.width = box.width / static_cast<float>(parts);
    for (int32_t i = 0; i < parts; i++) {
        gradient_.setColors({.left = strongest(i), .right = strongest(i + 1)});
        gradient_.place(part);
        Box filled = part;
        filled.width += i + 1 < parts ? overlap : 0.0F;
        hues_.drawRound(filled, 0.0F, gradient_);
        part.x += part.width;
    }
}

void ColorPickerObjects::drawSamples(const ColorPickerPlaces &places, const Look &look, float radius,
                                     const ColorPickerView &view) const {
    const ColorPickerLook &colors = look.colorPicker;
    Box both = places.oldSample;
    both.width += places.newSample.width;
    marks_.drawRound(both.grown(places.line), radius, colors.border);
    marks_.drawRound(places.oldSample, 0.0F, view.oldColor != noColor ? view.oldColor : look.menu.background.from);
    marks_.drawRound(places.newSample, 0.0F, view.newColor);
    for (int32_t i = 0; i < view.recentCount; i++) {
        const Box box = places.recent(i);
        const bool isTaken = i == view.recentPlace;
        marks_.drawRound(box.grown(isTaken ? 2.0F * places.line : places.line), radius,
                         isTaken ? colors.marker : colors.border);
        marks_.drawRound(box, radius, view.recent[i]);
    }
}

void ColorPickerObjects::drawMarkers(const ColorPickerPlaces &places, const ColorPickerLook &look, float scale,
                                     const ColorPickerView &view) const {
    const float half = scale * 15.0F;
    const Box point = {
        .x = places.field.x + (view.x * places.field.width),
        .y = places.field.y + (view.y * places.field.height),
    };
    drawRings(point.grown(half), places.line, look, view.newColor,
              [this](const Box &box, uint32_t color) { marks_.drawEllipse(box, color); });

    const float side = scale * 8.0F;
    const Box knob = {
        .x = places.hues.x + (view.hue * places.hues.width) - side,
        .y = places.hues.y - (scale * 6.0F),
        .width = 2.0F * side,
        .height = places.hues.height + (scale * 12.0F),
    };
    drawRings(knob, places.line, look, view.hueColor,
              [this, &places](const Box &box, uint32_t color) { marks_.drawRound(box, 2.0F * places.line, color); });
}

void ColorPickerObjects::placeTexts(const Panel &panel, const ColorPickerPlaces &places, const Look &look,
                                    const ColorPickerView &view) const {
    const TextBarLook &title = look.card.title;
    const auto sizeOf = [&panel](const TextStyle &style) {
        return static_cast<int32_t>(panel.content * static_cast<float>(style.size));
    };
    Box titleBox = places.title;
    titleBox.x += 6.0F * places.line;
    titleBox.width -= 12.0F * places.line;
    placeText(title_, titleBox,
              {.text = view.title, .size = sizeOf(title.style), .color = title.text, .font = title.style.font});

    const ColorPickerLook &colors = look.colorPicker;
    const TextSpan name = {.text = "", .size = sizeOf(colors.style), .color = colors.text, .font = colors.style.font};
    const auto withText = [](TextSpan span, const char *text, uint32_t color) {
        span.text = text;
        span.color = color;
        return span;
    };
    placeText(oldName_, leftHalf(places.names), withText(name, shownText("Before"), colors.text));
    placeText(newName_, rightHalf(places.names), withText(name, shownText("Now"), colors.text));
    placeText(oldValue_, leftHalf(places.values), withText(name, view.oldText, colors.value));
    placeText(newValue_, rightHalf(places.values), withText(name, view.newText, colors.value));
}

void ColorPickerObjects::placeButtons(const gfx::Object &menu, const Panel &panel, const ColorPickerPlaces &places,
                                      const ColorPickerLook &look) {
    constexpr gfx::ButtonPicture pictures[] = {gfx::ButtonPicture::L1, gfx::ButtonPicture::R1};
    constexpr const char *names[] = {"L1", "R1"};
    const Box boxes[] = {places.previousHue, places.nextHue};
    for (int32_t i = 0; i < count(boxes); i++) {
        if (buttons_[i].show(menu, pictures[i], boxes[i])) {
            buttonNames_[i].setVisible(false);
            continue;
        }
        placeText(buttonNames_[i], boxes[i],
                  {
                      .text = names[i],
                      .size = static_cast<int32_t>(panel.content * static_cast<float>(look.style.size)),
                      .color = look.text,
                      .font = look.style.font,
                  });
    }
}

void ColorPickerObjects::update(const gfx::Object &menu, const Panel &panel, const Theme &theme, const Look &look,
                                const ColorPickerView &view) {
    setVisible(view.isOpen);
    if (!view.isOpen) {
        return;
    }
    const ColorPickerLook &colors = look.colorPicker;
    const ColorPickerPlaces places(theme, panel, colors, view.recentCount > 0);
    const float radius = panel.scale * static_cast<float>(colors.radius);
    sheetLayer_.mask().clear();
    sheetLayer_.mask().drawRound(places.frame, panel.radius, white);
    sheet_.clear();
    drawFill(sheet_, gradient_, places.frame, 0.0F, look.menu.background);
    drawFill(sheet_, gradient_, places.title, 0.0F, look.card.title.background);

    drawField({.place = places.field, .color = view.hueColor, .border = colors.border, .radius = radius}, places.line);
    drawHues({.place = places.hues, .border = colors.border, .radius = clamp(radius, 0.0F, places.hues.height * 0.5F)},
             places.line);
    marks_.clear();
    drawSamples(places, look, clamp(radius, 0.0F, places.firstRecent.height * 0.5F), view);
    drawMarkers(places, colors, panel.content, view);
    placeTexts(panel, places, look, view);
    placeButtons(menu, panel, places, colors);
}

} // namespace ol
