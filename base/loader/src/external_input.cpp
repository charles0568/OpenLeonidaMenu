#include "ol_loader/external_input.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>

#include <sys/socket.h>

#include "ol/input.hpp"
#include "ol_loader/http_message.hpp"
#include "ol_loader/log.hpp"

namespace ol::loader {

namespace {

using namespace std::chrono_literals;
using State = ExternalPadBox::State;

constexpr auto timeBetweenTries = 1s;
constexpr auto timeBetweenBeats = 200ms;
constexpr size_t longestLine = 512;

/* So that the game sees a button too that is pressed only for a moment. */
constexpr auto shortestPress = 60ms;
constexpr size_t mostWaiting = 64;

constexpr uint8_t middle = 128;
constexpr uint8_t whole = 255;
constexpr State untouched = {.leftX = middle, .leftY = middle, .rightX = middle, .rightY = middle, .isConnected = true};

struct Button {
    std::string_view name;
    uint32_t button;
};

constexpr Button buttonNames[] = {
    {"up", buttons::padUp},        {"down", buttons::padDown},
    {"left", buttons::padLeft},    {"right", buttons::padRight},
    {"cross", buttons::cross},     {"circle", buttons::circle},
    {"square", buttons::square},   {"triangle", buttons::triangle},
    {"l1", buttons::l1},           {"r1", buttons::r1},
    {"l2", buttons::l2},           {"r2", buttons::r2},
    {"l3", buttons::l3},           {"r3", buttons::r3},
    {"options", buttons::options}, {"touchpad", buttons::touchpad},
};

struct Axis {
    std::string_view name;
    uint8_t State::*place;
    bool isTrigger;
};

constexpr Axis axes[] = {
    {"leftX", &State::leftX, false},   {"leftY", &State::leftY, false}, {"rightX", &State::rightX, false},
    {"rightY", &State::rightY, false}, {"l2", &State::l2, true},        {"r2", &State::r2, true},
};

/* The names with spaces between them. */
bool readButtons(std::string_view names, uint32_t &out) {
    while (!names.empty()) {
        const size_t end = std::min(names.find(' '), names.size());
        const std::string_view name = names.substr(0, end);
        names.remove_prefix(std::min(end + 1, names.size()));
        const auto *const button = std::ranges::find(buttonNames, name, &Button::name);
        if (!name.empty() && button == std::end(buttonNames)) {
            return false;
        }
        out |= name.empty() ? 0 : button->button;
    }
    return true;
}

bool readAxis(const Axis &axis, double value, State &out) {
    if (!(value >= (axis.isTrigger ? 0.0 : -1.0) && value <= 1.0)) {
        return false;
    }
    const double place = axis.isTrigger ? value * whole : middle + (value * middle);
    out.*axis.place = static_cast<uint8_t>(std::min(std::lround(place), long{whole}));
    return true;
}

} // namespace

std::optional<State> parsePad(std::string_view line) {
    const auto fields = parseJsonObject(line);
    if (!fields) {
        return std::nullopt;
    }
    State state = untouched;
    for (const auto &[name, value] : *fields) {
        const auto *const axis = std::ranges::find(axes, name, &Axis::name);
        const auto *const number = std::get_if<double>(&value);
        const auto *const text = std::get_if<std::string>(&value);
        const bool isGood = axis != std::end(axes) ? number && readAxis(*axis, *number, state)
                                                   : name == "buttons" && text && readButtons(*text, state.buttons);
        if (!isGood) {
            return std::nullopt;
        }
    }
    /* The console tells a trigger in both ways too. */
    const auto matchTrigger = [&state](uint32_t button, uint8_t &pull) {
        if (pull != 0) {
            state.buttons |= button;
        } else if ((state.buttons & button) != 0) {
            pull = whole;
        }
    };
    matchTrigger(buttons::l2, state.l2);
    matchTrigger(buttons::r2, state.r2);
    return state;
}

ExternalInput::ExternalInput(const Process &process, uint64_t box, uint16_t port, std::chrono::milliseconds patience)
    : process_(process), box_(box), wantedPort_(port), patience_(patience) {}

void ExternalInput::poll() {
    openOrClose();
    if (isAllowed_) {
        acceptNewest();
        read();
        if (program_ && Clock::now() >= deadline_) {
            log("input: the external controller says nothing any more");
            letGo();
        }
    }
    takeNext();
    tell();
}

void ExternalInput::openOrClose() {
    const bool isAllowed = process_.read<uint32_t>(box_ + offsetof(ExternalPadBox, isAllowed)).value_or(0) != 0;
    if (!isAllowed && isAllowed_) {
        letGo();
        waiting_.clear();
        state_ = {};
        listener_ = Socket();
        log("input: closed");
    }
    if (isAllowed && !listener_ && (!isAllowed_ || Clock::now() >= nextTry_)) {
        listener_ = listenOn(wantedPort_);
        nextTry_ = Clock::now() + timeBetweenTries;
        if (!isAllowed_) {
            log(listener_ ? "input: open on port " : "input: could not open port ", wantedPort_);
        }
    }
    isAllowed_ = isAllowed;
}

/* A program that starts again does not have to wait until its old connection is noticed to be gone. */
void ExternalInput::acceptNewest() {
    while (Socket socket = acceptFrom(listener_)) {
        letGo();
        program_ = std::move(socket);
        wait(untouched);
        deadline_ = Clock::now() + patience_;
        log("input: an external controller is connected");
    }
}

void ExternalInput::read() {
    std::array<char, 1024> bytes = {};
    while (program_) {
        const ssize_t size = recv(program_.file(), bytes.data(), bytes.size(), 0);
        if (size > 0) {
            in_.append(bytes.data(), static_cast<size_t>(size));
            takeLines();
        } else if (size == 0 || !hasToWait()) {
            log("input: the external controller is gone");
            letGo();
        } else {
            return;
        }
    }
}

/* Each line is the whole controller. A web page can't get this far, as the first line of its request is none of ours.
 */
void ExternalInput::takeLines() {
    size_t end = 0;
    while ((end = in_.find('\n')) != std::string::npos) {
        const auto state = parsePad(std::string_view(in_).substr(0, end));
        in_.erase(0, end + 1);
        if (!state) {
            constexpr std::string_view answer = "{\"ok\":false,\"message\":\"This line is not right.\"}\n";
            static_cast<void>(::send(program_.file(), answer.data(), answer.size(), sendFlags));
            log("input: a line of the external controller was not right");
            letGo();
            return;
        }
        wait(*state);
        deadline_ = Clock::now() + patience_;
    }
    if (in_.size() > longestLine) {
        letGo();
    }
}

/* After what it pressed before. */
void ExternalInput::letGo() {
    if (program_) {
        program_ = Socket();
        in_.clear();
        wait({});
    }
}

/* Only another button makes a new entry, so that the sticks are never behind. */
void ExternalInput::wait(const State &state) {
    if (waiting_.size() >= mostWaiting) {
        waiting_.clear();
    }
    if (!waiting_.empty() && waiting_.back().buttons == state.buttons) {
        waiting_.back() = state;
    } else {
        waiting_.push_back(state);
    }
}

void ExternalInput::takeNext() {
    while (!waiting_.empty()) {
        if (waiting_.front().buttons != state_.buttons) {
            if (Clock::now() < nextChange_) {
                return;
            }
            nextChange_ = Clock::now() + shortestPress;
        }
        state_ = waiting_.front();
        waiting_.pop_front();
    }
}

void ExternalInput::tell() {
    if (state_ != told_ && process_.write(box_ + offsetof(ExternalPadBox, state), bytesOf(state_))) {
        told_ = state_;
    }
    if (state_.isConnected && Clock::now() >= nextBeat_) {
        nextBeat_ = Clock::now() + timeBetweenBeats;
        static_cast<void>(process_.write(box_ + offsetof(ExternalPadBox, beat), bytesOf(++beat_)));
    }
}

} // namespace ol::loader
