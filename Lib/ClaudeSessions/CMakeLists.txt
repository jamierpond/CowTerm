# The Claude sessions on every machine, through each machine's
# claude-agent-host and the Agent Host Protocol client: the session list, the
# chat of one session, and which CowTerm pane a session runs in. No UI, so it
# is tested on its own; the Mac app and the phone draw it with
# CowTermClaudeChatViews. Only where COWTERM_CLAUDE_CHAT is on.
add_library(CowTermClaudeSessions STATIC
        AgentHostCommands.cpp
        AgentHostMachine.cpp
        ChatLayout.cpp
        SessionListText.cpp
        ClaudeChat.cpp
        ClaudeSessionRow.cpp
        PaneMatching.cpp
        SessionDirectory.cpp
        SessionList.cpp)

# The phone cannot start processes, so it reaches every host over its own ssh.
if (NOT IOS)
    target_sources(CowTermClaudeSessions PRIVATE ChildProcessAgentHostLink.cpp)
endif ()

target_include_directories(CowTermClaudeSessions PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/..)
target_link_libraries(CowTermClaudeSessions PUBLIC AgentHostProtocol JsonFields CowTerm::Multiplexer)

add_library(CowTerm::ClaudeSessions ALIAS CowTermClaudeSessions)

set_default_target_setting(CowTermClaudeSessions)

# The phone's way to each machine's host: an ssh channel inside the app.
if (TARGET CowTerm::EmbeddedSsh)
    target_sources(CowTermClaudeSessions PRIVATE EmbeddedSshAgentHostLink.cpp)
    target_link_libraries(CowTermClaudeSessions PUBLIC CowTerm::EmbeddedSsh)
endif ()
