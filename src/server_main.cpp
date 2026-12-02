#include "CommandFactory.h"
#include "Entity.h"
#include "GameStateSnapshot.h"
#include "NoOpCommand.h"

#include <chrono>
#include <deque>
#include <iostream>
#include <memory>
#include <mutex>
#include <sstream>
#include <string>
#include <thread>
#include <vector>

#include "httplib.h"

const int TICK_MS = 500;
const int LATENCY_MS = 1500;
const int PORT = 8080;

struct DelayedPacket {
    int tick;
    std::string label;
    long long deliverAtMs;
};

static std::mutex stateMutex;
static GameStateSnapshot authoritativeState(
    0,
    std::vector<Entity>{Entity("Player1", 0.0f, 0.0f, 100)});

static std::string heldLabel = "idle";
static std::string pendingOneShot;
static int serverTick = 0;
static bool running = false;
static std::deque<DelayedPacket> delayedPackets;
static std::string lastLabel = "idle";

/**
 * Returns monotonic milliseconds for packet delivery scheduling.
 */
static long long nowMilliseconds() {
    return std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::steady_clock::now().time_since_epoch()).count();
}

/**
 * Rebuilds the initial authoritative state so a client can start in sync.
 */
static void resetState() {
    authoritativeState = GameStateSnapshot(
        0,
        std::vector<Entity>{Entity("Player1", 0.0f, 0.0f, 100)});
    authoritativeState.setPredicted(false);
    authoritativeState.setLastCommandLabel("start");
    heldLabel = "idle";
    pendingOneShot.clear();
    serverTick = 0;
    delayedPackets.clear();
    lastLabel = "idle";
}

/**
 * Advances the authoritative simulation and queues its delayed packet.
 */
static void runServerTick() {
    std::lock_guard<std::mutex> lock(stateMutex);
    if (!running) {
        return;
    }

    const std::string label =
        pendingOneShot.empty() ? heldLabel : pendingOneShot;
    pendingOneShot.clear();

    std::shared_ptr<ICommand> command = parseCommand(label);
    if (command == nullptr) {
        command = std::make_shared<NoOpCommand>();
    }

    const GameStateSnapshot copiedState(authoritativeState);
    GameStateSnapshot nextState(
        serverTick + 1,
        copiedState.getEntities());
    command->execute(nextState);
    nextState.setPredicted(false);
    nextState.setLastCommandLabel(label);
    authoritativeState = nextState;

    ++serverTick;
    lastLabel = label;
    delayedPackets.push_back(
        {serverTick, label, nowMilliseconds() + LATENCY_MS});

    const Entity& entity = authoritativeState.getEntities()[0];
    std::cout << "[SERVER] tick " << serverTick << ": " << label
              << " -> (" << entity.getX() << "," << entity.getY()
              << ") HP:" << entity.getHealth() << "\n";
}

/**
 * Runs the fixed-rate authoritative clock on its own thread.
 */
static void tickLoop() {
    while (true) {
        std::this_thread::sleep_for(std::chrono::milliseconds(TICK_MS));
        runServerTick();
    }
}

/**
 * Adds the required CORS header to every HTTP response.
 */
static httplib::Server::HandlerResponse addCorsHeader(
    const httplib::Request&,
    httplib::Response& response) {
    response.set_header("Access-Control-Allow-Origin", "*");
    response.set_header("Access-Control-Allow-Methods", "GET, POST, OPTIONS");
    response.set_header("Access-Control-Allow-Headers", "Content-Type");
    return httplib::Server::HandlerResponse::Unhandled;
}

/**
 * Escapes a label for the small hand-built JSON response.
 */
static std::string jsonEscape(const std::string& value) {
    std::string escaped;
    for (const char character : value) {
        if (character == '\\' || character == '"') {
            escaped += '\\';
        }
        escaped += character;
    }
    return escaped;
}

/**
 * Starts the authoritative HTTP server and its delayed tick clock.
 */
int main() {
    httplib::Server server;
    std::thread clockThread(tickLoop);
    clockThread.detach();

    server.set_pre_routing_handler(addCorsHeader);
    server.set_mount_point("/", "web");

    server.Get("/", [](const httplib::Request&, httplib::Response& response) {
        response.set_redirect("/live.html", 302);
    });

    const auto startHandler = [](const httplib::Request&, httplib::Response& response) {
        std::lock_guard<std::mutex> lock(stateMutex);
        resetState();
        running = true;
        std::cout << "[SERVER] started\n";
        response.set_content("ok", "text/plain");
    };
    server.Get("/start", startHandler);
    server.Post("/start", startHandler);

    server.Post("/input", [](const httplib::Request& request, httplib::Response& response) {
        const std::string label = request.body;
        if (parseCommand(label) == nullptr) {
            response.status = 400;
            response.set_content("invalid", "text/plain");
            return;
        }

        std::lock_guard<std::mutex> lock(stateMutex);
        if (label.rfind("attack", 0) == 0) {
            pendingOneShot = label;
        } else {
            heldLabel = label;
        }
        std::cout << "[SERVER] input " << label << "\n";
        response.set_content("ok", "text/plain");
    });

    server.Get("/state", [](const httplib::Request&, httplib::Response& response) {
        std::lock_guard<std::mutex> lock(stateMutex);
        const Entity& entity = authoritativeState.getEntities()[0];
        std::ostringstream body;
        body << "{\"tick\":" << serverTick
             << ",\"x\":" << entity.getX()
             << ",\"y\":" << entity.getY()
             << ",\"hp\":" << entity.getHealth()
             << ",\"label\":\"" << jsonEscape(lastLabel)
             << "\",\"running\":" << (running ? "true" : "false") << "}";
        response.set_content(body.str(), "application/json");
    });

    server.Get("/packets", [](const httplib::Request& request, httplib::Response& response) {
        int afterTick = 0;
        if (request.has_param("after")) {
            try {
                afterTick = std::stoi(request.get_param_value("after"));
            } catch (const std::exception&) {
                response.status = 400;
                response.set_content("invalid after", "text/plain");
                return;
            }
        }

        const long long currentMs = nowMilliseconds();
        std::lock_guard<std::mutex> lock(stateMutex);
        response.set_header("X-Server-Tick", std::to_string(serverTick));
        while (!delayedPackets.empty()
            && delayedPackets.front().deliverAtMs < currentMs - 60000) {
            delayedPackets.pop_front();
        }

        std::ostringstream body;
        for (const DelayedPacket& packet : delayedPackets) {
            if (packet.tick > afterTick && packet.deliverAtMs <= currentMs) {
                body << packet.tick << " " << packet.label << "\n";
            }
        }
        response.set_content(body.str(), "text/plain");
    });

    std::cout << "Open the game at: http://localhost:" << PORT << "/live.html\n";
    std::cout << "Offline preview (no server link): http://localhost:"
              << PORT << "/index.html\n";
    server.listen("0.0.0.0", PORT);
    return 0;
}
