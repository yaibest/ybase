# ybase (https://github.com/yaibest/ybase): the headless base of ycode and YRemote, C99, no UI library.
#
# In an application: add_subdirectory(third_party/ybase) after making these targets (the application vendors them,
# ybase does not):
#   uv_a     libuv 1.53.0 with patches/libuv-1.53.0-ycode.patch (os/proc_win.c needs uv_win_spawn_job)
#   yyjson   yyjson 0.13.0
# and, for ymedia, YBASE_XZ (a target: XZ Embedded's decoder), YBASE_WUFFS_INCLUDE (the folder of wuffs-v0.4.c),
# YBASE_WUFFS_LINK (what defines Wuffs: ycode's libghostty-vt.a), YBASE_STB_INCLUDE (the folder of stb_image_write.h).
# Without them ymedia is not built. YBASE_COMPILE_OPTIONS / YBASE_LINK_OPTIONS go on every ybase target (sanitizers,
# fuzzing instrumentation). Every program defines YB_APP (base/app.h).
#
# Alone (its own development and CI): tools/fetch-deps.sh puts the pinned dependencies (deps.lock) in build/deps,
# then cmake -S . -B build -DCMAKE_BUILD_TYPE=Debug -DYBASE_ASAN=ON && cmake --build build -j8 && build/ybase_unit
cmake_minimum_required(VERSION 3.16)
project(ybase C)
if(APPLE)
    enable_language(OBJC)
endif()
set(YBASE_TOP OFF)
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    set(YBASE_TOP ON)
endif()
if(YBASE_TOP)
    option(YBASE_ASAN "Build with AddressSanitizer and UBSan" OFF)
    option(YBASE_FUZZ "Build the fuzz targets (tools/fuzz.sh)" OFF)
    include(cmake/deps.cmake)
    if(YBASE_FUZZ)
        include(cmake/fuzz.cmake)
    elseif(YBASE_ASAN)
        list(APPEND YBASE_COMPILE_OPTIONS -fsanitize=address,undefined -fno-omit-frame-pointer)
        list(APPEND YBASE_LINK_OPTIONS -fsanitize=address,undefined)
    endif()
endif()
if(MSVC)
    add_compile_options(/utf-8)
endif()
foreach(t uv_a yyjson)
    if(NOT TARGET ${t})
        message(FATAL_ERROR "ybase: make a target ${t} first (see the top of ybase/CMakeLists.txt)")
    endif()
endforeach()

set(S ${CMAKE_CURRENT_SOURCE_DIR}/src)
function(ybase_lib name)
    add_library(${name} STATIC ${ARGN})
    set_target_properties(${name} PROPERTIES C_STANDARD 99 C_STANDARD_REQUIRED ON)
    target_include_directories(${name} PUBLIC ${S})
    if(YBASE_COMPILE_OPTIONS)
        target_compile_options(${name} PRIVATE ${YBASE_COMPILE_OPTIONS})
    endif()
endfunction()

