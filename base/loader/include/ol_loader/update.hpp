#pragma once

#include <atomic>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <mutex>
#include <optional>

#include <pthread.h>

#include "ol_loader/process.hpp"

/* Asks a web address for the newest version of the menu. */

namespace ol::loader {

/* The system's libraries for the web. Opened only for this, so that the menu also loads without them. */
struct WebLibrary {
    int32_t (*netInit)();
    int32_t (*poolCreate)(const char *name, int32_t size, int32_t flags);
    int32_t (*poolDestroy)(int32_t pool);
    int32_t (*sslInit)(size_t size);
    int32_t (*sslTerm)(int32_t ssl);
    int32_t (*httpInit)(int32_t pool, int32_t ssl, size_t size);
    int32_t (*httpTerm)(int32_t http);
    int32_t (*createTemplate)(int32_t http, const char *agent, int32_t version, int32_t usesProxy);
    int32_t (*deleteTemplate)(int32_t settings);
    int32_t (*addHeader)(int32_t settings, const char *name, const char *value, int32_t mode);
    int32_t (*setSslCallback)(int32_t settings, int32_t (*callback)(), void *data);
    int32_t (*setHeaderSize)(int32_t settings, size_t size);
    int32_t (*setAutoRedirect)(int32_t settings, int32_t follows);
    int32_t (*setResolveTimeout)(int32_t id, uint32_t microseconds);
    int32_t (*setConnectTimeout)(int32_t id, uint32_t microseconds);
    int32_t (*setSendTimeout)(int32_t id, uint32_t microseconds);
    int32_t (*setReceiveTimeout)(int32_t id, uint32_t microseconds);
    int32_t (*createConnection)(int32_t settings, const char *address, int32_t staysOpen);
    int32_t (*deleteConnection)(int32_t connection);
    int32_t (*createRequest)(int32_t connection, int32_t method, const char *address, uint64_t length);
    int32_t (*deleteRequest)(int32_t request);
    int32_t (*abortRequest)(int32_t request);
    int32_t (*send)(int32_t request, const void *data, size_t size);
    int32_t (*status)(int32_t request, int32_t *status);
    int32_t (*read)(int32_t request, void *data, size_t size);
};

/* Returns false when something is missing. */
bool openWeb(WebLibrary &web);

/* The request that is under way, so that another thread can break it off. */
class RunningRequest {
  public:
    void begin(int32_t id);
    void end();

    /* It may not have begun yet, so go on calling this until the thread of the request has ended. */
    void breakOff(const WebLibrary &web);

  private:
    static constexpr int32_t none = -1;

    std::mutex mutex_; /* nobody may use a request that is being deleted */
    int32_t id_ = none;
};

struct WebAnswer {
    int32_t version = 0;           /* as newestVersion() */
    const char *problem = nullptr; /* the step that failed */
    int32_t error = 0;             /* of the system, or the status of the web server */
};

/* Takes some seconds. Gives everything back that it took. */
WebAnswer askForVersion(const WebLibrary &web, const char *address, RunningRequest &running);

/*
 * Asks on a thread of its own, one request at a time. At the end of a program, the SDK unloads the libraries that the
 * thread is in. So the end of this object breaks the request off and waits for the thread. Let it outlive everything
 * that somebody else waits for.
 */
class UpdateCheck {
  public:
    using Open = bool (*)(WebLibrary &web);
    static constexpr std::chrono::milliseconds usualPatience{30'000};

    /* No answer within `patience` is a problem too. */
    explicit UpdateCheck(const char *address, Open open = openWeb, std::chrono::milliseconds patience = usualPatience)
        : address_(address), open_(open), patience_(patience) {}
    ~UpdateCheck();

    UpdateCheck(const UpdateCheck &) = delete;
    UpdateCheck &operator=(const UpdateCheck &) = delete;

    [[nodiscard]] bool hasAddress() const { return address_[0] != '\0'; }
    [[nodiscard]] bool isRunning() const { return isRunning_; }

    /* Call it on the thread that works with the game: opening libraries uses the same way into the system, which two
     * threads must not do at once. Returns false when there will be no answer. */
    bool start();

    /* The answer, once. */
    std::optional<WebAnswer> poll();

  private:
    using Clock = std::chrono::steady_clock;

    static void *run(void *self);
    void join();

    const char *address_;
    Open open_;
    std::chrono::milliseconds patience_;
    WebLibrary web_ = {};
    bool isOpen_ = false; /* the library */
    pthread_t thread_ = {};
    bool isRunning_ = false; /* there is a thread to wait for */
    bool isOverdue_ = false; /* its answer comes too late */
    Clock::time_point deadline_;
    RunningRequest request_;
    WebAnswer answer_;
    std::atomic<bool> isDone_ = false;
};

/* Looks for a newer version while the player wants it, and tells the menu. */
class Updates {
  public:
    /* `own` is the version of this menu. */
    Updates(const Process &process, uint64_t box, UpdateCheck &check, const char *own);

    void poll();

  private:
    void look();
    void take(const WebAnswer &answer);

    Process process_;
    uint64_t box_;
    UpdateCheck &check_;
    int32_t own_;
    bool isWanted_ = false;
    bool isKnown_ = false;
    std::optional<int32_t> untold_; /* what the menu has to know */
};

} // namespace ol::loader
