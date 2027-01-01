#include "ol_loader/png_reader.hpp"

#include <algorithm>
#include <cstdlib>
#include <string_view>

#include "ol_loader/inflate.hpp"

namespace ol::loader {

namespace {

using Bytes = std::span<const uint8_t>;

constexpr const char *damaged = "the file is damaged";

uint32_t numberAt(Bytes bytes, size_t place) {
    return (uint32_t{bytes[place]} << 24U) | (uint32_t{bytes[place + 1]} << 16U) | (uint32_t{bytes[place + 2]} << 8U) |
           bytes[place + 3];
}

std::string_view textOf(Bytes bytes) {
    return {reinterpret_cast<const char *>(bytes.data()), bytes.size()};
}

class PngReader {
  public:
    /* Returns the problem, or nullptr. */
    const char *read(Bytes bytes) {
        constexpr std::string_view signature = "\x89PNG\r\n\x1a\n";
        if (!textOf(bytes).starts_with(signature)) {
            return "it is not a PNG file";
        }
        bytes = bytes.subspan(signature.size());
        bool isAtEnd = false;
        while (!isAtEnd) {
            constexpr size_t numberSize = 4;
            constexpr size_t around = 3 * numberSize; /* the length, the name and the checksum */
            if (bytes.size() < around || numberAt(bytes, 0) > bytes.size() - around) {
                return "the file is cut off";
            }
            const size_t length = numberAt(bytes, 0);
            const Bytes named = bytes.subspan(numberSize, numberSize + length);
            if (checksum(textOf(named)) != numberAt(bytes, around - numberSize + length)) {
                return damaged;
            }
            const std::string_view name = textOf(named.first(numberSize));
            if (const char *const problem = readChunk(name, named.subspan(numberSize))) {
                return problem;
            }
            isAtEnd = name == "IEND";
            bytes = bytes.subspan(around + length);
        }
        return unpack();
    }

    Image image;

  private:
    enum class Kind : uint8_t { Rgb = 2, Palette = 3, Rgba = 6 };

    const char *readChunk(std::string_view name, Bytes data) {
        if (name == "IHDR") {
            return width_ == 0 ? readHeader(data) : damaged;
        }
        if (width_ == 0) {
            return damaged; /* the header comes first */
        }
        if (name == "PLTE") {
            constexpr size_t colorSize = 3;
            if (data.empty() || data.size() % colorSize != 0 || data.size() / colorSize > palette_.size()) {
                return damaged;
            }
            paletteSize_ = data.size() / colorSize;
            for (size_t i = 0; i < paletteSize_; i++) {
                std::ranges::copy(data.subspan(i * colorSize, colorSize), palette_[i].begin());
                palette_[i][3] = 0xff;
            }
        } else if (name == "tRNS" && kind_ == Kind::Palette) {
            if (data.size() > paletteSize_) {
                return damaged;
            }
            for (size_t i = 0; i < data.size(); i++) {
                palette_[i][3] = data[i];
            }
        } else if (name == "IDAT") {
            packed_.insert(packed_.end(), data.begin(), data.end());
        }
        return nullptr;
    }

    const char *readHeader(Bytes data) {
        constexpr size_t headerSize = 13;
        if (data.size() != headerSize) {
            return damaged;
        }
        const uint32_t width = numberAt(data, 0);
        const uint32_t height = numberAt(data, 4);
        if (width == 0 || height == 0) {
            return damaged;
        }
        if (width > mostPictureSide || height > mostPictureSide || width * height > mostPicturePixels) {
            return "it has too many pixels";
        }
        const uint8_t bits = data[8];
        kind_ = static_cast<Kind>(data[9]);
        if (bits != 8 || (kind_ != Kind::Rgb && kind_ != Kind::Palette && kind_ != Kind::Rgba)) {
            return "save it with 8 bits per colour (RGB or RGBA)";
        }
        if (data[12] != 0) {
            return "save it without interlacing";
        }
        if (data[10] != 0 || data[11] != 0) {
            return damaged;
        }
        width_ = width;
        height_ = height;
        pixelSize_ = kind_ == Kind::Palette ? 1 : (kind_ == Kind::Rgb ? 3 : 4);
        return nullptr;
    }

    /* Each row starts with how its bytes were changed to pack them better. */
    const char *unpack() {
        if (width_ == 0 || (kind_ == Kind::Palette && paletteSize_ == 0)) {
            return damaged;
        }
        const size_t rowSize = size_t{width_} * pixelSize_;
        std::vector<uint8_t> rows((rowSize + 1) * height_);
        if (!inflate(packed_, rows)) {
            return damaged;
        }
        image = {.width = width_, .height = height_};
        image.pixels.reserve(size_t{width_} * height_);
        const std::vector<uint8_t> none(rowSize);
        std::span<const uint8_t> above = none;
        for (size_t y = 0; y < height_; y++) {
            const std::span<uint8_t> whole = std::span(rows).subspan(y * (rowSize + 1), rowSize + 1);
            const std::span<uint8_t> row = whole.subspan(1);
            if (!restore(whole[0], row, above) || !addPixels(row)) {
                return damaged;
            }
            above = row;
        }
        return nullptr;
    }

    [[nodiscard]] bool restore(uint8_t filter, std::span<uint8_t> row, Bytes above) const {
        constexpr uint8_t lastFilter = 4;
        if (filter > lastFilter) {
            return false;
        }
        for (size_t i = 0; filter != 0 && i < row.size(); i++) {
            const int32_t left = i >= pixelSize_ ? row[i - pixelSize_] : 0;
            const int32_t up = above[i];
            const int32_t corner = i >= pixelSize_ ? above[i - pixelSize_] : 0;
            row[i] = static_cast<uint8_t>(row[i] + guess(filter, left, up, corner));
        }
        return true;
    }

    static int32_t guess(uint8_t filter, int32_t left, int32_t up, int32_t corner) {
        switch (filter) {
        case 1:
            return left;
        case 2:
            return up;
        case 3:
            return (left + up) / 2;
        default:
            break;
        }
        const int32_t sum = left + up - corner;
        const int32_t toLeft = std::abs(sum - left);
        const int32_t toUp = std::abs(sum - up);
        const int32_t toCorner = std::abs(sum - corner);
        if (toLeft <= toUp && toLeft <= toCorner) {
            return left;
        }
        return toUp <= toCorner ? up : corner;
    }

    [[nodiscard]] bool addPixels(Bytes row) {
        for (size_t i = 0; i < row.size(); i += pixelSize_) {
            if (kind_ == Kind::Palette) {
                if (row[i] >= paletteSize_) {
                    return false;
                }
                image.pixels.push_back(palette_[row[i]]);
            } else {
                const uint8_t opacity = kind_ == Kind::Rgba ? row[i + 3] : 0xff;
                image.pixels.push_back({row[i], row[i + 1], row[i + 2], opacity});
            }
        }
        return true;
    }

    uint32_t width_ = 0; /* 0 before the header */
    uint32_t height_ = 0;
    Kind kind_ = Kind::Rgb;
    size_t pixelSize_ = 0;
    std::array<Color, 256> palette_ = {};
    size_t paletteSize_ = 0;
    std::vector<uint8_t> packed_;
};

} // namespace

PictureFile readPng(std::span<const uint8_t> bytes) {
    PngReader reader;
    if (const char *const problem = reader.read(bytes)) {
        return {.image = {}, .problem = problem};
    }
    return {.image = std::move(reader.image)};
}

} // namespace ol::loader