# base: only libc (and libuv's once and threads in util.c)
file(GLOB YB_BASE CONFIGURE_DEPENDS ${S}/base/*.c)
ybase_lib(ybase ${YB_BASE})
target_link_libraries(ybase PUBLIC uv_a)
if(NOT MSVC)
    target_link_libraries(ybase PUBLIC m)
endif()

# text, syntax, diagram: pure (no threads, no files)
file(GLOB YB_TEXT CONFIGURE_DEPENDS ${S}/text/*.c)
ybase_lib(ytext ${YB_TEXT})
target_link_libraries(ytext PUBLIC ybase)
file(GLOB YB_SYNTAX CONFIGURE_DEPENDS ${S}/syntax/*.c)
ybase_lib(ysyntax ${YB_SYNTAX})
target_link_libraries(ysyntax PUBLIC ytext ybase yyjson)
file(GLOB YB_DIAGRAM CONFIGURE_DEPENDS ${S}/diagram/*.c)
ybase_lib(ydiagram ${YB_DIAGRAM})
target_link_libraries(ydiagram PUBLIC ybase)

# media: pictures (Wuffs), PNG writing (stb_image_write), .xz (XZ Embedded)
if(YBASE_XZ AND YBASE_WUFFS_INCLUDE AND YBASE_STB_INCLUDE)
    ybase_lib(ymedia ${S}/media/image.c ${S}/media/pngwrite.c ${S}/media/unxz.c)
    target_include_directories(ymedia PRIVATE ${YBASE_WUFFS_INCLUDE} ${YBASE_STB_INCLUDE})
    target_link_libraries(ymedia PUBLIC ybase ${YBASE_XZ} ${YBASE_WUFFS_LINK})
endif()

# a phone (Android, iOS) builds only yos_files: the phone apps' library uses the file system and no more
set(YBASE_PHONE OFF)
if(CMAKE_SYSTEM_NAME MATCHES "Android|iOS")
    set(YBASE_PHONE ON)
endif()
# yos_files: os/fs.c alone, the one way to the disk (atomic writes, Windows' paths), which even a phone's library needs
ybase_lib(yos_files ${S}/os/fs.c)
target_link_libraries(yos_files PUBLIC ybase uv_a)

# os: what differs per platform. yos is what a program with no window needs (commands, PTYs, the login shell's
# environment, files, the network, the scheduler, the trash, a resident process); yos_desktop the window's side (waking
# the UI thread, the system's fonts, mapped files, the locale, notifications, starting at login, the menu bar).
set(YB_OS ${S}/os/sched.c ${S}/os/net.c ${S}/os/ws.c ${S}/os/machine.c ${S}/os/env.c ${S}/os/proc.c ${S}/os/trash_test.c ${S}/os/http.c ${S}/os/http_curl.c ${S}/os/memzone.c)
set(YB_OS_DESKTOP ${S}/os/sysfont_lang.c)
if(WIN32)
    list(APPEND YB_OS ${S}/os/win32.c ${S}/os/volumes_win.c ${S}/os/http_win.c ${S}/os/wss_win.c ${S}/os/proc_win.c ${S}/os/pty_win.c
         ${S}/os/trash_win.c ${S}/os/daemon_win.c ${S}/os/selfupdate_win.c ${S}/os/perms_other.c ${S}/os/copy_win.c ${S}/os/memzone_win.c)
    list(APPEND YB_OS_DESKTOP ${S}/os/wake_win.c ${S}/os/sysfont_win.c ${S}/os/filemap_win.c ${S}/os/locale_win.c ${S}/os/notify_other.c
         ${S}/os/autostart_win.c ${S}/os/menubar_other.c)
elseif(APPLE)
    list(APPEND YB_OS ${S}/os/proc_posix.c ${S}/os/volumes_posix.c ${S}/os/pty_posix.c ${S}/os/trash_mac.m ${S}/os/http_mac.m ${S}/os/wss_mac.m
         ${S}/os/daemon_posix.c ${S}/os/selfupdate_posix.c ${S}/os/perms_mac.c ${S}/os/copy_posix.c ${S}/os/memzone_posix.c)
    list(APPEND YB_OS_DESKTOP ${S}/os/wake_mac.m ${S}/os/sysfont_mac.c ${S}/os/filemap_posix.c ${S}/os/locale_mac.c ${S}/os/notify_mac.m
         ${S}/os/autostart_posix.c ${S}/os/menubar_mac.m)
    set_source_files_properties(${S}/os/http_mac.m ${S}/os/wss_mac.m ${S}/os/menubar_mac.m PROPERTIES COMPILE_FLAGS "-fobjc-arc")
elseif(NOT YBASE_PHONE)
    list(APPEND YB_OS ${S}/os/proc_posix.c ${S}/os/volumes_posix.c ${S}/os/pty_posix.c ${S}/os/trash_posix.c ${S}/os/daemon_posix.c
         ${S}/os/selfupdate_posix.c ${S}/os/perms_other.c ${S}/os/copy_posix.c ${S}/os/memzone_posix.c)
    option(YBASE_X11 "Wake the UI thread through X11 (else wake_other.c)" ON)
    if(YBASE_X11)
        list(APPEND YB_OS_DESKTOP ${S}/os/wake_x11.c)
    else()
        list(APPEND YB_OS_DESKTOP ${S}/os/wake_other.c)
    endif()
    list(APPEND YB_OS_DESKTOP ${S}/os/sysfont_fc.c ${S}/os/filemap_posix.c ${S}/os/locale_posix.c ${S}/os/notify_other.c
         ${S}/os/autostart_posix.c ${S}/os/menubar_other.c)
endif()
if(YBASE_PHONE)
    return()   # (no yos, no yos_desktop, no tests)
endif()
ybase_lib(yos ${YB_OS})
target_link_libraries(yos PUBLIC yos_files ybase uv_a)
ybase_lib(yos_desktop ${YB_OS_DESKTOP})
target_link_libraries(yos_desktop PUBLIC yos)
if(APPLE)
    target_link_libraries(yos PUBLIC "-framework Foundation" "-framework Security" "-framework ApplicationServices" "-framework CoreServices")
    target_link_libraries(yos_desktop PUBLIC "-framework Cocoa" "-framework CoreText" "-framework UserNotifications")
elseif(WIN32)
    target_link_libraries(yos PUBLIC shell32 user32 advapi32 winhttp crypt32 ole32 uuid)
    target_link_libraries(yos_desktop PUBLIC gdi32)
else()
    target_link_libraries(yos PUBLIC util pthread dl)
    if(YBASE_X11)
        find_package(X11 REQUIRED)
        target_link_libraries(yos_desktop PUBLIC X11::X11)
    endif()
endif()
if(YBASE_LINK_OPTIONS)
    foreach(t ybase ytext ysyntax ydiagram yos_files yos yos_desktop)
        target_link_options(${t} INTERFACE ${YBASE_LINK_OPTIONS})
    endforeach()
endif()

if(YBASE_TOP)
    add_subdirectory(tests)
endif()
