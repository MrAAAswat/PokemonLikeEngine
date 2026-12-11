cmake_minimum_required(VERSION 3.16)
project(PokemonRIPOFF)

set(CMAKE_POLICY_VERSION_MINIMUM 3.5)
set(CMAKE_CXX_STANDARD 17)

# build/compile_commands.json, for clangd and other editor tooling.
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

cmake_policy(SET CMP0135 NEW)

include(FetchContent)
set(FETCHCONTENT_QUIET FALSE)

# PTSD is vendored and modified in this repo: use the local folder and never
# download the upstream release over it.
set(FETCHCONTENT_SOURCE_DIR_PTSD ${CMAKE_CURRENT_SOURCE_DIR}/PTSD CACHE PATH "Local modified PTSD" FORCE)

FetchContent_Declare(
    ptsd

    URL         https://github.com/ntut-open-source-club/practical-tools-for-simple-design/archive/refs/tags/v0.2.zip

    # Or alternatively if you want to use a specific git commit instead of a release:
    # GIT_REPOSITORY  https://github.com/ntut-open-source-club/practical-tools-for-simple-design.git
    # GIT_TAG         <git_tag>

    SOURCE_DIR  ${CMAKE_CURRENT_SOURCE_DIR}/PTSD
)

FetchContent_MakeAvailable(ptsd)

FetchContent_Declare(json
  URL https://github.com/nlohmann/json/releases/download/v3.11.2/json.tar.xz
)
FetchContent_MakeAvailable(json)

include(files.cmake)
set(SRC_DIR ${CMAKE_SOURCE_DIR}/src)
set(INCLUDE_DIR ${CMAKE_SOURCE_DIR}/include)
list(TRANSFORM SRC_FILES PREPEND ${SRC_DIR}/)
list(TRANSFORM INCLUDE_FILES PREPEND ${INCLUDE_DIR}/)

# Game code is built once as a library, linked by the game and by the tests.
add_library(PokemonGame STATIC
    ${SRC_FILES}
    ${INCLUDE_FILES}
)

if(MSVC)
    target_compile_options(PokemonGame PRIVATE /W4)
else()
    target_compile_options(PokemonGame PRIVATE -Wall -Wextra -pedantic)
endif()

if(CMAKE_BUILD_TYPE STREQUAL "Debug")
    target_compile_definitions(PokemonGame PUBLIC RESOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}/Resources")
else()
    message(FATAL_ERROR "relative RESOURCE_DIR is WIP, Please use `-DCMAKE_BUILD_TYPE=Debug` build for now.")
    # target_compile_definitions(PokemonGame PUBLIC RESOURCE_DIR="${CMAKE_INSTALL_PREFIX}/Resources")
endif()

target_include_directories(PokemonGame SYSTEM PUBLIC ${DEPENDENCY_INCLUDE_DIRS})
target_include_directories(PokemonGame PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/PTSD/include)
target_include_directories(PokemonGame PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)

target_link_libraries(PokemonGame PUBLIC
    PTSD
    nlohmann_json::nlohmann_json
)

add_executable(${PROJECT_NAME}
    ${SRC_DIR}/main.cpp
)

if(MSVC)
    target_compile_options(${PROJECT_NAME} PRIVATE /W4)
else()
    target_compile_options(${PROJECT_NAME} PRIVATE -Wall -Wextra -pedantic)
endif()

target_link_libraries(${PROJECT_NAME}
    SDL2::SDL2main
    PokemonGame
)

# ---- Tests ---------------------------------------------------------------
# Headless tests of the game logic (no window). See tests/CMakeLists.txt.
option(POKEMON_BUILD_TESTS "Build the game-logic tests" ON)
if(POKEMON_BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()
