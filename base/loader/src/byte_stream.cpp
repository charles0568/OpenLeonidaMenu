#include "ol_loader/byte_stream.hpp"

#include <algorithm>

#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>

namespace ol::loader {

BlockFile::BlockFile(const std::string &path) : file_(open(path.c_str(), O_RDONLY | O_NONBLOCK)) {
    struct stat status = {};
    if (file_ >= 0 && fstat(file_, &status) == 0 && S_ISREG(status.st_mode)) {
        size_ = static_cast<uint64_t>(status.st_size);
    }
}

BlockFile::~BlockFile() {
    if (file_ >= 0) {
        close(file_);
    }
}

bool BlockFile::load(uint64_t place) {
    const ssize_t count = pread(file_, block_.data(), block_.size(), static_cast<off_t>(place));
    blockPlace_ = place;
    blockSize_ = count > 0 ? static_cast<size_t>(count) : 0;
    return blockSize_ > 0;
}

size_t BlockFile::read(uint64_t place, std::span<uint8_t> out) {
    size_t done = 0;
    while (done < out.size() && place < size_) {
        const bool isInBlock = place >= blockPlace_ && place - blockPlace_ < blockSize_;
        if (!isInBlock && !load(place)) {
            break;
        }
        const size_t start = place - blockPlace_;
        const size_t count = std::min(blockSize_ - start, out.size() - done);
        std::copy_n(block_.begin() + start, count, out.begin() + done);
        done += count;
        place += count;
    }
    return done;
}

size_t FilePart::read(std::span<uint8_t> out) {
    const size_t count = file_->read(place_, out.first(std::min<uint64_t>(out.size(), left())));
    place_ += count;
    return count;
}

bool FilePart::skip(uint64_t count) {
    const bool isEnough = count <= left();
    place_ += std::min(count, left());
    return isEnough;
}

FilePart FilePart::part(uint64_t size) {
    FilePart part = *this;
    part.end_ = place_ + std::min(size, left());
    place_ = part.end_;
    return part;
}

} // namespace ol::loader
