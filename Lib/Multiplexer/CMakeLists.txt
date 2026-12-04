# Sessions across processes and machines: the session daemon's protocol and
# the app's client of it, the ssh link and `ct bridge` framing to a remote
# daemon, remote hosts and their projects, and the config, data directories
# and `ct` plumbing that the daemon, `ct` and the app all share, and the
# palette's ranking the Mac and the phone share. No GPU: the headless build
# (ct and cowtermd for a remote machine) links this.
file(READ ${PROJECT_SOURCE_DIR}/scripts/remote-bootstrap.sh REMOTE_BOOTSTRAP_SCRIPT)
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS
        ${PROJECT_SOURCE_DIR}/scripts/remote-bootstrap.sh)
configure_file(RemoteBootstrapScript.h.in
        ${CMAKE_CURRENT_BINARY_DIR}/generated/RemoteBootstrapScript.h @ONLY)

add_library(CowTermMultiplexer STATIC
        Bridge.cpp
        BridgeFraming.cpp
        BridgeLink.cpp
        BridgeRelay.cpp
        CliParsing.cpp
        ClipboardCommand.cpp
        ClipboardProtocol.cpp
        ColourSpace.cpp
        Config.cpp
        LocalHostName.cpp
        DaemonClient.cpp
        DaemonDialer.cpp
        DataDirectories.cpp
        DefaultAskingPane.cpp
        FileChangeRules.cpp
        HostColours.cpp
        NotifyUserProtocol.cpp
        PaletteItem.cpp
        PaneReadState.cpp
        PaneProcesses.cpp
        PaneViewing.cpp
        PaneSizeOwner.cpp
        PhoneBuildStamp.cpp
        ProtectedDataAccess.cpp
        ClaudeHookReport.cpp
        PaneStateCommand.cpp
        ProjectScan.cpp
        Projects.cpp
        RemoteCommands.cpp
        RemoteHosts.cpp
        RemoteInstall.cpp
        RemoteLocation.cpp
        RunningAppClient.cpp
        SessionLayout.cpp
        AgeText.cpp
        SessionOverview.cpp
        SessionOverviewSearch.cpp
        ShowUserArguments.cpp
        ShowUserCommand.cpp
        ShowUserProtocol.cpp
        SshBridgeLink.cpp
        StandardStreams.cpp
        TextLayout.cpp
        TextSelection.cpp
        UnreadMark.cpp
        UserReply.cpp
        ActivityReports.cpp
        UsageLog.cpp)

if (WIN32)
    target_sources(CowTermMultiplexer PRIVATE StandardStreams-Windows.cpp LocalHostName-Windows.cpp)
    target_compile_options(CowTermMultiplexer PRIVATE /utf-8)
else ()
    target_sources(CowTermMultiplexer PRIVATE StandardStreams-Posix.cpp LocalHostName-Posix.cpp)
endif ()

# Only macOS and Linux run tmux.
if (UNIX AND NOT IOS)
    target_sources(CowTermMultiplexer PRIVATE TmuxClientList-Posix.cpp)
else ()
    target_sources(CowTermMultiplexer PRIVATE TmuxClientList-Default.cpp)
endif ()

if (APPLE AND NOT IOS)
    target_sources(CowTermMultiplexer PRIVATE ProtectedDataAccess-macOS.cpp)
else ()
    target_sources(CowTermMultiplexer PRIVATE ProtectedDataAccess-Default.cpp)
endif ()

# emberstore watches files with FSEvents, which iOS does not have, so it does
# not build there. Only the Mac app's palette uses MruStore.
if (NOT IOS)
    target_sources(CowTermMultiplexer PRIVATE MruStore.cpp)
    target_link_libraries(CowTermMultiplexer PUBLIC emberstore)
endif ()

target_include_directories(CowTermMultiplexer
        PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/..
        PRIVATE ${CMAKE_CURRENT_BINARY_DIR}/generated)
target_link_libraries(CowTermMultiplexer PUBLIC
        CowTerm::Emulator
        CowTerm::Shell
        CowTermPalette
        eacp-network
        FrecencySearch
        PondApp
        SessionLog)

add_library(CowTerm::Multiplexer ALIAS CowTermMultiplexer)

set_default_target_setting(CowTermMultiplexer)

# The ssh client inside the process, for the iPhone, which cannot run the
# system ssh. A separate library so ct, the daemon and the Mac app never link
# libssh2; it exists where the top-level CMakeLists adds libssh2.
if (TARGET libssh2_static)
    add_library(CowTermEmbeddedSsh STATIC EmbeddedSshLink.cpp)
    target_link_libraries(CowTermEmbeddedSsh PUBLIC CowTerm::Multiplexer PRIVATE libssh2_static)
    add_library(CowTerm::EmbeddedSsh ALIAS CowTermEmbeddedSsh)
    set_default_target_setting(CowTermEmbeddedSsh)
endif ()
