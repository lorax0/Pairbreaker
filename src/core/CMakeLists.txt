add_library(pairbreaker_core
    ai.cpp
    board.cpp
    game.cpp
    notation.cpp
    record.cpp)
add_library(pairbreaker::core ALIAS pairbreaker_core)

target_include_directories(pairbreaker_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_compile_features(pairbreaker_core PUBLIC cxx_std_23)
target_link_libraries(pairbreaker_core PRIVATE pairbreaker_warnings)
