#include "fake_process.hpp"

#include "ol_loader/log.hpp"
#include "ol_loader/process.hpp"

#include <cstring>

/* The game is this program. */

using namespace ol::loader;

bool Process::readBytes(uint64_t address, std::span<uint8_t> out) const {
    std::memcpy(out.data(), reinterpret_cast<const void *>(address), out.size());
    return true;
}

bool Process::write(uint64_t address, Bytes bytes) const {
    if (fake::refusesWrites) {
        return false;
    }
    std::memcpy(reinterpret_cast<void *>(address), bytes.data(), bytes.size());
    return true;
}

bool Process::holds(uint64_t address, Bytes bytes) const {
    return std::memcmp(reinterpret_cast<const void *>(address), bytes.data(), bytes.size()) == 0;
}

bool Process::writeVerified(uint64_t address, Bytes bytes) const {
    return write(address, bytes);
}

bool Process::patch(uint64_t address, Bytes bytes) const {
    return write(address, bytes);
}

void ol::loader::detail::logLine(const char * /*line*/) {}

void ol::loader::detail::showNotification(const char * /*message*/) {}
