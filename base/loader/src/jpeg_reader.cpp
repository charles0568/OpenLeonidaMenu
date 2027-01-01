#include "ol_loader/jpeg_reader.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <numbers>
#include <optional>
#include <string_view>
#include <utility>
#include <vector>

/* The format is in ITU-T T.81. Nothing that the file says is trusted: every size, table and code is checked before it
 * is used. */

namespace ol::loader {

namespace {

using Bytes = std::span<const uint8_t>;

constexpr const char *damaged = "the file is damaged";
constexpr const char *unusual = "save it as an ordinary JPEG in RGB";

constexpr uint32_t blockSide = 8;
constexpr uint32_t blockSize = blockSide * blockSide;

/* The numbers of a block, as they are after all scans. */
using Block = std::array<int16_t, blockSize>;

/* The file goes through a block from its rough parts to its fine ones. */
constexpr std::array<uint8_t, blockSize> fileOrder = {
    0,  1,  8,  16, 9,  2,  3,  10, 17, 24, 32, 25, 18, 11, 4,  5,  12, 19, 26, 33, 40, 48,
    41, 34, 27, 20, 13, 6,  7,  14, 21, 28, 35, 42, 49, 56, 57, 50, 43, 36, 29, 22, 15, 23,
    30, 37, 44, 51, 58, 59, 52, 45, 38, 31, 39, 46, 53, 60, 61, 54, 47, 55, 62, 63,
};

enum class Marker : uint8_t {
    Baseline = 0xc0,
    Extended = 0xc1,
    Progressive = 0xc2,
    HuffmanTables = 0xc4,
    FirstRestart = 0xd0,
    LastRestart = 0xd7,
    Start = 0xd8,
    End = 0xd9,
    Scan = 0xda,
    Quantization = 0xdb,
    RestartInterval = 0xdd,
    Adobe = 0xee,
};

uint32_t shortAt(Bytes bytes, size_t place) {
    return (uint32_t{bytes[place]} << 8U) | bytes[place + 1];
}

/* The bits of a scan, the highest of a byte first. Gives zeros after the next marker, and remembers that. */
class ScanBits {
  public:
    explicit ScanBits(Bytes bytes) : bytes_(bytes) {}

    /* At most 16. */
    uint32_t take(uint32_t size) {
        while (waiting_ < size) {
            bits_ = (bits_ << 8U) | nextByte();
            waiting_ += 8;
        }
        waiting_ -= size;
        return (bits_ >> waiting_) & ((1U << size) - 1);
    }

    /* Goes on behind the marker that has to be here. */
    bool restart() {
        waiting_ = 0;
        if (!isMarkerAt(place_)) {
            return false;
        }
        const auto marker = static_cast<Marker>(bytes_[place_ + 1]);
        place_ += 2;
        return marker >= Marker::FirstRestart && marker <= Marker::LastRestart;
    }

    [[nodiscard]] bool isOver() const { return isOver_; }

    /* What comes after the scan. */
    [[nodiscard]] Bytes rest() const {
        size_t place = place_;
        while (place < bytes_.size() && !isMarkerAt(place)) {
            place++;
        }
        return bytes_.subspan(place);
    }

  private:
    [[nodiscard]] bool isMarkerAt(size_t place) const {
        return place + 1 < bytes_.size() && bytes_[place] == 0xff && bytes_[place + 1] != 0 &&
               bytes_[place + 1] != 0xff;
    }

    uint8_t nextByte() {
        if (place_ >= bytes_.size() || isMarkerAt(place_)) {
            isOver_ = true;
            return 0;
        }
        const uint8_t byte = bytes_[place_++];
        if (byte == 0xff && place_ < bytes_.size() && bytes_[place_] == 0) {
            place_++;
        }
        return byte;
    }

    Bytes bytes_;
    size_t place_ = 0;
    uint32_t bits_ = 0;
    uint32_t waiting_ = 0; /* how many of them there are */
    bool isOver_ = false;
};

/* A Huffman code. */
class Code {
  public:
    static constexpr size_t longest = 16;

    /* From how many symbols have a code of each length, and all symbols from the shortest code on. */
    static std::optional<Code> of(Bytes counts, Bytes symbols) {
        Code code;
        uint32_t next = 0;
        uint32_t place = 0;
        for (size_t i = 0; i < longest; i++) {
            next <<= 1U;
            code.lengths_[i] = {.first = next, .count = counts[i], .place = place};
            next += counts[i];
            place += counts[i];
            if (next > (2U << i)) {
                return std::nullopt;
            }
        }
        std::ranges::copy(symbols, code.symbols_.begin());
        return code;
    }

