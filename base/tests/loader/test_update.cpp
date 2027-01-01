#include "check.hpp"
#include "fake_process.hpp"

#include "core/update_box.hpp"
#include "ol/update.hpp"
#include "ol_loader/update.hpp"

#include <algorithm>
#include <atomic>
#include <cstring>
#include <memory>
#include <string>
#include <thread>

using namespace ol;
using namespace ol::loader;
using namespace std::chrono_literals;

namespace {

/* The web as the console's library shows it. */
struct Web {
    std::string text = "1.41.0\n";
    int32_t status = 200;
    int32_t failsAt = 0; /* which call that can fail */
    int32_t sendingFails = 0;
    int32_t calls = 0;
    int32_t open = 0; /* what was taken and not given back */
    size_t at = 0;
    bool isRedirected = false; /* to where the text is */
    bool followsRedirects = true;
    std::string agent;     /* what the library would send */
    std::string sentAgent; /* what it sent */
} web;

/* A server that never answers. The library waits for it until the request is broken off, if that works. */
struct Silence {
    std::atomic<bool> isThere = false;
    std::atomic<bool> hearsAbort = true;
    std::atomic<int32_t> aborts = 0;
} silence;

int32_t sendRequest() {
    while (silence.isThere && !(silence.hearsAbort && silence.aborts > 0)) {
        std::this_thread::sleep_for(1ms);
    }
    return silence.isThere ? -7 : web.sendingFails;
}

int32_t step(int32_t result) {
    return ++web.calls == web.failsAt ? -5 : result;
}

int32_t take() {
    const int32_t id = step(3);
    web.open += id >= 0 ? 1 : 0;
    return id;
}

int32_t giveBack(int32_t id) {
    CHECK_EQUAL(id, 3);
    web.open--;
    return 0;
}

int32_t readSome(void *data, size_t size) {
    const size_t part = std::min({size, web.text.size() - web.at, size_t{4}});
    std::memcpy(data, web.text.data() + web.at, part);
    web.at += part;
    return static_cast<int32_t>(part);
}

constexpr WebLibrary library = {
    .netInit = [] { return step(0); },
    .poolCreate = [](const char *, int32_t, int32_t) { return take(); },
    .poolDestroy = giveBack,
    .sslInit = [](size_t) { return take(); },
    .sslTerm = giveBack,
    .httpInit = [](int32_t, int32_t, size_t) { return take(); },
    .httpTerm = giveBack,
    .createTemplate =
        [](int32_t, const char *agent, int32_t, int32_t) {
            web.agent = std::string(agent) + " libhttp/13.00 (PlayStation 5)";
            return take();
        },
    .deleteTemplate = giveBack,
    .addHeader =
        [](int32_t, const char *name, const char *value, int32_t mode) {
            CHECK(std::string(name) == "User-Agent");
            const int32_t result = step(0);
            if (result == 0) {
                web.agent = mode == 0 ? value : web.agent + ", " + value;
            }
            return result;
        },
    .setSslCallback = [](int32_t, int32_t (*callback)(), void *) { return step(callback()); },
    .setHeaderSize = [](int32_t, size_t) { return step(0); },
    .setAutoRedirect =
        [](int32_t, int32_t follows) {
            const int32_t result = step(0);
            web.followsRedirects = result != 0 || follows != 0;
            return result;
        },
    .setResolveTimeout = [](int32_t, uint32_t) { return 0; },
    .setConnectTimeout = [](int32_t, uint32_t) { return 0; },
    .setSendTimeout = [](int32_t, uint32_t) { return 0; },
    .setReceiveTimeout = [](int32_t, uint32_t) { return 0; },
    .createConnection = [](int32_t, const char *, int32_t) { return take(); },
    .deleteConnection = giveBack,
    .createRequest = [](int32_t, int32_t, const char *, uint64_t) { return take(); },
    .deleteRequest = giveBack,
    .abortRequest =
        [](int32_t request) {
            CHECK_EQUAL(request, 3);
            silence.aborts++;
            return 0;
        },
    .send =
        [](int32_t, const void *, size_t) {
            web.sentAgent = web.agent;
            return step(sendRequest());
        },
    .status =
        [](int32_t, int32_t *status) {
            *status = web.isRedirected && !web.followsRedirects ? 302 : web.status;
            return step(0);
        },
    .read = [](int32_t, void *data, size_t size) { return step(readSome(data, size)); },
};

WebAnswer ask(const Web &with) {
    web = with;
    RunningRequest running;
    const WebAnswer answer = askForVersion(library, "https://example.com/VERSION", running);
    CHECK_EQUAL(web.open, 0);
    return answer;
}

bool openFake(WebLibrary &out) {
    out = library;
    return true;
}

/* The box in the game, a menu of version 1.40.0 and the loader's part. */
class Menu {
  public:
    explicit Menu(const Web &with = {}, UpdateCheck::Open open = openFake, std::chrono::milliseconds patience = 10s,
                  const char *address = "https://example.com/VERSION")
        : check(address, open, patience) {
        web = with;
        silence.isThere = false;
        silence.hearsAbort = true;
        silence.aborts = 0;
        box->isWanted = 1;
    }

