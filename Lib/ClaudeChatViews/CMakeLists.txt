# The Claude session list and chat view, drawn with eacp's UI components: the
# same two components are the Mac app's overlay and the phone's screens.
add_library(CowTermClaudeChatViews STATIC
        ChatView.cpp
        ClaudeViewStyle.cpp
        SessionListView.cpp)

target_include_directories(CowTermClaudeChatViews PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/..)
target_link_libraries(CowTermClaudeChatViews PUBLIC CowTerm::ClaudeSessions CowTerm::TerminalView eacp-ui)

add_library(CowTerm::ClaudeChatViews ALIAS CowTermClaudeChatViews)

set_default_target_setting(CowTermClaudeChatViews)
