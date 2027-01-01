#include "ol_loader/update.hpp"

#include <array>
#include <cstring>
#include <thread>

#include <dlfcn.h>

#include "core/update_box.hpp"
#include "ol/text.hpp"
#include "ol/update.hpp"
#include "ol_loader/log.hpp"

namespace ol::loader {

namespace {

/* Takes any certificate. What comes back is only read as a version number, so the worst that a wrong server can do is
 * to name one that is not there. */
int32_t acceptCertificate() {
    return 0;
}

template <typename Function> bool find(void *library, const char *name, Function *&out) {
    out = reinterpret_cast<Function *>(library != nullptr ? dlsym(library, name) : nullptr);
    if (out == nullptr) {
        log("update: ", name, " was not found");
    }
    return out != nullptr;
}

/* Something of the system that has to be given back. */
class Taken {
  public:
    Taken(int32_t id, int32_t (*giveBack)(int32_t id)) : id_(id), giveBack_(giveBack) {}
    ~Taken() {
        if (id_ >= 0) {
            giveBack_(id_);
        }
    }

    Taken(const Taken &) = delete;
    Taken &operator=(const Taken &) = delete;

    [[nodiscard]] int32_t id() const { return id_; }

  private:
    int32_t id_;
    int32_t (*giveBack_)(int32_t id);
};

/* False for a number that no release of this menu can have, such as 999.999.999 in a file with a mistake. */
constexpr bool isPlausible(int32_t found, int32_t own) {
    constexpr int32_t farthest = versionNumber("100.0.0");
    return found - own <= farthest;
}

/* A request can be broken off for as long as one of these is there. */
class Breakable {
  public:
    Breakable(RunningRequest &running, int32_t id) : running_(running) { running_.begin(id); }
    ~Breakable() { running_.end(); }

    Breakable(const Breakable &) = delete;
    Breakable &operator=(const Breakable &) = delete;