    int32_t poll() {
        updates.poll();
        return box->newest;
    }

    int32_t answer() {
        poll();
        return waitForOther(newest::notKnownYet);
    }

    int32_t waitForOther(int32_t version) {
        for (int32_t i = 0; i < 2000 && poll() == version; i++) {
            std::this_thread::sleep_for(1ms);
        }
        return box->newest;
    }

    void waitForThread() {
        for (int32_t i = 0; i < 2000 && check.isRunning(); i++) {
            poll();
            std::this_thread::sleep_for(1ms);
        }
        CHECK(!check.isRunning());
    }

    std::unique_ptr<UpdateBox> box = std::make_unique<UpdateBox>();
    UpdateCheck check;
    Updates updates{Process(1), reinterpret_cast<uint64_t>(box.get()), check, "1.40.0"};
};

} // namespace

TEST(readsVersions) {
    static_assert(versionNumber("1.40.2") == 1'040'002);
    static_assert(versionNumber("1.9.0") < versionNumber("1.10.0"));
    static_assert(versionNumber("1.99.99") < versionNumber("2.0.0"));
    static_assert(versionNumber("1.40.0\r\n") == versionNumber("1.40.0"));
    static_assert(versionNumber("") == 0 && versionNumber("1.40") == 0 && versionNumber("1.40.") == 0);
    static_assert(versionNumber("1.40.0-beta") == 0 && versionNumber("1.40.0 1") == 0 && versionNumber("v1.40.0") == 0);
    static_assert(versionNumber("1.40.0-zh1\n") == versionNumber("1.40.0") && versionNumber("1.40.0-zh") == 0);
    static_assert(versionNumber("1.40.0-zh1x") == 0);
    static_assert(versionNumber("1.4000.0") == 0 && versionNumber("99999999999.0.0") == 0);
    char text[16];
    TextWriter out(text);
    appendVersion(out, 1'040'002);
    CHECK(std::string(text) == "1.40.2");
}

TEST(asksForTheNewestVersion) {
    CHECK_EQUAL(ask({}).version, 1'041'000);
    CHECK(ask({}).problem == nullptr);
    const WebAnswer missing = ask({.text = "404: Not Found", .status = 404});
    CHECK_EQUAL(missing.version, newest::noVersion);
    CHECK_EQUAL(missing.error, 404);
    CHECK_EQUAL(ask({.isRedirected = true}).version, newest::noVersion);
}

TEST(takesNothingButAVersion) {
    for (const std::string &text :
         {std::string(), std::string("\n"), std::string("<html><title>Log in</title>1.41.0</html>"),
          std::string("1.41.0\n<html>"), std::string(" 1.41.0"), std::string("1.41"), std::string("1.41.0.1"),
          std::string("v1.41.0"), std::string("1.41.0-beta"), std::string("-1.41.0"), std::string("1,41,0"),
          std::string("1.41.0\0", 7), std::string("4294967297.0.0"), std::string("0.0.0"), std::string(5000, ' '),
          "1.41.0" + std::string(5000, ' '), "1.41.0" + std::string(58, '\n')}) {
        CHECK_EQUAL(ask({.text = text}).version, newest::noVersion);
    }
    CHECK_EQUAL(ask({.text = "1.41.0 \r\n\n"}).version, 1'041'000);
}

TEST(tellsNothingAboutTheConsole) {
    ask({});
    CHECK(web.sentAgent == "version-check/1.0");
    const int32_t calls = web.calls;
    for (int32_t i = 1; i <= calls; i++) { /* rather nothing at all */
        ask({.failsAt = i});
        CHECK(web.sentAgent.empty() || web.sentAgent == "version-check/1.0");
    }
}

TEST(tellsAServerThatIsAwayFromASilentOne) {
    constexpr auto refused = static_cast<int32_t>(0x8041013d);
    constexpr auto timedOut = static_cast<int32_t>(0x80431068);
    CHECK_EQUAL(ask({.sendingFails = refused}).version, newest::notReached);
    CHECK_EQUAL(ask({.sendingFails = timedOut}).version, newest::noAnswer);
}

