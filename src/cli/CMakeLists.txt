add_executable(pairbreaker main.cpp terminal.cpp)
target_link_libraries(pairbreaker PRIVATE pairbreaker::core pairbreaker_warnings)
target_compile_definitions(pairbreaker PRIVATE PAIRBREAKER_VERSION="${PROJECT_VERSION}")

include(GNUInstallDirs)
install(TARGETS pairbreaker RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
