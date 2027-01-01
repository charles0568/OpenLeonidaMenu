#include "core/own_pictures.hpp"

#include "ol/code_hook.hpp"
#include "ol/text.hpp"

namespace ol {

namespace {

constexpr uint64_t numberMask = 0xffffffff;
constexpr uint64_t firstName = 0x4f4c'5354'0000'0000; /* "OLST" */

/* What comes before the texture. */
class DictionaryUrl {
  public:
    explicit DictionaryUrl(uint64_t name) { TextWriter(text_).append("img://", static_cast<int64_t>(name), "/"); }

    [[nodiscard]] const char *text() const { return text_; }

    [[nodiscard]] bool isStartOf(const char *url) const {
        const char *start = text_;
        while (*start != '\0' && *start == *url) {
            start++;
            url++;
        }
        return *start == '\0';
    }

  private:
    char text_[40];
};

/* 0 for a station without a picture. */
uint64_t nameOf(const StationBox::Station &station) {
    return ownPictureName(__atomic_load_n(&station.picture, __ATOMIC_ACQUIRE));
}

Picture pictureOf(const StationBox &box, int32_t station) {
    return {
        .data = box.pictures[station],
        .width = StationBox::pictureSide,
        .height = StationBox::pictureSide,
        .format = Picture::Format::Rgb,
    };
}

/* The part of the game's interface that shows a picture, up to where its picture comes from. */
struct ImageWidget {
    uint8_t start[0x188];
    uint64_t dictionary;
    uint32_t texture; /* in the dictionary */
    uint32_t unused;
    uint64_t streamed; /* the name of a texture that is alone in its file. Goes before the other two */
};

/* The game found no texture and has no image yet. It has saved all it needs, so this may call a function of it. */
const CodeHook imageHook(addresses::textureImageMade, {0x49, 0x8b, 0x7f, 0x10, 0x49, 0x89, 0xc6},
                         [](Registers &registers) {
                             const Picture picture = registers.rax == 0 ? ownPicture(registers.r13) : Picture{};
                             if (picture.data) {
                                 registers.rax = reinterpret_cast<uint64_t>(newImage(picture));
                             }
                             return CodeHook::Next::GoOn;
                         });

/* The game draws a texture only once it knows how large it is. */
const CodeHook sizeHook(addresses::textureSizeOf, {0x55, 0x48, 0x89, 0xe5, 0x41, 0x57}, [](Registers &registers) {
    const Picture picture = ownPicture(registers.rsi);
    if (!picture.data || !imageHook.isInstalled()) {
        return CodeHook::Next::GoOn;
    }
    auto *const size = reinterpret_cast<float *>(registers.rdi);
    size[0] = static_cast<float>(picture.width);
    size[1] = static_cast<float>(picture.height);
    *reinterpret_cast<bool *>(registers.rcx) = true; /* there is such a dictionary */
    *reinterpret_cast<bool *>(registers.r8) = true;  /* and it is loaded */
    return CodeHook::Next::Return;
});

/* The game looks for a file with the name of a streamed picture, and shows nothing until it has loaded. It only comes
 * to the two places above for a texture in a dictionary, so ours become one. */
void lendTo(ImageWidget &widget) {
    if (isOwnPicture(widget.streamed)) {
        if (ownPicture(widget.streamed).data && imageHook.isInstalled() && sizeHook.isInstalled()) {
            widget.dictionary = widget.streamed;
            widget.texture = static_cast<uint32_t>(widget.streamed & numberMask);
            widget.streamed = 0;
        }
    } else if (widget.streamed != 0 && isOwnPicture(widget.dictionary)) { /* it shows one of the game now */
        widget.dictionary = 0;
        widget.texture = 0;
    }
}

/* The game asks a widget how large it wants to be before it updates it. */
const CodeHook widgetSizeHook(addresses::imageWidgetSize, {0x55, 0x48, 0x89, 0xe5, 0x41, 0x57},
                              [](Registers &registers) {
                                  lendTo(*reinterpret_cast<ImageWidget *>(registers.rdi));
                                  return CodeHook::Next::GoOn;
                              });

const CodeHook widgetHook(addresses::imageWidgetUpdate, {0x55, 0x48, 0x89, 0xe5, 0x41, 0x57}, [](Registers &registers) {
    lendTo(*reinterpret_cast<ImageWidget *>(registers.rdi));
    return CodeHook::Next::GoOn;
});

} // namespace

uint64_t ownPictureName(uint32_t number) {
    return number != 0 ? firstName | number : 0;
}

bool isOwnPicture(uint64_t name) {
    return (name & ~numberMask) == firstName;
}

NumberedUrl ownPictureUrl(uint64_t name) {
    return {DictionaryUrl(name).text(), static_cast<int32_t>(name & numberMask)};
}

Picture ownPicture(uint64_t name) {
    const StationBox &box = host()->shared->music.stations;
    for (int32_t i = 0; i < StationBox::most && isOwnPicture(name); i++) {
        if (nameOf(box.stations[i]) == name) {
            return pictureOf(box, i);
        }
    }
    return {};
}

Picture ownPictureAt(const char *url) {
    const StationBox &box = host()->shared->music.stations;
    for (int32_t i = 0; i < StationBox::most; i++) {
        const uint64_t name = nameOf(box.stations[i]);
        if (name != 0 && DictionaryUrl(name).isStartOf(url)) {
            return pictureOf(box, i);
        }
    }
    return {};
}

void lendOwnPictures() {
    imageHook.install();
    sizeHook.install();
    widgetSizeHook.install();
    widgetHook.install();
}

} // namespace ol