TEST(givesEverythingBackWhenTheWebFails) {
    ask({});
    const int32_t calls = web.calls;
    CHECK(calls > 10);
    for (int32_t i = 1; i <= calls; i++) {
        const WebAnswer answer = ask({.failsAt = i});
        CHECK(answer.version == newest::notReached || answer.version == newest::noAnswer);
        CHECK_EQUAL(answer.error, -5);
        CHECK(answer.problem != nullptr);
    }
}

TEST(asksOnlyWhenThePlayerWantsIt) {
    Menu menu;
    menu.box->isWanted = 0;
    menu.poll();
    CHECK(!menu.check.isRunning());
    CHECK_EQUAL(web.calls, 0);
    menu.box->isWanted = 1; /* at once, not only when the menu is loaded */
    CHECK_EQUAL(menu.answer(), 1'041'000);
}

TEST(asksOnceWhenItGotAnAnswer) {
    Menu menu;
    CHECK_EQUAL(menu.answer(), 1'041'000);
    const int32_t calls = web.calls;
    menu.box->isWanted = 0;
    menu.poll();
    menu.box->isWanted = 1;
    menu.poll();
    CHECK(!menu.check.isRunning());
    CHECK_EQUAL(web.calls, calls);
}

TEST(triesAgainWhenItIsSwitchedOnAgain) {
    Menu menu({.status = 500});
    CHECK_EQUAL(menu.answer(), newest::noVersion);
    web = {};
    menu.box->isWanted = 0;
    menu.poll();
    menu.box->isWanted = 1;
    CHECK_EQUAL(menu.waitForOther(newest::noVersion), newest::notKnownYet);
    CHECK_EQUAL(menu.waitForOther(newest::notKnownYet), 1'041'000);
}

TEST(tellsWhichVersionIsTheNewest) {
    const auto told = [](const char *version) { return Menu({.text = version}).answer(); };
    CHECK_EQUAL(told("1.40.1"), 1'040'001);
    CHECK_EQUAL(told("1.40.0"), 1'040'000);
    CHECK_EQUAL(told("1.39.9"), 1'039'009);
    CHECK_EQUAL(told("26.1.0"), 26'001'000);
    CHECK_EQUAL(told("999.999.999"), newest::noVersion); /* a mistake */
}

TEST(saysNothingWhenItWasSwitchedOffMeanwhile) {
    Menu menu;
    silence.isThere = true;
    menu.poll();
    menu.box->isWanted = 0;
    silence.isThere = false;
    menu.waitForThread();
    CHECK_EQUAL(menu.poll(), newest::notKnownYet);
    web = {};
    menu.box->isWanted = 1;
    CHECK_EQUAL(menu.answer(), 1'041'000);
}

TEST(aMenuWithoutAnAddressNeverAsks) {
    Menu menu({}, openFake, 10s, "");
    CHECK_EQUAL(menu.answer(), newest::notAsked);
    CHECK_EQUAL(web.calls, 0);
}

TEST(tellsWhenThereAreNoWebLibraries) {
    Menu menu({}, [](WebLibrary &) { return false; });
    CHECK_EQUAL(menu.answer(), newest::notReached);
}

TEST(tellsTheMenuLaterWhenAWriteFails) {
    Menu menu;
    menu.poll();
    fake::refusesWrites = true;
    menu.waitForThread();
    CHECK_EQUAL(menu.poll(), newest::notKnownYet);
    fake::refusesWrites = false;
    CHECK_EQUAL(menu.poll(), 1'041'000);
}

TEST(aSilentServerIsGivenUp) {
    Menu menu({}, openFake, 30ms);
    silence.isThere = true;
    CHECK_EQUAL(menu.answer(), newest::noAnswer);
    menu.waitForThread();
    CHECK(silence.aborts > 0);
    CHECK_EQUAL(web.open, 0);
}

TEST(aRequestThatCannotBeBrokenOffDoesNotHoldUpTheMenu) {
    Menu menu({}, openFake, 30ms);
    silence.isThere = true;
    silence.hearsAbort = false;
    CHECK_EQUAL(menu.answer(), newest::noAnswer);
    CHECK(menu.check.isRunning());
    menu.box->isWanted = 0;
    menu.poll();
    menu.box->isWanted = 1; /* there is only ever one thread */
    CHECK_EQUAL(menu.poll(), newest::noAnswer);
    silence.isThere = false;
    menu.waitForThread();
    CHECK_EQUAL(menu.poll(), newest::noAnswer); /* too late */
}

TEST(endsItsThreadBeforeTheLoaderEnds) {
    {
        Menu menu;
        silence.isThere = true;
        menu.poll();
        CHECK(menu.check.isRunning());
    }
    CHECK(silence.aborts > 0);
    CHECK_EQUAL(web.open, 0);
}
