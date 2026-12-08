# Layers, from the bottom up. Each may only depend on the ones listed before it:
#   familiar_core      notes, tools and their storage (Qt Core only, no GUI)
#   familiar_platform  OS integration: processes, window focus, global hotkeys
#   familiar_app       application services: settings, IPC, tool processes
#   familiar_ui        widgets and dialogs
#   familiar           the executable: wiring everything together

configure_file(Version.h.in ${CMAKE_CURRENT_BINARY_DIR}/generated/Version.h @ONLY)

# --- core -------------------------------------------------------------------
add_library(familiar_core STATIC
    core/Result.h
    core/NoteSyntax.cpp core/NoteSyntax.h
    core/TextFile.cpp core/TextFile.h
    core/NoteStore.cpp core/NoteStore.h
    core/Tool.cpp core/Tool.h
    core/ToolStore.cpp core/ToolStore.h
)
target_include_directories(familiar_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(familiar_core PUBLIC Qt6::Core)
familiar_configure_target(familiar_core)

# --- platform ---------------------------------------------------------------
add_library(familiar_platform STATIC
    platform/AppImage.cpp platform/AppImage.h
    platform/GlobalHotkeys.h
    platform/MenuEntry.h
    platform/Process.h
    platform/ToolOutput.h
    platform/WindowFocus.h
)
target_link_libraries(familiar_platform PUBLIC familiar_core Qt6::Gui)
if(UNIX AND NOT APPLE)
    find_package(PkgConfig REQUIRED)
    pkg_check_modules(X11DEPS REQUIRED IMPORTED_TARGET x11 xcb)
    target_sources(familiar_platform PRIVATE
        platform/linux/MenuEntryLinux.cpp
        platform/linux/ProcessLinux.cpp
        platform/linux/ToolOutputLinux.cpp
        platform/x11/X11Support.cpp platform/x11/X11Support.h
        platform/x11/WindowFocusX11.cpp
        platform/x11/GlobalHotkeysX11.cpp)
    target_link_libraries(familiar_platform PRIVATE PkgConfig::X11DEPS)
else()
    target_sources(familiar_platform PRIVATE
        platform/stub/MenuEntryStub.cpp
        platform/stub/ProcessStub.cpp
        platform/stub/ToolOutputStub.cpp
        platform/stub/WindowFocusStub.cpp
        platform/stub/GlobalHotkeysStub.cpp)
endif()
familiar_configure_target(familiar_platform)

# --- app --------------------------------------------------------------------
add_library(familiar_app STATIC
    app/Command.cpp app/Command.h
    app/ContextWatcher.cpp app/ContextWatcher.h
    app/DataFolder.cpp app/DataFolder.h
    app/HotkeyManager.cpp app/HotkeyManager.h
    app/InstanceChannel.cpp app/InstanceChannel.h
    app/Logging.cpp app/Logging.h
    app/LogFile.cpp app/LogFile.h
    app/Paths.cpp app/Paths.h
    app/Settings.cpp app/Settings.h
    app/ToolLauncher.cpp app/ToolLauncher.h
    app/ToolRunner.cpp app/ToolRunner.h
)
target_include_directories(familiar_app PUBLIC ${CMAKE_CURRENT_BINARY_DIR}/generated)
target_link_libraries(familiar_app PUBLIC familiar_core familiar_platform Qt6::Gui Qt6::Network)
familiar_configure_target(familiar_app)

# --- ui ---------------------------------------------------------------------
add_library(familiar_ui STATIC
    ui/AppIcon.cpp ui/AppIcon.h
    ui/AppMenu.cpp ui/AppMenu.h
    ui/ContextDialogs.cpp ui/ContextDialogs.h
    ui/CurrentStateView.cpp ui/CurrentStateView.h
    ui/DebugCapture.cpp ui/DebugCapture.h
    ui/ErrorMessage.cpp ui/ErrorMessage.h
    ui/MainWindow.cpp ui/MainWindow.h
    ui/MarkdownHighlighter.cpp ui/MarkdownHighlighter.h
    ui/Overlay.cpp ui/Overlay.h
    ui/PageEditor.cpp ui/PageEditor.h
    ui/PagesPanel.cpp ui/PagesPanel.h
    ui/PageView.cpp ui/PageView.h
    ui/PasteConversion.cpp ui/PasteConversion.h
    ui/QuickNoteBar.cpp ui/QuickNoteBar.h
    ui/QuitDialog.cpp ui/QuitDialog.h
    ui/SettingsDialog.cpp ui/SettingsDialog.h
    ui/Theme.cpp ui/Theme.h
    ui/ToolDialog.cpp ui/ToolDialog.h
    ui/ToolsPanel.cpp ui/ToolsPanel.h
    ui/Widgets.cpp ui/Widgets.h
)
target_link_libraries(familiar_ui PUBLIC familiar_app Qt6::Widgets)
# The app icon's sizes (made by art/make-icons.py), built into the program.
# ui/AppIcon.cpp lists the same sizes.
set(FAMILIAR_ICON_SIZES 16 22 24 32 48 64 128 256 512)
set(FAMILIAR_ICON_SIZES ${FAMILIAR_ICON_SIZES} PARENT_SCOPE)
list(TRANSFORM FAMILIAR_ICON_SIZES REPLACE "(.+)" "ui/icons/familiar-\\1.png"
     OUTPUT_VARIABLE icon_files)
qt_add_resources(familiar_ui app_icons PREFIX / BASE ui FILES ${icon_files})
familiar_configure_target(familiar_ui)

# --- executable -------------------------------------------------------------
qt_add_executable(familiar
    main.cpp
    Application.cpp Application.h
)
target_link_libraries(familiar PRIVATE familiar_ui)
familiar_configure_target(familiar)

# Dev builds keep their notes outside build/, so a clean rebuild never deletes them.
if(FAMILIAR_DEV_DATA_DIR)
    target_compile_definitions(familiar PRIVATE
        FAMILIAR_DEV_DATA_DIR="${FAMILIAR_DEV_DATA_DIR}")
endif()
