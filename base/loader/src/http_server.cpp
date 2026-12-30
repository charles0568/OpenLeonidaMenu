#include "ol_loader/http_server.hpp"

#include <algorithm>
#include <array>
#include <utility>

#include <sys/socket.h>

namespace ol::loader {

namespace {

using namespace std::chrono_literals;

constexpr auto timeBetweenTries = 1s;
constexpr auto timeBetweenSigns = 15s;

/* A stream that takes no more than this is lost. */
constexpr size_t mostWaiting = size_t{256} * 1024;

} // namespace

HttpServer::HttpServer(uint16_t port, Handler handler, std::chrono::milliseconds patience)
    : wantedPort_(port), handler_(std::move(handler)), patience_(patience) {
    openListener();
}

uint16_t HttpServer::port() const {
    return portOf(listener_);
}

void HttpServer::poll() {
    if (!listener_ && Clock::now() >= nextTry_) {
        openListener();
    }
    acceptAll();
    keepStreamsAlive();
    for (Connection &connection : connections_) {
        if (connection.state != State::Answering) {
            read(connection);
        }
        if (connection.state == State::Answering || connection.state == State::Streaming) {
            send(connection);
        }
        const bool hasTime = connection.state == State::Streaming || connection.state == State::Waiting;
        if (!hasTime && Clock::now() >= connection.deadline) {
            connection.state = State::Closed;
        }
    }
    std::erase_if(connections_, [](const Connection &connection) { return connection.state == State::Closed; });
}

void HttpServer::openListener() {
    listener_ = listenOn(wantedPort_);
    nextTry_ = Clock::now() + timeBetweenTries;
}

void HttpServer::acceptAll() {
    while (connections_.size() < mostConnections) {
        Socket socket = acceptFrom(listener_);
        if (!socket) {
            return;
        }
        connections_.push_back({
            .socket = std::move(socket),
            .deadline = Clock::now() + patience_,
            .ticket = ++tickets_,
        });
    }
}

void HttpServer::read(Connection &connection) {
    std::array<char, 1024> bytes = {};
    while (connection.state != State::Closed) {
        const ssize_t size = recv(connection.socket.file(), bytes.data(), bytes.size(), 0);
        if (size <= 0) {
            if (size == 0 || !hasToWait()) {
                connection.state = State::Closed;
            }
            return;
        }
        if (connection.state != State::Reading) {
            continue; /* there is nothing more to ask for */
        }
        connection.in.append(bytes.data(), static_cast<size_t>(size));
        const size_t length = lengthOfRequest(connection.in).value_or(connection.in.size() + 1);
        if (connection.in.size() >= length || length > longestRequest) {
            handle(connection);
            return;
        }
    }
}

void HttpServer::handle(Connection &connection) {
    const size_t length = lengthOfRequest(connection.in).value_or(longestRequest + 1);
    auto request =
        length <= longestRequest ? parseRequest(std::string_view(connection.in).substr(0, length)) : std::nullopt;
    if (!request) {
        answer(connection, {.status = 400, .body = R"({"ok":false,"error":"bad_request","message":"No request."})"});
        return;
    }
    request->ticket = connection.ticket;
    connection.state = State::Waiting;
    if (const auto now = handler_(*request)) {
        answer(connection, *now);
    }
}

void HttpServer::answer(Connection &connection, const HttpAnswer &answer) const {
    const bool isTooMuch = answer.isStream && streams() >= mostStreams;
    connection.out = writeAnswer(isTooMuch ? HttpAnswer{.status = 503,
                                                        .body = R"({"ok":false,"error":"busy",)"
                                                                R"("message":"Too many listen."})"}
                                           : answer);
    connection.deadline = Clock::now() + patience_;
    connection.state = answer.isStream && !isTooMuch ? State::Streaming : State::Answering;
    send(connection);
}

void HttpServer::answerLater(uint32_t ticket, const HttpAnswer &answer) {
    for (Connection &connection : connections_) {
        if (connection.ticket == ticket && connection.state == State::Waiting) {
            this->answer(connection, answer);
        }
    }
}

void HttpServer::send(Connection &connection) const {
    while (!connection.out.empty()) {
        const ssize_t size = ::send(connection.socket.file(), connection.out.data(), connection.out.size(), sendFlags);
        if (size < 0) {
            const bool isBehind = connection.state == State::Streaming && connection.out.size() > mostWaiting;
            if (!hasToWait() || isBehind) {
                connection.state = State::Closed;
            }
            return;
        }
        connection.out.erase(0, static_cast<size_t>(size));
    }
    if (connection.state == State::Answering) {
        connection.state = State::Closed;
    }
}

void HttpServer::sendEvent(std::string_view name, std::string_view json) {
    for (Connection &connection : connections_) {
        if (connection.state == State::Streaming) {
            connection.out.append("event: ").append(name).append("\ndata: ").append(json).append("\n\n");
        }
    }
}

/* A comment, which programs leave out. A connection that is gone shows when it is sent. */
void HttpServer::keepStreamsAlive() {
    if (Clock::now() < nextSign_) {
        return;
    }
    nextSign_ = Clock::now() + timeBetweenSigns;
    for (Connection &connection : connections_) {
        if (connection.state == State::Streaming) {
            connection.out.append(":\n\n");
        }
    }
}

size_t HttpServer::streams() const {
    return static_cast<size_t>(std::ranges::count(connections_, State::Streaming, &Connection::state));
}

} // namespace ol::loader