    /* Nothing for bits that are no code. */
    std::optional<uint8_t> read(ScanBits &bits) const {
        uint32_t code = 0;
        for (const Length &length : lengths_) {
            code = (code << 1U) | bits.take(1);
            if (code >= length.first && code - length.first < length.count) {
                return symbols_[length.place + code - length.first];
            }
        }
        return std::nullopt;
    }

  private:
    struct Length {
        uint32_t first = 0;
        uint32_t count = 0;
        uint32_t place = 0; /* of its first symbol */
    };

    std::array<Length, longest> lengths_ = {};
    std::array<uint8_t, 256> symbols_ = {};
};

/* One of the colours, which can have less detail than the others. */
struct Component {
    uint8_t id = 0;
    uint32_t across = 1; /* blocks in one unit of the file */
    uint32_t down = 1;
    uint8_t quantization = 0;
    uint32_t columns = 0; /* of blocks, with those that only fill up the last unit */
    uint32_t rows = 0;
    std::vector<Block> blocks;
};

/* What a scan adds to the blocks. */
struct ScanPart {
    uint32_t first; /* in the order of the file */
    uint32_t last;
    uint32_t low;    /* the lowest bit that it knows */
    bool isAddition; /* only one more bit for what an earlier scan had */
};

/* A number as the file has it: the half of all that are below zero comes first. */
int32_t signedValue(uint32_t bits, uint32_t size) {
    const auto value = static_cast<int32_t>(bits);
    return size > 0 && value < (1 << (size - 1)) ? value - (1 << size) + 1 : value;
}

/* Reads the blocks of one component in a scan. */
class BlockReader {
  public:
    BlockReader(ScanBits &bits, const ScanPart &part, const Code *middle, const Code *details)
        : bits_(bits), part_(part), middle_(middle), details_(details) {}

    void restart() {
        lastMiddle_ = 0;
        emptyBlocks_ = 0;
    }

    /* False when the file is damaged. */
    bool read(Block &block) {
        if (part_.first == 0 && !readMiddle(block[0])) {
            return false;
        }
        if (part_.last == 0) {
            return true;
        }
        return part_.isAddition ? addDetails(block) : readDetails(block);
    }

  private:
    static constexpr uint32_t mostBits = 15;

    [[nodiscard]] int16_t shifted(int32_t value) const { return static_cast<int16_t>(value * (1 << part_.low)); }

    /* The average of the block, as the difference from the last one. */
    bool readMiddle(int16_t &out) {
        if (part_.isAddition) {
            out = static_cast<int16_t>(out | shifted(static_cast<int32_t>(bits_.take(1))));
            return true;
        }
        const std::optional<uint8_t> size = middle_->read(bits_);
        if (!size || *size > mostBits) {
            return false;
        }
        lastMiddle_ = static_cast<int16_t>(lastMiddle_ + signedValue(bits_.take(*size), *size));
        out = shifted(lastMiddle_);
        return true;
    }

    /* This block and so many after it have nothing more. */
    void startEmptyBlocks(uint32_t size) { emptyBlocks_ = (1U << size) + bits_.take(size); }

    bool readDetails(Block &block) {
        constexpr uint32_t longestGap = 15;
        uint32_t place = std::max(part_.first, 1U);
        while (emptyBlocks_ == 0 && place <= part_.last) {
            const std::optional<uint8_t> symbol = details_->read(bits_);
            if (!symbol) {
                return false;
            }
            const uint32_t gap = *symbol >> 4U;
            const uint32_t size = *symbol & 0xfU;
            if (size == 0 && gap < longestGap) {
                startEmptyBlocks(gap);
                break;
            }
            place += gap;
            if (place > part_.last) {
                return false;
            }
            if (size > 0) {
                block[fileOrder[place]] = shifted(signedValue(bits_.take(size), size));
            }
            place++;
        }
        emptyBlocks_ -= emptyBlocks_ > 0 ? 1 : 0;
        return true;
    }

