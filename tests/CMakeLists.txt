include(FetchContent)

FetchContent_Declare(googletest
    URL https://github.com/google/googletest/releases/download/v1.17.0/googletest-1.17.0.tar.gz
    URL_HASH SHA256=65fab701d9829d38cb77c14acdc431d2108bfdbf8979e40eb8ae567edf10b27c
    DOWNLOAD_EXTRACT_TIMESTAMP ON)
set(gtest_force_shared_crt ON CACHE BOOL "" FORCE)
set(INSTALL_GTEST OFF CACHE BOOL "" FORCE)
set(BUILD_GMOCK OFF CACHE BOOL "" FORCE)
FetchContent_MakeAvailable(googletest)

add_executable(pairbreaker_tests
    ai_test.cpp
    game_test.cpp
    notation_test.cpp
    record_test.cpp
    test_util.hpp)
target_link_libraries(pairbreaker_tests PRIVATE pairbreaker::core pairbreaker_warnings GTest::gtest_main)

include(GoogleTest)
gtest_discover_tests(pairbreaker_tests DISCOVERY_TIMEOUT 30)
