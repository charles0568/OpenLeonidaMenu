#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>

/* For files of which only small parts are needed, and whose sizes cannot be trusted. */

namespace ol::loader {

/* Reads from one end to the other. */
class ByteStream {
  public:
    virtual ~ByteStream() = default;

    /* Returns how many bytes there were, which is only less than asked for at the end. */
    virtual size_t read(std::span<uint8_t> out) = 0;

    /* Returns false when there are not so many. */
    virtual bool skip(uint64_t count) = 0;

    /* The next bytes, or nothing when there are not so many. */
    template <size_t size> std::optional<std::array<uint8_t, size>> take() {
        std::array<uint8_t, size> bytes = {};
        return read(bytes) == size ? std::optional(bytes) : std::nullopt;
    }

  protected:
    ByteStream() = default;
    ByteStream(const ByteStream &) = default;
    ByteStream &operator=(const ByteStream &) = default;
};

/* Keeps the last block, so that many small reads beside each other are only one of the file. */
class BlockFile {
  public:
    explicit BlockFile(const std::string &path);
    ~BlockFile();
    BlockFile(const BlockFile &) = delete;
    BlockFile &operator=(const BlockFile &) = delete;

    /* 0 for what is not a file. */
    [[nodiscard]] uint64_t size() const { return size_; }

    /* Returns how many bytes there were. */
    size_t read(uint64_t place, std::span<uint8_t> out);

  private:
    bool load(uint64_t place);

    int file_;
    uint64_t size_ = 0;
    std::array<uint8_t, 4096> block_ = {};
    uint64_t blockPlace_ = 0;
    size_t blockSize_ = 0;
};

/* A copy goes on by itself, to look ahead. The file has to stay. */
class FilePart final : public ByteStream {
  public:
    explicit FilePart(BlockFile &file) : file_(&file), end_(file.size()) {}

    size_t read(std::span<uint8_t> out) override;
    bool skip(uint64_t count) override;

    /* The next bytes as a part of their own, and goes on after them. It is shorter when there are not so many. */
    FilePart part(uint64_t size);

  private:
    [[nodiscard]] uint64_t left() const { return end_ - place_; }

    BlockFile *file_;
    uint64_t place_ = 0;
    uint64_t end_;
};

} // namespace ol::loader