    /* The gaps only count what is still 0. All else gets one more bit on the way. */
    bool addDetails(Block &block) {
        constexpr uint32_t longestGap = 15;
        uint32_t place = std::max(part_.first, 1U);
        while (emptyBlocks_ == 0 && place <= part_.last) {
            const std::optional<uint8_t> symbol = details_->read(bits_);
            if (!symbol) {
                return false;
            }
            uint32_t gap = *symbol >> 4U;
            const uint32_t size = *symbol & 0xfU;
            if (size > 1) {
                return false;
            }
            if (size == 0 && gap < longestGap) {
                startEmptyBlocks(gap);
                break;
            }
            const int32_t sign = size == 0 ? 0 : (bits_.take(1) != 0 ? 1 : -1);
            for (bool isFound = false; !isFound && place <= part_.last; place++) {
                int16_t &value = block[fileOrder[place]];
                if (value != 0) {
                    addBit(value);
                } else if (gap == 0) {
                    value = shifted(sign);
                    isFound = true;
                } else {
                    gap--;
                }
            }
        }
        if (emptyBlocks_ > 0) {
            for (; place <= part_.last; place++) {
                if (int16_t &value = block[fileOrder[place]]; value != 0) {
                    addBit(value);
                }
            }
            emptyBlocks_--;
        }
        return true;
    }

    void addBit(int16_t &value) {
        if (bits_.take(1) != 0) {
            value = static_cast<int16_t>(value + shifted(value > 0 ? 1 : -1));
        }
    }

    ScanBits &bits_;
    ScanPart part_;
    const Code *middle_;
    const Code *details_;
    int16_t lastMiddle_ = 0;
    uint32_t emptyBlocks_ = 0;
};

/* The light of each pixel of a component, 0 to 255. */
class Plane {
  public:
    Plane(const Component &component, const std::array<uint16_t, blockSize> &steps)
        : width_(component.columns * blockSide), light_(component.blocks.size() * blockSize) {
        for (size_t i = 0; i < component.blocks.size(); i++) {
            const size_t row = i / component.columns;
            const size_t column = i % component.columns;
            draw(component.blocks[i], steps, ((row * width_) + column) * blockSide);
        }
    }

    [[nodiscard]] float at(uint32_t x, uint32_t y) const { return light_[(size_t{y} * width_) + x]; }

  private:
    using Waves = std::array<std::array<float, blockSide>, blockSide>; /* by the wave, then by the pixel */

    static Waves makeWaves() {
        Waves waves = {};
        for (uint32_t wave = 0; wave < blockSide; wave++) {
            for (uint32_t pixel = 0; pixel < blockSide; pixel++) {
                const float angle = static_cast<float>((2 * pixel + 1) * wave) * std::numbers::pi_v<float> / 16.0F;
                waves[wave][pixel] = std::cos(angle) * (wave == 0 ? std::numbers::sqrt2_v<float> / 4.0F : 0.5F);
            }
        }
        return waves;
    }

    void draw(const Block &block, const std::array<uint16_t, blockSize> &steps, size_t start) {
        static const Waves waves = makeWaves();
        constexpr float middle = 128.0F;
        std::array<float, blockSize> rows = {}; /* mixed across, but not down */
        std::array<bool, blockSide> isUsed = {};
        for (uint32_t i = 0; i < blockSize; i++) {
            if (block[i] == 0) {
                continue;
            }
            const float strength = static_cast<float>(block[i]) * static_cast<float>(steps[i]);
            const uint32_t row = i / blockSide;
            isUsed[row] = true;
            for (uint32_t x = 0; x < blockSide; x++) {
                rows[(row * blockSide) + x] += strength * waves[i % blockSide][x];
            }
        }
        for (uint32_t y = 0; y < blockSide; y++) {
            float *const out = &light_[start + (size_t{y} * width_)];
            std::fill_n(out, blockSide, middle);
            for (uint32_t wave = 0; wave < blockSide; wave++) {
                for (uint32_t x = 0; isUsed[wave] && x < blockSide; x++) {
                    out[x] += rows[(wave * blockSide) + x] * waves[wave][y];
                }
            }
        }
    }

