# YBASE_FUZZ: libFuzzer when the compiler has it, else sanitizers only (the targets then replay their seeds)
include(CheckCSourceCompiles)
set(CMAKE_REQUIRED_FLAGS -fsanitize=fuzzer)
check_c_source_compiles("#include <stddef.h>
#include <stdint.h>
int LLVMFuzzerTestOneInput(const uint8_t *d, size_t n) { (void)d; (void)n; return 0; }" YBASE_HAVE_LIBFUZZER)
unset(CMAKE_REQUIRED_FLAGS)
list(APPEND YBASE_COMPILE_OPTIONS -fsanitize=address,undefined -fno-omit-frame-pointer -fno-sanitize-recover=undefined)
if(YBASE_HAVE_LIBFUZZER)
    list(APPEND YBASE_COMPILE_OPTIONS -fsanitize=fuzzer-no-link)
    set(YBASE_FUZZ_LINK -fsanitize=fuzzer,address,undefined)
else()
    set(YBASE_FUZZ_LINK -fsanitize=address,undefined)
endif()
