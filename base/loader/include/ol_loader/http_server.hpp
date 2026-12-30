#pragma once

#include <chrono>
#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "ol_loader/http_message.hpp"
#include "ol_loader/socket.hpp"

namespace ol::loader {

/*
 * A small HTTP server for the local network. It never waits for anybody, so that the loader can do its other work, and
 * has to be polled often. Each connection gets one answer.
 */
class HttpServer {
  public:
    /* Without an answer, the one who asked waits for answerLater. */
    using Handler = std::function<std::optional<HttpAnswer>(const HttpRequest &request)>;

    static constexpr size_t mostConnections = 8;
    static constexpr size_t mostStreams = 4;
    static constexpr size_t longestRequest = 4096;
    static constexpr std::chrono::milliseconds usualPatience{5000};

    /* With port 0 the system picks one. `patience` is for a request to come in, and for an answer to go out. */
    HttpServer(uint16_t port, Handler handler, std::chrono::milliseconds patience = usualPatience);

    void poll();

    /* To a request that the handler did not answer. Does nothing when the program is gone. */
    void answerLater(uint32_t ticket, const HttpAnswer &answer);

    /* To all streams. The text may not have line breaks. */
    void sendEvent(std::string_view name, std::string_view json);

    /* 0 while it is not open. */
    [[nodiscard]] uint16_t port() const;

    [[nodiscard]] size_t connections() const { return connections_.size(); }
    [[nodiscard]] size_t streams() const;

  private:
    using Clock = std::chrono::steady_clock;
    enum class State : uint8_t { Reading, Waiting, Answering, Streaming, Closed };

    struct Connection {
        Socket socket;
        Clock::time_point deadline;
        uint32_t ticket = 0;
        State state = State::Reading;
        std::string in;
        std::string out;
    };

    void openListener();
    void acceptAll();
    void read(Connection &connection);
    void handle(Connection &connection);
    void answer(Connection &connection, const HttpAnswer &answer) const;
    void send(Connection &connection) const;
    void keepStreamsAlive();

    uint16_t wantedPort_;
    Handler handler_;
    std::chrono::milliseconds patience_;
    Socket listener_;
    Clock::time_point nextTry_;
    Clock::time_point nextSign_;
    std::vector<Connection> connections_;
    uint32_t tickets_ = 0;
};

} // namespace ol::loader