    size_t width_;
    std::vector<float> light_;
};

uint8_t byteOf(float light) {
    return static_cast<uint8_t>(std::lround(std::clamp(light, 0.0F, 255.0F)));
}

class JpegReader {
  public:
    /* Returns the problem, or nullptr. */
    const char *read(Bytes bytes) {
        bytes = bytes.subspan(2);
        while (true) {
            while (bytes.size() >= 2 && bytes[0] == 0xff && bytes[1] == 0xff) {
                bytes = bytes.subspan(1);
            }
            if (bytes.size() < 2) {
                return "the file is cut off";
            }
            if (bytes[0] != 0xff) {
                return damaged;
            }
            const auto marker = static_cast<Marker>(bytes[1]);
            bytes = bytes.subspan(2);
            if (marker == Marker::End) {
                return draw();
            }
            const size_t size = bytes.size() >= 2 ? shortAt(bytes, 0) : 0;
            if (size < 2 || size > bytes.size()) {
                return "the file is cut off";
            }
            const Bytes data = bytes.subspan(2, size - 2);
            bytes = bytes.subspan(size);
            const char *const problem = marker == Marker::Scan ? readScan(data, bytes) : readPart(marker, data);
            if (problem) {
                return problem;
            }
        }
    }

    Image image;

  private:
    static constexpr size_t mostTables = 4;
    static constexpr int32_t mostScans = 100;

    using Steps = std::array<uint16_t, blockSize>;
    using Codes = std::array<std::optional<Code>, mostTables>;

    const char *readPart(Marker marker, Bytes data) {
        switch (marker) {
        case Marker::Baseline:
        case Marker::Extended:
        case Marker::Progressive:
            isProgressive_ = marker == Marker::Progressive;
            return readFrame(data);
        case Marker::HuffmanTables:
            return readCodes(data) ? nullptr : damaged;
        case Marker::Quantization:
            return readSteps(data) ? nullptr : damaged;
        case Marker::RestartInterval:
            if (data.size() < 2) {
                return damaged;
            }
            restartInterval_ = shortAt(data, 0);
            return nullptr;
        case Marker::Adobe:
            readAdobe(data);
            return nullptr;
        default:
            break;
        }
        /* The other ways to pack a picture, which hardly any program writes. */
        const auto number = static_cast<uint8_t>(marker);
        return number > 0xc2 && number < 0xd0 ? unusual : nullptr;
    }

    void readAdobe(Bytes data) {
        constexpr std::string_view name = "Adobe";
        constexpr size_t mixAt = 11;
        const std::string_view text(reinterpret_cast<const char *>(data.data()), data.size());
        isRgb_ = text.starts_with(name) && data.size() > mixAt && data[mixAt] == 0;
    }

    const char *readFrame(Bytes data) {
        constexpr size_t headerSize = 6;
        constexpr size_t componentSize = 3;
        constexpr uint32_t mostAcross = 4;
        if (!components_.empty() || data.size() < headerSize) {
            return damaged;
        }
        height_ = shortAt(data, 1);
        width_ = shortAt(data, 3);
        const size_t count = data[5];
        if (data[0] != 8 || (count != 1 && count != 3)) {
            return unusual;
        }
        if (width_ == 0 || height_ == 0 || data.size() < headerSize + (count * componentSize)) {
            return damaged;
        }
        if (width_ > mostPictureSide || height_ > mostPictureSide || width_ * height_ > mostPicturePixels) {
            return "it has too many pixels";
        }
        std::vector<Component> components(count);
        for (size_t i = 0; i < count; i++) {
            const Bytes from = data.subspan(headerSize + (i * componentSize), componentSize);
            Component &component = components[i];
            component = {
                .id = from[0],
                .across = uint32_t{from[1]} >> 4U,
                .down = from[1] & 0xfU,
                .quantization = from[2],
            };
            if (component.across == 0 || component.across > mostAcross || component.down == 0 ||
                component.down > mostAcross || component.quantization >= mostTables) {
                return damaged;
            }
            across_ = std::max(across_, component.across);
            down_ = std::max(down_, component.down);
        }
        columns_ = partsOf(width_, across_ * blockSide);
        rows_ = partsOf(height_, down_ * blockSide);
        for (Component &component : components) {
            component.columns = columns_ * component.across;
            component.rows = rows_ * component.down;
            component.blocks.resize(size_t{component.columns} * component.rows);
        }
        components_ = std::move(components);
        return nullptr;
    }

    static uint32_t partsOf(uint32_t size, uint32_t part) { return (size + part - 1) / part; }

