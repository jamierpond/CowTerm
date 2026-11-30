# On macOS the CowTermApp build target is an always-run packaging target: it
# refreshes the bundled daemon and signs the completed app even when only the
# daemon, plist, icon, or another resource changed. Keep the executable target
# separate because Ninja reserves the output-name alias `CowTerm` for it.
if (APPLE)
    set(COWTERM_EXECUTABLE_TARGET CowTermExecutable)
else ()
    set(COWTERM_EXECUTABLE_TARGET CowTerm)
endif ()

# The libraries live in Lib/ (CowTerm::TerminalView draws a pane,
# CowTerm::Multiplexer keeps panes in the daemon and on remote hosts); what
# remains here is the app's own UI — sessions, splits, palette, popups,
# notifications, tray.
add_executable(${COWTERM_EXECUTABLE_TARGET}
        Main.cpp
        AppShell.cpp
        AskingPane.cpp
        Cli.cpp
        GitBranch.cpp
        GitHubPageOpener.cpp
        GitHubPages.cpp
        LeaderKeys.cpp
        NotifyUserPrompt.cpp
        NotifyUserServer.cpp
        OutdatedPhoneNag.cpp
        OverlayPanel.cpp
        Palette.cpp
        PaletteUsageStore.cpp
        PasteConfirmation.cpp
        CowTermPermissions.cpp
        RequiredGrantsGate.cpp
        Popup.cpp
        RudderContexts.cpp
        RudderPublisher.cpp
        SearchField.cpp
        Session.cpp
        SessionView.cpp
        ShowUserServer.cpp
        TrayController.cpp
        PaneTerminalConfig.cpp
        UserRequestServer.cpp
        WindowChrome.cpp)

# Per-platform halves of ct, shell commands, the places watcher,
# notifications, trash and the `ct show-user` page window (a web view on macOS
# and Windows; eacp has none on Linux). Privacy grants come from PondDev's
# PermissionsPanel.
if (APPLE)
    target_sources(${COWTERM_EXECUTABLE_TARGET} PRIVATE
            Command-Posix.cpp
            DirWatcher-macOS.mm
            Notifier-macOS.mm
            ShowUserPageWindow-WebView.cpp)

    target_link_libraries(${COWTERM_EXECUTABLE_TARGET} PRIVATE
            "-framework UserNotifications"
            "-framework Foundation"
            "-framework CoreGraphics"
            "-framework ApplicationServices"
            "-framework AppKit"
            eacp-webview)
elseif (WIN32)
    target_sources(${COWTERM_EXECUTABLE_TARGET} PRIVATE
            Cli-Windows.cpp
            Command-Windows.cpp
            DirWatcher-Windows.cpp
            Notifier-Windows.cpp
            ShowUserPageWindow-WebView.cpp)

    # Several sources hold Unicode literals (powerline
    # glyphs); MSVC assumes the ANSI codepage without this.
    target_compile_options(${COWTERM_EXECUTABLE_TARGET} PRIVATE /utf-8)

    target_link_libraries(${COWTERM_EXECUTABLE_TARGET} PRIVATE
            d2d1
            gdi32
            dwrite
            windowscodecs
            user32
            ole32
            shell32
            eacp-webview)
elseif (LINUX)
    # notify-send for desktop notifications, the freedesktop.org trash spec for
    # deletes: both are plain filesystem/process work, so nothing to link.
    target_sources(${COWTERM_EXECUTABLE_TARGET} PRIVATE
            Command-Posix.cpp
            DirWatcher-Linux.cpp
            Notifier-Linux.cpp
            ShowUserPageWindow-Linux.cpp)
endif ()

# eacp-ui is the portable component/painter tier: one ComponentHost (a GPUView)
# draws the whole overlay tree through eacp-text's glyph batcher, with no
# per-platform branches. The overlays use it rather than Graphics::Context,
# which is the native 2D tier and exists only on macOS and Windows.
# The Claude session list and chat (Ctrl+A c, Ctrl+A v), where it is built.
if (COWTERM_CLAUDE_CHAT)
    target_sources(${COWTERM_EXECUTABLE_TARGET} PRIVATE ClaudePanel.cpp)
    target_link_libraries(${COWTERM_EXECUTABLE_TARGET} PRIVATE CowTerm::ClaudeChatViews)
else ()
    target_sources(${COWTERM_EXECUTABLE_TARGET} PRIVATE ClaudePanel-Unavailable.cpp)
endif ()

