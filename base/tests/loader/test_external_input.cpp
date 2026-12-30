#include "check.hpp"
#include "http_client.hpp"

#include "ol/input.hpp"
#include "ol_loader/external_input.hpp"

#include <memory>
#include <vector>

using namespace ol;
using namespace ol::loader;
using namespace std::chrono_literals;

namespace {

/* The box in the game, and every change of the buttons in it. */
class Game {
  public:
    explicit Game(std::chrono::milliseconds patience = ExternalInput::usualPatience) {
        box->isAllowed = 1;
        input = std::make_unique<ExternalInput>(Process(1), reinterpret_cast<uint64_t>(box.get()), 0, patience);
        poll();
    }

    void poll() {
        input->poll();
        if (seen.empty() || seen.back() != box->state.buttons) {
            seen.push_back(box->state.buttons);
        }
    }

    void pollFor(std::chrono::milliseconds time) {
        const auto end = std::chrono::steady_clock::now() + time;
        while (std::chrono::steady_clock::now() < end) {
            poll();
            usleep(2000);
        }
    }

    std::unique_ptr<ExternalPadBox> box = std::make_unique<ExternalPadBox>();
    std::unique_ptr<ExternalInput> input;
    std::vector<uint32_t> seen;
};

} // namespace

TEST(readsAWholeController) {
    const auto pad = parsePad(R"({"buttons": "cross up l3", "leftX": -1, "leftY": 1, "rightX": 0.5, "r2": 0.5})");
    CHECK(pad.has_value());
    CHECK_EQUAL(pad->buttons, buttons::cross | buttons::padUp | buttons::l3 | buttons::r2);
    CHECK_EQUAL(static_cast<int32_t>(pad->leftX), 0);
    CHECK_EQUAL(static_cast<int32_t>(pad->leftY), 255);
    CHECK_EQUAL(static_cast<int32_t>(pad->rightX), 192);
    CHECK_EQUAL(static_cast<int32_t>(pad->rightY), 128);
    CHECK_EQUAL(static_cast<int32_t>(pad->r2), 128);
    CHECK_EQUAL(static_cast<int32_t>(parsePad(R"({"buttons": "l2"})")->l2), 255);
    CHECK_EQUAL(parsePad("{}")->buttons, 0U);
}

TEST(refusesAControllerThatIsNotRight) {
    CHECK(!parsePad("GET / HTTP/1.1"));
    CHECK(!parsePad(R"({"buttons": "crss"})"));
    CHECK(!parsePad(R"({"buttons": 4})"));
    CHECK(!parsePad(R"({"leftX": 1.5})"));
    CHECK(!parsePad(R"({"l2": -0.5})"));
    CHECK(!parsePad(R"({"jump": true})"));
}

TEST(theExternalInputIsClosedUntilThePlayerAllowsIt) {
    Game game;
    CHECK(game.input->port() != 0);
    const HttpClient program(game.input->port());
    program.send("{\"buttons\": \"cross\"}\n");
    game.pollFor(20ms);
    CHECK(game.box->state.isConnected);
    game.box->isAllowed = 0;
    game.poll();
    CHECK_EQUAL(game.input->port(), 0);
    CHECK(!game.box->state.isConnected);
    CHECK_EQUAL(game.box->state.buttons, 0U);
}

TEST(aButtonStaysDownWhileItIsSent) {
    Game game(80ms);
    const HttpClient program(game.input->port());
    for (int32_t i = 0; i < 8; i++) {
        program.send("{\"buttons\": \"l1 r1\", \"leftY\": -1}\n");
        game.pollFor(30ms);
    }
    CHECK_EQUAL(game.box->state.buttons, buttons::l1 | buttons::r1);
    CHECK_EQUAL(static_cast<int32_t>(game.box->state.leftY), 0);
    CHECK_EQUAL(game.seen.size(), 2U); /* nothing, then both all the time */
    game.pollFor(200ms);
    CHECK(!game.box->state.isConnected); /* it said nothing any more */
}

TEST(noQuickPressIsLost) {
    Game game;
    {
        const HttpClient program(game.input->port());
        program.send("{\"buttons\": \"cross\"}\n{}\n{\"buttons\": \"cross\"}\n{\"buttons\": \"cross square\"}\n");
    } /* gone at once */
    game.pollFor(400ms);
    CHECK(game.seen ==
          std::vector<uint32_t>({0, buttons::cross, 0, buttons::cross, buttons::cross | buttons::square, 0}));
    CHECK(!game.box->state.isConnected);
}

TEST(aWebPageIsNoController) {
    Game game;
    HttpClient page(game.input->port());
    page.send("POST / HTTP/1.1\r\nContent-Length: 21\r\n\r\n{\"buttons\": \"cross\"}\n");
    CHECK(page.received(game).find("\"ok\":false") != std::string::npos);
    CHECK(page.isOver());
    CHECK(game.seen == std::vector<uint32_t>({0}));
}

TEST(aNewProgramTakesOver) {
    Game game;
    const HttpClient first(game.input->port());
    first.send("{\"buttons\": \"cross\"}\n");
    game.pollFor(20ms);
    const HttpClient second(game.input->port());
    second.send("{\"buttons\": \"circle\"}\n");
    game.pollFor(200ms);
    CHECK_EQUAL(game.box->state.buttons, buttons::circle);
}