    bool readCodes(Bytes data) {
        while (!data.empty()) {
            constexpr size_t headerSize = 1 + Code::longest;
            if (data.size() < headerSize) {
                return false;
            }
            const size_t kind = data[0] >> 4U;
            const size_t place = data[0] & 0xfU;
            const Bytes counts = data.subspan(1, Code::longest);
            size_t size = 0;
            for (const uint8_t count : counts) {
                size += count;
            }
            if (kind > 1 || place >= mostTables || size > 256 || size > data.size() - headerSize) {
                return false;
            }
            std::optional<Code> &code = (kind == 0 ? middleCodes_ : detailCodes_)[place];
            code = Code::of(counts, data.subspan(headerSize, size));
            if (!code) {
                return false;
            }
            data = data.subspan(headerSize + size);
        }
        return true;
    }

    bool readSteps(Bytes data) {
        while (!data.empty()) {
            const bool isLong = data[0] >> 4U != 0;
            const size_t place = data[0] & 0xfU;
            const size_t numberSize = isLong ? 2 : 1;
            if (place >= mostTables || data.size() < 1 + (blockSize * numberSize)) {
                return false;
            }
            Steps &steps = steps_[place].emplace();
            for (size_t i = 0; i < blockSize; i++) {
                const size_t at = 1 + (i * numberSize);
                steps[fileOrder[i]] = static_cast<uint16_t>(isLong ? shortAt(data, at) : data[at]);
            }
            data = data.subspan(1 + (blockSize * numberSize));
        }
        return true;
    }

    /* `rest` starts with the bits of the scan, and goes on after them. */
    const char *readScan(Bytes header, Bytes &rest) {
        constexpr size_t componentSize = 2;
        constexpr size_t endSize = 3;
        const size_t count = header.empty() ? 0 : header[0];
        if (count == 0 || count > components_.size() || header.size() < 1 + (count * componentSize) + endSize ||
            ++scans_ > mostScans) {
            return damaged;
        }
        const Bytes end = header.subspan(1 + (count * componentSize), endSize);
        const ScanPart part = {
            .first = isProgressive_ ? end[0] : 0U,
            .last = isProgressive_ ? end[1] : blockSize - 1,
            .low = isProgressive_ ? end[2] & 0xfU : 0U,
            .isAddition = isProgressive_ && end[2] >> 4U != 0,
        };
        constexpr uint32_t highestBit = 13;
        const bool isMiddle = part.first == 0 && part.last == 0;
        const bool isDetails = part.first > 0 && part.first <= part.last && part.last < blockSize && count == 1;
        if (part.low > highestBit || (isProgressive_ && !isMiddle && !isDetails)) {
            return damaged;
        }
        ScanBits bits(rest);
        std::vector<Component *> components;
        std::vector<BlockReader> readers;
        for (size_t i = 0; i < count; i++) {
            const Bytes from = header.subspan(1 + (i * componentSize), componentSize);
            const auto component = std::ranges::find(components_, from[0], &Component::id);
            const size_t middle = from[1] >> 4U;
            const size_t details = from[1] & 0xfU;
            if (component == components_.end() || middle >= mostTables || details >= mostTables ||
                std::ranges::find(components, &*component) != components.end()) {
                return damaged;
            }
            const std::optional<Code> &middleCode = middleCodes_[middle];
            const std::optional<Code> &detailCode = detailCodes_[details];
            if ((part.first == 0 && !part.isAddition && !middleCode) || (part.last > 0 && !detailCode)) {
                return damaged;
            }
            components.push_back(&*component);
            readers.emplace_back(bits, part, middleCode ? &*middleCode : nullptr, detailCode ? &*detailCode : nullptr);
        }
        const bool isWhole =
            count == 1 ? readAlone(*components[0], readers[0], bits) : readTogether(components, readers, bits);
        rest = bits.rest();
        return isWhole ? nullptr : damaged;
    }

    /* Whether the next unit can be read. */
    [[nodiscard]] bool isReady(uint32_t unit, ScanBits &bits, std::span<BlockReader> readers) const {
        if (bits.isOver()) {
            return false;
        }
        if (unit == 0 || restartInterval_ == 0 || unit % restartInterval_ != 0) {
            return true;
        }
        std::ranges::for_each(readers, &BlockReader::restart);
        return bits.restart();
    }

