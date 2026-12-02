# Deterministic Rollback & State Rewind Engine

This C++17 OOP project demonstrates client-side prediction in a small deterministic simulation.
An authoritative server delays its tick commands to model network latency.
A prediction client reconciles its local state with those commands using rollback and replay.

## Architecture

```text
Browser UI --input--> Authoritative Server
                           |
                           | delayed tick packets
                           v
                    Prediction Client
                           |
                           +-- predicts, verifies, rolls back, and replays
```

## OOP Concepts Demonstrated

- **Abstraction:** `ICommand` defines a common interface for simulation actions.
- **Encapsulation:** `Entity` keeps its state private and exposes controlled operations.
- **Inheritance:** `MoveCommand`, `AttackCommand`, and `NoOpCommand` derive from `ICommand`.
- **Polymorphism:** `SimulationEngine` and the server execute concrete actions through `ICommand` pointers.
- **Composition/Aggregation:** `SimulationEngine` contains a `StateBuffer` and `RollbackManager`; `StateBuffer` aggregates shared snapshot nodes.
- **Memory Management:** `StateBuffer` uses `std::shared_ptr<GameStateSnapshot>` to share snapshot ownership.
- **Custom Exceptions:** `StateDesyncException` carries the tick and command labels for a detected mismatch.

## Requirements

- Windows
- MinGW-w64 GCC 13 or newer, built with POSIX threads and UCRT (for example, the build from [winlibs.com](https://winlibs.com/)), installed at `C:\mingw64`.
- The old MinGW GCC 6.3.0 does **not** work; it does not provide `std::thread`.

## Build

Run `build_all.bat` from the project root. It builds the standalone engine demo, authoritative server, and prediction client in `build\`.

## Run

1. Run `run_server.bat`.
2. Run `run_client.bat`.
3. Open [http://localhost:8080/live.html](http://localhost:8080/live.html) in a browser.

Press `Q` to stop the prediction client. Press `Ctrl+C` to stop the server.

## Controls

- `W`, `A`, `S`, `D` — move
- `SPACE` — attack

## Offline Preview

Open [http://localhost:8080/index.html](http://localhost:8080/index.html) while the server is running to use the standalone offline simulation preview.

## Standalone Demo

Run `build\engine_test.exe` for the console rollback simulation demo.

## Project Structure

```text
RollbackEngine/
├── include/                 # C++ headers, including cpp-httplib
├── src/                     # C++ implementations and executable entry points
├── web/                     # Live UI and offline preview
├── legacy/                  # Original turn-based version (not built)
├── build/                   # Generated executables and build output
├── CMakeLists.txt
├── build_all.bat
├── run_server.bat
├── run_client.bat
├── LICENSE
├── THIRD_PARTY_NOTICES.md
└── README.md
```

## Known Limitations

- The provided server and launch scripts target Windows.
- The server and prediction client use a fixed 500 ms tick and 1500 ms artificial latency; these constants are at the top of `src/server_main.cpp` and `src/client_main.cpp`.
- Windows Smart App Control may block unsigned `.exe` files.

This project is for academic use.