target_link_libraries(${COWTERM_EXECUTABLE_TARGET} PRIVATE
        CowTerm::TerminalView CowTerm::Multiplexer eacp-sprites eacp-text eacp-ui eacp-network emberstore PermissionsPanel
        PondApp RudderClient FrecencySearch SearchKeys SessionLog CowTermVersion CowTermPhoneBuildStamp CowTerm::AgentDocs)

# JetBrains Mono (OFL) rides inside the binary; registered with the platform
# font system at startup, so the default font needs no install step.
res_embed_add(${COWTERM_EXECUTABLE_TARGET} DIRECTORY Resources)

set(BUNDLE_ID "audio.pond.cowterm")

set_target_properties(${COWTERM_EXECUTABLE_TARGET} PROPERTIES
        OUTPUT_NAME "CowTerm"
        MACOSX_BUNDLE TRUE
        MACOSX_BUNDLE_BUNDLE_NAME "CowTerm"
        MACOSX_BUNDLE_GUI_IDENTIFIER ${BUNDLE_ID}
        XCODE_ATTRIBUTE_PRODUCT_BUNDLE_IDENTIFIER ${BUNDLE_ID})

eacp_set_gui_subsystem(${COWTERM_EXECUTABLE_TARGET})
set_default_target_setting(${COWTERM_EXECUTABLE_TARGET})
pond_write_line_coverage(${COWTERM_EXECUTABLE_TARGET} APP_NAME CowTerm INSTANCE_VARIABLE COWTERM_INSTANCE)
eacp_set_app_icon(${COWTERM_EXECUTABLE_TARGET}
        IMAGE "${CMAKE_CURRENT_SOURCE_DIR}/Icon.png")

# macOS 26 and later put an app's .icns on a grey plate unless it is the
# system's exact shape; an Icon Composer icon, compiled into Assets.car and
# named by CFBundleIconName, is drawn edge to edge. The .icns above stays for
# older macOS.
if (APPLE AND NOT IOS)
    set(app_icon "${CMAKE_CURRENT_SOURCE_DIR}/AppIcon.icon")
    set(compiled_app_icon_folder "${CMAKE_CURRENT_BINARY_DIR}/AppIconCatalog")
    set(compiled_app_icon "${compiled_app_icon_folder}/Assets.car")
    add_custom_command(
            OUTPUT "${compiled_app_icon}"
            COMMAND ${CMAKE_COMMAND} -E make_directory "${compiled_app_icon_folder}"
            COMMAND xcrun actool --compile "${compiled_app_icon_folder}" --platform macosx
                    --minimum-deployment-target ${CMAKE_OSX_DEPLOYMENT_TARGET} --app-icon AppIcon
                    --output-partial-info-plist "${compiled_app_icon_folder}/partial-info.plist"
                    "${app_icon}"
            DEPENDS "${app_icon}/icon.json" "${app_icon}/Assets/CowTermIcon.svg"
            VERBATIM)
    target_sources(${COWTERM_EXECUTABLE_TARGET} PRIVATE "${compiled_app_icon}")
    set_source_files_properties("${compiled_app_icon}" PROPERTIES
            GENERATED TRUE
            MACOSX_PACKAGE_LOCATION Resources)
    eacp_add_plist_entries(${COWTERM_EXECUTABLE_TARGET} CFBundleIconName AppIcon)
endif ()

# Crash reports in pond/CowTerm/Crashes/CowTerm, which just crash-reports lists.
# Crashout has a handler on macOS and Windows only; on Linux the calls do nothing.
pond_enable_crash_reports(${COWTERM_EXECUTABLE_TARGET})

# The daemon rides beside the GUI executable. CowTermApp is deliberately always
# out of date so a daemon-only rebuild never leaves a stale bundled copy.
if (APPLE)
    add_dependencies(${COWTERM_EXECUTABLE_TARGET} CowTermDaemon)

    add_custom_target(CowTermApp ALL
            COMMAND ${CMAKE_COMMAND} -E copy_if_different
                    $<TARGET_FILE:CowTermDaemon>
                    $<TARGET_FILE_DIR:${COWTERM_EXECUTABLE_TARGET}>/CowTermDaemon
            DEPENDS ${COWTERM_EXECUTABLE_TARGET} CowTermDaemon
            COMMENT "Refreshing the daemon inside CowTerm.app"
            VERBATIM)
else ()
    # Preserve the existing target and post-build layout off macOS.
    add_dependencies(CowTerm CowTermDaemon)
    add_custom_command(TARGET CowTerm POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E copy_if_different
                    $<TARGET_FILE:CowTermDaemon>
                    $<TARGET_FILE_DIR:CowTerm>)
endif ()
