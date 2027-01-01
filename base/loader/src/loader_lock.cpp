#include "ol_loader/loader_lock.hpp"

#include <algorithm>
#include <thread>

#include <fcntl.h>
#include <sys/file.h>
#include <unistd.h>

#include "ol_loader/log.hpp"

namespace ol::loader {

namespace {

using namespace std::chrono_literals;
using Clock = std::chrono::steady_clock;

constexpr auto pause = 20ms;

} // namespace

LoaderLock::LoaderLock(const char *path) : file_(open(path, O_CREAT | O_RDWR, 0666)) {}

LoaderLock::~LoaderLock() {
    release();
}

/* A loader that crashes does not get here, so the file still says that it was running. */
void LoaderLock::release() {
    if (isHeld_) {
        tell(State::Left);
        isHeld_ = false;
    }
    if (file_ >= 0) {
        close(file_);
        file_ = -1;
    }
}

void LoaderLock::makeRoom() {
    own_.place = {};
    release();
}

/* A console where the file cannot be made has no lock, and works without. */
bool LoaderLock::take() {
    if (file_ >= 0 && flock(file_, LOCK_EX | LOCK_NB) != 0) {
        return false;
    }
    isHeld_ = true;
    own_.place = read().place;
    ask(0);
    tell(State::Starting);
    return true;
}

LoaderLock::Record LoaderLock::read() const {
    Record record;
    const bool isWhole = pread(file_, &record, sizeof record, 0) == static_cast<ssize_t>(sizeof record);
    return isWhole && record.magic == Record::expectedMagic ? record : Record();
}

/* Another loader that has only just started may not have written it yet. */
LoaderLock::Record LoaderLock::readOther() const {
    constexpr int mostTries = 10;
    Record record = read();
    for (int i = 0; i < mostTries && (record.state == State::Unknown || record.state == State::Left); i++) {
        std::this_thread::sleep_for(pause);
        record = read();
    }
    return record;
}

void LoaderLock::write() const {
    static_cast<void>(pwrite(file_, &own_, sizeof own_, 0));
}

uint32_t LoaderLock::readNumber(off_t place) const {
    uint32_t number = 0;
    return pread(file_, &number, sizeof number, place) == static_cast<ssize_t>(sizeof number) ? number : 0;
}

void LoaderLock::writeNumber(off_t place, uint32_t number) const {
    static_cast<void>(pwrite(file_, &number, sizeof number, place));
}

/* A refused request is made again until the game goes on. A loader that ends meanwhile makes none any more, so the menu
 * never leaves for nobody. */
LoaderLock::Turn LoaderLock::waitForTurn(const Patience &patience, const std::function<bool()> &hasRoom) {
    constexpr auto longLeave = 10s;
    if (take()) {
        return Turn::Free;
    }
    const Record other = readOther();
    if (other.state == State::Unknown || other.state == State::Left) {
        return Turn::TooOld;
    }
    if (other.state == State::Running && hasRoom && !hasRoom()) {
        return Turn::NoRoom;
    }
    log("lock: another loader is there already, asking it to make room");
    const uint32_t mine = readNumber(newestAt) + 1;
    writeNumber(newestAt, mine);
    const Clock::time_point start = Clock::now();
    Clock::time_point lastAsked = start;
    uint32_t number = std::max(other.refused + 1, 1U);
    ask(number);
    bool isTold = false;
    const auto tellOnce = [&isTold](const char *message) {
        if (!isTold) {
            notify(message);
            isTold = true;
        }
    };
    for (;; std::this_thread::sleep_for(pause)) {
        if (readNumber(newestAt) != mine) {
            return Turn::Overtaken;
        }
        if (take()) {
            return Turn::MadeRoom;
        }
        const Record now = read();
        const auto unanswered = Clock::now() - lastAsked;
        if (now.refused == number) {
            if (now.refusal == Refusal::CodeChanged) {
                return Turn::CodeChanged;
            }
            if (Clock::now() - start >= patience.standstill) {
                return Turn::NotNow;
            }
            tellOnce("Go back to the game, then the new menu loads.");
            number++;
            ask(number);
            lastAsked = Clock::now();
        } else if (now.state == State::Leaving) {
            if (Clock::now() - start >= longLeave) {
                tellOnce("The menu before this one is still leaving. Go back to the game.");
            }
        } else if (const bool isStarting = now.state == State::Starting;
                   unanswered >= (isStarting ? patience.starting : patience.answer)) {
            ask(0);
            return isStarting ? Turn::Starting : Turn::NotNow;
        }
    }
}

void LoaderLock::tell(State state) {
    own_.state = state;
    write();
}

void LoaderLock::tellRunning(const Place &place) {
    own_.place = place;
    tell(State::Running);
}

void LoaderLock::tellLeaving() {
    tell(State::Leaving);
}

bool LoaderLock::isAsked() const {
    const uint32_t number = asked();
    return number != 0 && number != own_.refused;
}

void LoaderLock::refuse(Refusal reason) {
    own_.refused = asked();
    own_.refusal = reason;
    tell(State::Running);
}

} // namespace ol::loader
