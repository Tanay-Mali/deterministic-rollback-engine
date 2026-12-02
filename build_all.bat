set "GPP=C:\mingw64\bin\g++.exe"
if not exist "%GPP%" (
    echo New compiler not found at C:\mingw64\bin
    pause
    exit /b 1
)

if not exist build mkdir build

"%GPP%" --version

"%GPP%" -std=c++17 -Wall -Wextra -fno-lto -Iinclude ^
    src\Entity.cpp src\GameStateSnapshot.cpp src\MoveCommand.cpp ^
    src\AttackCommand.cpp src\StateBuffer.cpp src\StateDesyncException.cpp ^
    src\CommandFactory.cpp src\NoOpCommand.cpp src\RollbackManager.cpp ^
    src\SimulationEngine.cpp src\engine_test.cpp -o build\engine_test.exe
if errorlevel 1 (
    echo BUILD FAILED: engine_test.exe
) else (
    echo BUILD OK: engine_test.exe
)

"%GPP%" -std=c++17 -Wall -Wextra -fno-lto -Iinclude -D_WIN32_WINNT=0x0A00 ^
    src\Entity.cpp src\GameStateSnapshot.cpp src\MoveCommand.cpp ^
    src\AttackCommand.cpp src\NoOpCommand.cpp src\CommandFactory.cpp ^
    src\server_main.cpp -o build\server.exe -pthread -lws2_32 -lwsock32
if errorlevel 1 (
    echo BUILD FAILED: server.exe
) else (
    echo BUILD OK: server.exe
)

"%GPP%" -std=c++17 -Wall -Wextra -fno-lto -Iinclude -D_WIN32_WINNT=0x0A00 ^
    src\Entity.cpp src\GameStateSnapshot.cpp src\MoveCommand.cpp ^
    src\AttackCommand.cpp src\NoOpCommand.cpp src\StateBuffer.cpp ^
    src\StateDesyncException.cpp src\CommandFactory.cpp src\RollbackManager.cpp ^
    src\SimulationEngine.cpp src\client_main.cpp ^
    -o build\client.exe -pthread -lws2_32 -lwsock32
if errorlevel 1 (
    echo BUILD FAILED: client.exe
) else (
    echo BUILD OK: client.exe
)

pause
