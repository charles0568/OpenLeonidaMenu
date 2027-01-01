#include "core/widget.hpp"

#include "core/view.hpp"
#include "ol/angle.hpp"

/* Sizes are in stage units at a scale of 100%, and distances count from the end of the row. */

namespace ol {

void drawFill(const gfx::Shape &shape, const gfx::Gradient &gradient, const Box &box, float radius, const Fill &fill) {
    const double alpha = static_cast<double>(fill.opacity) * 0.01;
    if (fill.isPlain()) {
        shape.drawRound(box, radius, fill.from, alpha);
        return;
    }
    gradient.setColors({.left = fill.from, .right = fill.to}, alpha);
    gradient.place(box, fill.direction == Direction::Down ? pi * 0.5F : 0.0F);
    shape.drawRound(box, radius, gradient);
}

Box RowPainter::rowBox(int32_t row) const {
    const Box line = panel_.row(row);
    const Box bar = panel_.selectionAt(static_cast<float>(row));
    return {.x = bar.x + shift_, .y = line.y, .width = bar.width, .height = line.height};
}

/* `width` and `thickness` are negative for an arrow to the left. */
void RowPainter::drawArrow(int32_t row, float distance, float width, float height, float thickness) const {
    const float size = panel_.content;
    shape_.drawArrow(rightEdge(row, distance), middleOf(row), width * size, height * size, thickness * size,
                     colors_->arrow, 1.0);
}

void RowPainter::drawSubmenuArrow(int32_t row) const {
    drawArrow(row, 18.4F, 14.5F, 22.0F, 5.6F);
}

void RowPainter::drawChoiceArrows(int32_t row) const {
    constexpr float width = 12.5F;
    constexpr float height = 22.0F;
    constexpr float thickness = 4.3F;
    drawArrow(row, 102.0F, -width, height, -thickness);
    drawArrow(row, 37.8F, width, height, thickness);
}

void RowPainter::drawSwitch(int32_t row, bool on, float place) const {
    const SwitchLook &colors = on ? colors_->switchOn : colors_->switchOff;
    const float width = panel_.scale * 47.6F;
    const float height = panel_.content * 23.9F;
    const float radius = radiusFor(look_.rows.switchRadius, height);
    const float line = panel_.scale * 1.8F;
    const float inner = radius > line ? radius - line : 0.0F;
    const Box box = {
        .x = rightEdge(row, 17.0F) - width,
        .y = middleOf(row) - (height * 0.5F),
        .width = width,
        .height = height,
    };
    shape_.drawRound(box, radius, colors.border);
    if (!colors.background.isPlain() || colors.background.from != colors.border) {
        drawFill(shape_, gradient_, box.grown(-line), inner, colors.background);
    }
    const float edge = panel_.content * 4.0F;
    const float size = height - (2.0F * edge);
    const Box knob = {
        .x = box.x + edge + ((width - size - (2.0F * edge)) * place),
        .y = box.y + edge,
        .width = size,
        .height = size,
    };
    shape_.drawRound(knob, clamp(inner, 0.0F, size * 0.5F), colors.knob);
}

void RowPainter::drawCircle(int32_t row, float left, float size, uint32_t color) const {
    const float radius = size * 0.5F;
    shape_.drawRound({.x = left, .y = middleOf(row) - radius, .width = size, .height = size}, radius, color);
}

float RowPainter::drawChangedDot(int32_t row, float labelEnd) const {
    constexpr float gap = 12.0F;
    const float size = panel_.content * 11.0F;
    const float left = labelEnd + (panel_.scale * gap);
    drawCircle(row, left, size, colors_->changedDot);
    return left + size;
}

float RowPainter::drawDot(int32_t row, float distance) const {
    const float size = panel_.content * 16.0F;
    const bool isSelected = colors_ == &look_.selectedRow;
    drawCircle(row, rightEdge(row, distance) - size, size, isSelected ? colors_->text : colors_->changedDot);
    return (size / panel_.scale) + gapBeside;
}

void RowPainter::drawSample(int32_t row, float distance, uint32_t color) const {
    const float edge = panel_.scale * 1.6F;
    const float width = panel_.scale * sampleWidth;
    const float height = panel_.content * 23.9F;
    const float radius = panel_.content * 5.0F;
    const Box box = {
        .x = rightEdge(row, distance) - width,
        .y = middleOf(row) - (height * 0.5F),
        .width = width,
        .height = height,
    };
    shape_.drawRound(box.grown(edge), radius + edge,
                     colors_->sampleBorder); /* seen around the color of the panel too */
    shape_.drawRound(box, radius, color);
}

Box RowPainter::endOf(int32_t row, float size) const {
    const float width = panel_.content * size;
    return {.x = rightEdge(row, 17.0F) - width, .y = middleOf(row) - (width * 0.5F), .width = width, .height = width};
}

void RowPainter::drawMark(int32_t row, float labelEnd, const ViewRow &look) const {
    constexpr float gap = 16.0F;
    const Mark mark = look.answer.mark;
    if (mark != Mark::Working && mark != Mark::Done) {
        return;
    }
    const bool isFree = look.control == Control::None && look.value[0] == '\0' && !look.hasDot;
    Box box = endOf(row, 28.0F);
    const float size = box.width;
    if (!isFree) {
        box.x = labelEnd + (panel_.scale * gap);
    }
    const float thickness = panel_.content * 5.5F;
    if (mark == Mark::Done) {
        shape_.drawCheck(box, thickness, colors_->checkmark, static_cast<double>(look.answer.markAlpha));
        return;
    }
    constexpr float part = 0.7F; /* of the whole ring */
    const float turn = look.answer.turn;
    shape_.drawRingPart(
        {
            .x = box.x + (size * 0.5F),
            .y = box.y + (size * 0.5F),
            .inner = (size * 0.5F) - thickness,
            .outer = size * 0.5F,
            .from = turn,
            .to = turn + (part * fullTurn),
        },
        colors_->circle);
}

/* A thin line with a handle where the value is. */
void RowPainter::drawSlider(int32_t row, float labelEnd, float distance, float fill) const {
    constexpr float longest = 235.0F;
    constexpr float shortest = 100.0F;
    constexpr float gap = 14.0F;
    constexpr float knobHeight = 22.0F;
    const SliderLook &colors = colors_->slider;
    const RowShape &shape = look_.rows;
    const float scale = panel_.scale;
    const float right = rightEdge(row, distance);
    const float height = panel_.content * 10.0F;
    const float radius = radiusFor(shape.sliderRadius, height);
    const float width = clamp(right - labelEnd - (scale * gap), scale * shortest, scale * longest);
    const Box box = {.x = right - width, .y = middleOf(row) - (height * 0.5F), .width = width, .height = height};
    shape_.drawRound(box, radius, colors.empty);
    if (fill <= 0.0F) {
        return;
    }
    const float end = fill * width;
    if (end > 2.0F * radius) {
        shape_.drawRound({.x = box.x, .y = box.y, .width = end, .height = height}, radius, colors.filled);
    }
    const float handleWidth = panel_.content * static_cast<float>(shape.sliderKnob);
    const float handleHeight = clamp(handleWidth, panel_.content * knobHeight, handleWidth);
    const Box handle = {
        .x = box.x + clamp(end - (handleWidth * 0.5F), 0.0F, width - handleWidth),
        .y = middleOf(row) - (handleHeight * 0.5F),
        .width = handleWidth,
        .height = handleHeight,
    };
    shape_.drawRound(handle, radiusFor(shape.sliderRadius, handleWidth), colors.knob);
}

void RowPainter::drawHeadingLines(int32_t row, float textWidth) const {
    constexpr float padding = 14.0F;
    constexpr float gap = 18.0F;
    constexpr float faintest = 0.15F;
    const float scale = panel_.scale;
    const Line &look = look_.heading.lines;
    const float height = scale * static_cast<float>(look.width);
    const Box box = rowBox(row);
    const float left = box.x + (scale * padding);
    const float right = box.right() - (scale * padding);
    const float width = ((right - left - textWidth) * 0.5F) - (scale * gap);
    if (width <= 0.0F || height <= 0.0F) {
        return;
    }
    gradient_.setColors({
        .left = look.color,
        .right = mixColors(look_.menu.background.from, look.color, faintest),
    });
    const Box line = {.x = left, .y = middleOf(row) - (height * 0.5F), .width = width, .height = height};
    gradient_.place(line);
    shape_.drawRound(line, 0.0F, gradient_);
    const Box other = line.moved(right - width - left, 0.0F);
    gradient_.place(other, pi);
    shape_.drawRound(other, 0.0F, gradient_);
}

void RowPainter::drawScrollbar(float scroll, int32_t total) const {
    if (total <= panel_.rowCount) {
        return;
    }
    const float scale = panel_.scale;
    const float padding = scale * 6.0F;
    const auto rows = static_cast<float>(panel_.rowCount);
    const Box track = {
        .x = panel_.frame.right() + (scale * 14.0F),
        .y = panel_.firstRow.y + padding,
        .width = scale * 9.0F,
        .height = (rows * panel_.firstRow.height) - (2.0F * padding),
    };
    const float item = track.height / static_cast<float>(total);
    const Box thumb = {
        .x = track.x,
        .y = track.y + (item * scroll),
        .width = track.width,
        .height = item * rows,
    };
    const float radius = radiusFor(look_.scrollbar.radius, track.width);
    drawFill(shape_, gradient_, track, radius, look_.scrollbar.background);
    shape_.drawRound(thumb, radius, look_.scrollbar.bar);
}

} // namespace ol
