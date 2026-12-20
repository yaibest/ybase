# Fuzz targets for ybase's code that parses outside input (CLAUDE.md). With a clang that has libFuzzer each is a
# libFuzzer binary; without (Apple clang) each runs the files it is given once (replay.c). tools/fuzz.sh runs them.
# Every ybase library is instrumented in this build (cmake/fuzz.cmake puts the flags in YBASE_COMPILE_OPTIONS).
function(ybase_fuzz name)
    add_executable(${name} ${name}.c ${PROJECT_SOURCE_DIR}/tests/unit/app.c)
    if(NOT YBASE_HAVE_LIBFUZZER)
        target_sources(${name} PRIVATE replay.c)
    endif()
    set_target_properties(${name} PROPERTIES C_STANDARD 99 C_STANDARD_REQUIRED ON)
    target_compile_options(${name} PRIVATE ${YBASE_COMPILE_OPTIONS})
    target_link_options(${name} PRIVATE ${YBASE_FUZZ_LINK})
    target_link_libraries(${name} PRIVATE yos ysyntax ytext ydiagram ymedia ybase yyjson uv_a)
endfunction()
file(GLOB YB_FUZZ RELATIVE ${CMAKE_CURRENT_SOURCE_DIR} CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/fuzz_*.c)
foreach(f ${YB_FUZZ})
    string(REPLACE ".c" "" t ${f})
    ybase_fuzz(${t})
endforeach()
