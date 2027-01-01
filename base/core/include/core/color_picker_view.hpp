#pragma once

#include "core/color_picker.hpp"
#include "core/panel.hpp"
#include "ol/gfx.hpp"

/* Draws the color picker. Render thread only. */

namespace ol {

/* Where the parts of the panel are. */
struct ColorPickerPlaces {
    Box frame;
    Box title;
    Box field;
    Box previousHue; /* the picture of the button, at the left end of the bar */
    Box hues;
    Box nextHue;
    Box oldSample;
    Box newSample; /* they touch, to compare the colors */
    Box names;     /* a line of text */
    Box values;
    Box firstRecent; /* the others are right of it */
    float recentStep;
    float line; /* how thick a border is */

    ColorPickerPlaces(const Theme &theme, const Panel &panel, const ColorPickerLook &look, bool hasRecent);

    [[nodiscard]] Box recent(int32_t index) const {
        return firstRecent.moved(static_cast<float>(index) * recentStep, 0.0F);
    }
};

/*
 * The field is three fills on top of each other: the hue, white that fades out to the right, and black that fades in to
 * the bottom. Each point then has exactly the color that belongs to its place. That is only drawn again for another
 * hue, and the bar of all hues only for another place. The markers are in a layer above both.
 */
class ColorPickerObjects {
  public:
    bool create(const gfx::Object &menu);
    void release();
    void update(const gfx::Object &menu, const Panel &panel, const Theme &theme, const Look &look,
                const ColorPickerView &view);

  private:
    /* What the field and the bar were drawn for. */
    struct Drawn {
        Box place;
        uint32_t color = 0;
        uint32_t border = 0;
        float radius = 0.0F;

        [[nodiscard]] bool isSame(const Drawn &other) const;
    };

    void setVisible(bool isVisible) const;
    void drawField(const Drawn &wanted, float line);
    void drawHues(const Drawn &wanted, float line);
    void drawSamples(const ColorPickerPlaces &places, const Look &look, float radius,
                     const ColorPickerView &view) const;
    void drawMarkers(const ColorPickerPlaces &places, const ColorPickerLook &look, float scale,
                     const ColorPickerView &view) const;
    void placeTexts(const Panel &panel, const ColorPickerPlaces &places, const Look &look,
                    const ColorPickerView &view) const;
    void placeButtons(const gfx::Object &menu, const Panel &panel, const ColorPickerPlaces &places,
                      const ColorPickerLook &look);

    gfx::MaskedLayer sheetLayer_;
    gfx::Shape sheet_; /* behind everything */
    gfx::Shape field_;
    gfx::Shape hueBorder_;
    gfx::MaskedLayer hueLayer_;
    gfx::Shape hues_;
    gfx::Shape marks_; /* the samples and the markers */
    gfx::Gradient gradient_;
    gfx::Text title_;
    gfx::Text oldName_;
    gfx::Text newName_;
    gfx::Text oldValue_;
    gfx::Text newValue_;
    gfx::ButtonIcon buttons_[2]; /* L1 and R1 */
    gfx::Text buttonNames_[2];   /* for a game without the pictures */
    Drawn drawnField_;
    Drawn drawnHues_;
};

} // namespace ol
