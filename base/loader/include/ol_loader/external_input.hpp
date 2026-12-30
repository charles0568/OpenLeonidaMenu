#pragma once

#include <chrono>
#include <cstdint>
#include <deque>
#include <optional>
#include <string>
#include <string_view>

#include "core/external_pad.hpp"
#include "ol_loader/process.hpp"
#include "ol_loader/socket.hpp"

namespace ol::loader {

/* A whole controller, from a line such as {"buttons": "cross up", "leftX": -1, "r2": 0.5}. What is missing is not
 * touched. Nothing for a line that is not right. */
std::optional<ExternalPadBox::State> parsePad(std::string_view line);

/*
 * Lets a program on the local network play as a controller, while the player allows it. base/docs/EXTERNAL_INPUT.md
 * tells how. It has nothing to do with the HTTP API.
 */
class ExternalInput {
  public:
    static constexpr uint16_t usualPort = 8115;
    static constexpr std::chrono::milliseconds usualPatience{2000};

    /* A program that says nothing for longer than `patience` is gone, and lets go of everything. */
    ExternalInput(const Process &process, uint64_t box, uint16_t port = usualPort,
                  std::chrono::milliseconds patience = usualPatience);

    /* Never waits. Call it often, as the game sees a button only after it. */
    void poll();

    /* 0 while it is closed. */
    [[nodiscard]] uint16_t port() const { return portOf(listener_); }

  private:
    using Clock = std::chrono::steady_clock;

    void openOrClose();
    void acceptNewest();
    void read();
    void takeLines();
    void letGo();
    void wait(const ExternalPadBox::State &state);
    void takeNext();
    void tell();

    Process process_;
    uint64_t box_;
    uint16_t wantedPort_;
    std::chrono::milliseconds patience_;
    bool isAllowed_ = false;
    Socket listener_;
    Socket program_;
    std::string in_;
    std::deque<ExternalPadBox::State> waiting_;
    ExternalPadBox::State state_ = {};
    ExternalPadBox::State told_ = {};
    uint32_t beat_ = 0;
    Clock::time_point nextTry_;
    Clock::time_point nextBeat_;
    Clock::time_point nextChange_;
    Clock::time_point deadline_;
};

} // namespace ol::loader
