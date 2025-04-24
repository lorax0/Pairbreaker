add_executable(pairbreaker_web bindings.cpp)
target_link_libraries(pairbreaker_web PRIVATE pairbreaker::core pairbreaker_warnings)
set_target_properties(pairbreaker_web PROPERTIES
    OUTPUT_NAME pairbreaker
    SUFFIX ".js"
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/site)
target_link_options(pairbreaker_web PRIVATE
    -lembind
    -sMODULARIZE=1
    -sEXPORT_ES6=1
    -sEXPORT_NAME=createPairbreaker
    -sENVIRONMENT=web,worker
    -sALLOW_MEMORY_GROWTH=1
    -sFILESYSTEM=0)

set(PAIRBREAKER_SITE_FILES index.html style.css app.js board.js worker.js favicon.svg)
foreach(file IN LISTS PAIRBREAKER_SITE_FILES)
    add_custom_command(TARGET pairbreaker_web POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
            ${PROJECT_SOURCE_DIR}/web/${file} ${CMAKE_BINARY_DIR}/site/${file})
endforeach()