    /* A component that is alone in its scan leaves out the blocks that only fill up the last unit. */
    [[nodiscard]] bool readAlone(Component &component, BlockReader &reader, ScanBits &bits) const {
        const uint32_t columns = partsOf(partsOf(width_ * component.across, across_), blockSide);
        const uint32_t rows = partsOf(partsOf(height_ * component.down, down_), blockSide);
        for (uint32_t unit = 0; unit < columns * rows; unit++) {
            const size_t place = (size_t{unit / columns} * component.columns) + (unit % columns);
            if (!isReady(unit, bits, {&reader, 1}) || !reader.read(component.blocks[place])) {
                return false;
            }
        }
        return !bits.isOver();
    }

    [[nodiscard]] bool readTogether(std::span<Component *const> components, std::span<BlockReader> readers,
                                    ScanBits &bits) const {
        for (uint32_t unit = 0; unit < columns_ * rows_; unit++) {
            if (!isReady(unit, bits, readers)) {
                return false;
            }
            for (size_t i = 0; i < components.size(); i++) {
                Component &component = *components[i];
                const uint32_t left = (unit % columns_) * component.across;
                const uint32_t top = (unit / columns_) * component.down;
                for (uint32_t block = 0; block < component.across * component.down; block++) {
                    const size_t row = top + (block / component.across);
                    const size_t place = (row * component.columns) + left + (block % component.across);
                    if (!readers[i].read(component.blocks[place])) {
                        return false;
                    }
                }
            }
        }
        return !bits.isOver();
    }

    const char *draw() {
        if (components_.empty() || scans_ == 0) {
            return damaged;
        }
        std::vector<Plane> planes;
        for (const Component &component : components_) {
            const std::optional<Steps> &steps = steps_[component.quantization];
            if (!steps) {
                return damaged;
            }
            planes.emplace_back(component, *steps);
        }
        image = {.width = width_, .height = height_};
        image.pixels.reserve(size_t{width_} * height_);
        const auto lightAt = [&](size_t i, uint32_t x, uint32_t y) {
            const Component &component = components_[i];
            return planes[i].at(x * component.across / across_, y * component.down / down_);
        };
        for (uint32_t y = 0; y < height_; y++) {
            for (uint32_t x = 0; x < width_; x++) {
                const float first = lightAt(0, x, y);
                if (planes.size() == 1) {
                    const uint8_t grey = byteOf(first);
                    image.pixels.push_back({grey, grey, grey, 0xff});
                } else {
                    image.pixels.push_back(colorOf(first, lightAt(1, x, y), lightAt(2, x, y)));
                }
            }
        }
        return nullptr;
    }

    /* Mostly the first one is how bright it is, and the others how blue and how red. */
    [[nodiscard]] Color colorOf(float first, float second, float third) const {
        constexpr float middle = 128.0F;
        if (isRgb_) {
            return {byteOf(first), byteOf(second), byteOf(third), 0xff};
        }
        const float blue = second - middle;
        const float red = third - middle;
        return {byteOf(first + (1.402F * red)), byteOf(first - (0.344136F * blue) - (0.714136F * red)),
                byteOf(first + (1.772F * blue)), 0xff};
    }

    uint32_t width_ = 0;
    uint32_t height_ = 0;
    uint32_t across_ = 1; /* the most blocks that a component has in one unit */
    uint32_t down_ = 1;
    uint32_t columns_ = 0; /* of units */
    uint32_t rows_ = 0;
    uint32_t restartInterval_ = 0; /* in units, 0 for none */
    int32_t scans_ = 0;
    bool isProgressive_ = false;
    bool isRgb_ = false;
    std::vector<Component> components_;
    std::array<std::optional<Steps>, mostTables> steps_ = {};
    Codes middleCodes_ = {};
    Codes detailCodes_ = {};
};

} // namespace

bool isJpeg(std::span<const uint8_t> bytes) {
    constexpr std::array<uint8_t, 3> start = {0xff, static_cast<uint8_t>(Marker::Start), 0xff};
    return bytes.size() >= start.size() && std::ranges::equal(bytes.first(start.size()), start);
}

PictureFile readJpeg(std::span<const uint8_t> bytes) {
    if (!isJpeg(bytes)) {
        return {.image = {}, .problem = "it is not a JPEG file"};
    }
    JpegReader reader;
    if (const char *const problem = reader.read(bytes)) {
        return {.image = {}, .problem = problem};
    }
    return {.image = std::move(reader.image)};
}

} // namespace ol::loader
