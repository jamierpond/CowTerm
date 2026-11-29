# The process behind a pane: the PTY (forkpty or ConPTY) and the Shell
# interface a pane talks to, with LocalShell running it in-process.
add_library(CowTermShell STATIC InheritedEnvironment.cpp ProcessTree.cpp)

if (WIN32)
    target_sources(CowTermShell PRIVATE Pty-Windows.cpp ProcessTree-Windows.cpp)
    target_compile_options(CowTermShell PRIVATE /utf-8)
elseif (IOS)
    target_sources(CowTermShell PRIVATE Pty-iOS.cpp)
elseif (APPLE)
    target_sources(CowTermShell PRIVATE Pty-Posix.cpp ProcessTree-macOS.cpp)
else ()
    target_sources(CowTermShell PRIVATE Pty-Posix.cpp ProcessTree-Linux.cpp)
endif ()

# forkpty/openpty live in libutil on Linux; on Apple they are in libSystem.
if (UNIX AND NOT APPLE)
    target_link_libraries(CowTermShell PRIVATE util)
endif ()

target_include_directories(CowTermShell PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/..)
target_link_libraries(CowTermShell PUBLIC eacp-core)

add_library(CowTerm::Shell ALIAS CowTermShell)

set_default_target_setting(CowTermShell)
