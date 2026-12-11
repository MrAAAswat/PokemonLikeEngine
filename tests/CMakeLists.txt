# Headless game-logic tests (googletest, fetched by PTSD).
#   cmake --build build --target PokemonTests
#   ctest --test-dir build/tests --output-on-failure
# Test sources are listed in TEST_FILES in files.cmake.

list(TRANSFORM TEST_FILES PREPEND ${CMAKE_CURRENT_SOURCE_DIR}/)
add_executable(PokemonTests ${TEST_FILES})
target_link_libraries(PokemonTests PRIVATE PokemonGame GTest::gtest_main)

if(MSVC)
    target_compile_options(PokemonTests PRIVATE /W4)
else()
    target_compile_options(PokemonTests PRIVATE -Wall -Wextra -pedantic)
endif()

if(MINGW)
    # Link the MinGW runtime statically, so the tests don't pick up whichever
    # libstdc++/winpthread DLL comes first on PATH (Git Bash ships older ones
    # that stop the executable from starting).
    target_link_options(PokemonTests PRIVATE -static)
endif()

include(GoogleTest)
# PRE_TEST: list the tests when ctest runs, not at build time.
gtest_discover_tests(PokemonTests DISCOVERY_MODE PRE_TEST)
