cmake_minimum_required(VERSION 3.10)

project(RollbackEngine CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

include_directories(include)

if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    add_compile_options(-Wall -Wextra)
endif()

add_executable(rollback_engine
    src/Entity.cpp
    src/GameStateSnapshot.cpp
    src/MoveCommand.cpp
    src/AttackCommand.cpp
    src/StateBuffer.cpp
    src/StateDesyncException.cpp
    src/CommandFactory.cpp
    src/RollbackManager.cpp
    src/SimulationEngine.cpp
    src/main.cpp
)