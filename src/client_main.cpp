#include "Packet.h"
#include "SimulationEngine.h"
#include "httplib.h"

#include <chrono>
#include <conio.h>
#include <iostream>
#include <sstream>
#include <string>
#include <thread>

const char* SERVER_HOST = "127.0.0.1";
const int SERVER_PORT = 8080;
const int TICK_MS = 500;

/*
 * This prediction client owns no input controls. It advances a local
 * SimulationEngine, polls delayed authoritative packets from the server, and
 * lets the engine visibly confirm predictions or perform rollbacks.
 */

/**
 * Waits until the authoritative server accepts the start request.
 */
static void waitForServer(httplib::Client& client) {
    while (true) {
        const httplib::Result response = client.Post("/start");
        if (response && response->status >= 200 && response->status < 300) {
            std::cout << "Server connected.\n";
            return;
        }

        std::cout << "Waiting for server...\n";
        std::this_thread::sleep_for(std::chrono::seconds(1));
    }
}

/**
 * Applies every newly received packet line to the local prediction engine.
 */
static void processPackets(
    const std::string& body,
    int& lastPacketTick,
    int& clientTick,
    SimulationEngine& engine) {
    std::istringstream lines(body);
    std::string line;
    while (std::getline(lines, line)) {
        std::istringstream packetLine(line);
        int tick = 0;
        std::string label;
        if (!(packetLine >> tick >> label) || tick <= lastPacketTick) {
            continue;
        }

        const Packet packet{tick, label};
        if (packet.tick > clientTick) {
            while (clientTick < packet.tick) {
                clientTick = engine.tick();
            }
            std::cout << "[sync] client was behind: caught up to tick "
                      << clientTick << "\n";
        }
        engine.receivePacket(packet);
        lastPacketTick = tick;
    }
}

/**
 * Runs the fixed-deadline prediction and authoritative-packet polling loop.
 */
int main() {
    std::cout << "Prediction Client - press Q to quit\n";
    std::cout << "The client predicts locally and polls delayed server packets.\n";

    httplib::Client client(SERVER_HOST, SERVER_PORT);
    client.set_connection_timeout(0, 300000);
    client.set_read_timeout(0, 300000);
    waitForServer(client);

    SimulationEngine engine;
    int lastPacketTick = 0;
    bool running = true;
    const std::chrono::milliseconds tickDuration(TICK_MS);
    std::chrono::steady_clock::time_point deadline =
        std::chrono::steady_clock::now();

    while (running) {
        deadline += tickDuration;
        std::this_thread::sleep_until(deadline);

        int currentTick = engine.tick();

        const std::string path =
            "/packets?after=" + std::to_string(lastPacketTick);
        const httplib::Result response = client.Get(path);
        if (response && response->status >= 200 && response->status < 300) {
            int serverTick = -1;
            const std::string serverTickHeader =
                response->get_header_value("X-Server-Tick");
            if (!serverTickHeader.empty()) {
                try {
                    std::size_t parsedCharacters = 0;
                    const int parsedTick = std::stoi(
                        serverTickHeader,
                        &parsedCharacters);
                    if (parsedCharacters == serverTickHeader.size()) {
                        serverTick = parsedTick;
                    }
                } catch (const std::exception&) {
                    serverTick = -1;
                }
            }
            if (serverTick > currentTick) {
                const int ticksBehind = serverTick - currentTick;
                const int maximumCatchUp = 20;
                int catchUpCount = 0;
                while (currentTick < serverTick
                    && catchUpCount < maximumCatchUp) {
                    currentTick = engine.tick();
                    ++catchUpCount;
                }
                if (catchUpCount > 1) {
                    std::cout << "[sync] client was " << ticksBehind
                              << " tick(s) behind the server; caught up to tick "
                              << currentTick << "\n";
                }
            }
            processPackets(response->body, lastPacketTick, currentTick, engine);
        } else {
            std::cout << "Server unreachable\n";
        }

        std::cout << "Client tick " << currentTick << ":\n"
                  << engine.getDisplayChain() << "\n\n";

        if (_kbhit()) {
            const int key = _getch();
            if (key == 'q' || key == 'Q') {
                running = false;
            }
        }

        const std::chrono::steady_clock::time_point now =
            std::chrono::steady_clock::now();
        if (now > deadline) {
            deadline = now + tickDuration;
        }
    }

    std::cout << ">>> Client stopped.\n"
              << engine.getFinalSummary() << "\n";
    return 0;
}