  private:
    RunningRequest &running_;
};

} // namespace

bool openWeb(WebLibrary &web) {
    void *const net = dlopen("libSceNet.sprx", RTLD_LAZY);
    void *const ssl = dlopen("libSceSsl.sprx", RTLD_LAZY);
    void *const http = dlopen("libSceHttp.sprx", RTLD_LAZY);
    return find(net, "sceNetInit", web.netInit) && find(net, "sceNetPoolCreate", web.poolCreate) &&
           find(net, "sceNetPoolDestroy", web.poolDestroy) && find(ssl, "sceSslInit", web.sslInit) &&
           find(ssl, "sceSslTerm", web.sslTerm) && find(http, "sceHttpInit", web.httpInit) &&
           find(http, "sceHttpTerm", web.httpTerm) && find(http, "sceHttpCreateTemplate", web.createTemplate) &&
           find(http, "sceHttpDeleteTemplate", web.deleteTemplate) &&
           find(http, "sceHttpAddRequestHeader", web.addHeader) &&
           find(http, "sceHttpsSetSslCallback", web.setSslCallback) &&
           find(http, "sceHttpSetResponseHeaderMaxSize", web.setHeaderSize) &&
           find(http, "sceHttpSetAutoRedirect", web.setAutoRedirect) &&
           find(http, "sceHttpSetResolveTimeOut", web.setResolveTimeout) &&
           find(http, "sceHttpSetConnectTimeOut", web.setConnectTimeout) &&
           find(http, "sceHttpSetSendTimeOut", web.setSendTimeout) &&
           find(http, "sceHttpSetRecvTimeOut", web.setReceiveTimeout) &&
           find(http, "sceHttpCreateConnectionWithURL", web.createConnection) &&
           find(http, "sceHttpDeleteConnection", web.deleteConnection) &&
           find(http, "sceHttpCreateRequestWithURL", web.createRequest) &&
           find(http, "sceHttpDeleteRequest", web.deleteRequest) &&
           find(http, "sceHttpAbortRequest", web.abortRequest) && find(http, "sceHttpSendRequest", web.send) &&
           find(http, "sceHttpGetStatusCode", web.status) && find(http, "sceHttpReadData", web.read);
}

void RunningRequest::begin(int32_t id) {
    const std::scoped_lock lock(mutex_);
    id_ = id;
}

void RunningRequest::end() {
    begin(none);
}

void RunningRequest::breakOff(const WebLibrary &web) {
    const std::scoped_lock lock(mutex_);
    if (id_ != none) {
        web.abortRequest(id_);
    }
}

WebAnswer askForVersion(const WebLibrary &web, const char *address, RunningRequest &running) {
    constexpr int32_t poolSize = 128 * 1024;
    constexpr size_t heapSize = size_t{512} * 1024;
    constexpr size_t headerSize = size_t{64} * 1024; /* GitHub sends more than the usual room */
    constexpr int32_t version11 = 2;
    constexpr int32_t get = 0;
    constexpr int32_t fine = 200;
    constexpr int32_t replace = 0;
    constexpr int32_t timedOut = static_cast<int32_t>(0x80431068);
    constexpr const char *agent = "version-check/1.0";
    constexpr uint32_t patience = 10'000'000; /* microseconds, for each step */
    const auto failed = [](const char *problem, int32_t error, int32_t version = newest::notReached) {
        return WebAnswer{.version = version, .problem = problem, .error = error};
    };

    if (const int32_t error = web.netInit(); error < 0) {
        return failed("network", error);
    }
    const Taken pool(web.poolCreate("version", poolSize, 0), web.poolDestroy);
    if (pool.id() < 0) {
        return failed("network memory", pool.id());
    }
    const Taken ssl(web.sslInit(heapSize), web.sslTerm);
    if (ssl.id() < 0) {
        return failed("encryption", ssl.id());
    }
    const Taken http(web.httpInit(pool.id(), ssl.id(), heapSize), web.httpTerm);
    if (http.id() < 0) {
        return failed("web library", http.id());
    }
    const Taken settings(web.createTemplate(http.id(), agent, version11, 1), web.deleteTemplate);
    if (settings.id() < 0) {
        return failed("web settings", settings.id());
    }
    /* The library has added the firmware version and the name of the console to it. */
    if (const int32_t error = web.addHeader(settings.id(), "User-Agent", agent, replace); error < 0) {
        return failed("user agent", error);
    }
    if (const int32_t error = web.setSslCallback(settings.id(), acceptCertificate, nullptr); error < 0) {
        return failed("certificates", error);
    }
    if (const int32_t error = web.setHeaderSize(settings.id(), headerSize); error < 0) {
        return failed("header size", error);
    }
    /* It would lead to somebody else, such as the login page of a hotel. */
    if (const int32_t error = web.setAutoRedirect(settings.id(), 0); error < 0) {
        return failed("redirects", error);
    }
    web.setResolveTimeout(settings.id(), patience);
    web.setConnectTimeout(settings.id(), patience);
    web.setSendTimeout(settings.id(), patience);
    web.setReceiveTimeout(settings.id(), patience);
    const Taken connection(web.createConnection(settings.id(), address, 0), web.deleteConnection);
    if (connection.id() < 0) {
        return failed("connection", connection.id());
    }
    const Taken request(web.createRequest(connection.id(), get, address, 0), web.deleteRequest);
    if (request.id() < 0) {
        return failed("request", request.id());
    }
    const Breakable breakable(running, request.id());
    if (const int32_t error = web.send(request.id(), nullptr, 0); error < 0) {
        return failed("sending", error, error == timedOut ? newest::noAnswer : newest::notReached);
    }
    int32_t status = 0;
    if (const int32_t error = web.status(request.id(), &status); error < 0) {
        return failed("status", error, newest::noAnswer);
    }
    if (status != fine) {
        return failed("answer of the server", status, newest::noVersion);
    }
    std::array<char, 64> text = {}; /* a version is far shorter */
    size_t length = 0;
    while (length < text.size()) {
        const int32_t size = web.read(request.id(), text.data() + length, text.size() - length);
        if (size < 0) {
            return failed("reading", size, newest::noAnswer);
        }
        if (size == 0) {
            break;
        }
        length += static_cast<size_t>(size);
    }
    const int32_t version = length < text.size() ? versionNumber(text.data(), length) : 0;
    return version != 0 ? WebAnswer{.version = version}
                        : failed("no version in the answer", static_cast<int32_t>(length), newest::noVersion);
}

UpdateCheck::~UpdateCheck() {
    constexpr std::chrono::milliseconds pause{20};
    while (isRunning_ && !isDone_.load(std::memory_order_acquire)) {
        request_.breakOff(web_);
        std::this_thread::sleep_for(pause);
    }
    join();
}

void UpdateCheck::join() {
    if (isRunning_) {
        pthread_join(thread_, nullptr);
        isRunning_ = false;
    }
}

void *UpdateCheck::run(void *self) {
    auto &check = *static_cast<UpdateCheck *>(self);
    check.answer_ = askForVersion(check.web_, check.address_, check.request_);
    check.isDone_.store(true, std::memory_order_release);
    return nullptr;
}

bool UpdateCheck::start() {
    constexpr size_t stackSize = size_t{1024} * 1024;
    if (isRunning_) {
        return false;
    }
    isOpen_ = isOpen_ || open_(web_);
    if (!isOpen_) {
        return false;
    }
    pthread_attr_t options;
    if (pthread_attr_init(&options) != 0) {
        return false;
    }
    pthread_attr_setstacksize(&options, stackSize);
    isDone_.store(false, std::memory_order_relaxed);
    isOverdue_ = false;
    deadline_ = Clock::now() + patience_;
    const int error = pthread_create(&thread_, &options, run, this);
    pthread_attr_destroy(&options);
    isRunning_ = error == 0;
    if (!isRunning_) {
        log("update: no thread for it, error ", error);
    }
    return isRunning_;
}

std::optional<WebAnswer> UpdateCheck::poll() {
    if (!isRunning_) {
        return std::nullopt;
    }
    if (isDone_.load(std::memory_order_acquire)) {
        join();
        return isOverdue_ ? std::nullopt : std::optional(answer_);
    }
    if (Clock::now() < deadline_) {
        return std::nullopt;
    }
    request_.breakOff(web_);
    if (isOverdue_) {
        return std::nullopt;
    }
    isOverdue_ = true;
    return WebAnswer{.version = newest::noAnswer, .problem = "time limit"};
}

Updates::Updates(const Process &process, uint64_t box, UpdateCheck &check, const char *own)
    : process_(process), box_(box), check_(check), own_(versionNumber(own, std::strlen(own))) {}

void Updates::poll() {
    const auto wanted = process_.read<uint32_t>(box_ + offsetof(UpdateBox, isWanted));
    const bool isWanted = wanted ? *wanted != 0 : isWanted_;
    const bool isSwitchedOn = isWanted && !isWanted_;
    isWanted_ = isWanted;
    if (const auto answer = check_.poll(); answer && isWanted_) {
        take(*answer);
    } else if (isSwitchedOn && !isKnown_ && !check_.isRunning()) {
        look();
    }
    if (untold_ && process_.write(box_ + offsetof(UpdateBox, newest), bytesOf(*untold_))) {
        untold_.reset();
    }
}

void Updates::look() {
    if (!check_.hasAddress()) {
        untold_ = newest::notAsked;
        return;
    }
    log("update: asking for the newest version");
    untold_ = check_.start() ? newest::notKnownYet : newest::notReached;
}

void Updates::take(const WebAnswer &answer) {
    if (answer.problem != nullptr) {
        log("update: failed at ", answer.problem, ", error ", Hex{static_cast<uint32_t>(answer.error)});
        untold_ = answer.version;
        return;
    }
    char text[24];
    TextWriter found(text);
    appendVersion(found, answer.version);
    if (!isPlausible(answer.version, own_)) {
        log("update: failed, ", text, " cannot be a version of this menu");
        untold_ = newest::noVersion;
        return;
    }
    log("update: the newest version is ", text, isNewer(answer.version, own_) ? ", which is newer" : ", nothing newer");
    isKnown_ = true;
    untold_ = answer.version;
}

} // namespace ol::loader
