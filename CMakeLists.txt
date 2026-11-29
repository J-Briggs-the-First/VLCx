cmake_minimum_required(VERSION 3.22)

project(VLCx
    VERSION 0.8.0
    DESCRIPTION "A modern interface for the VLC engine"
    LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# Ubuntu 24.04 ships Qt 6.4.2 and libVLC 3.0.20 - that is the baseline (guardrails/05-architecture.md).
find_package(Qt6 6.4 REQUIRED COMPONENTS Core Gui Network Qml Quick QuickControls2 Sql Test)
find_package(PkgConfig REQUIRED)
pkg_check_modules(LIBVLC REQUIRED IMPORTED_TARGET libvlc>=3.0)

qt_standard_project_setup()

qt_add_executable(vlcx
    src/main.cpp
    src/dev/UiScript.h src/dev/UiScript.cpp   # --ui-script: scripted UI checks (tools/ui-check.vxs)
)

set_source_files_properties(qml/Theme.qml qml/Icons.qml
    PROPERTIES QT_QML_SINGLETON_TYPE TRUE)

qt_add_qml_module(vlcx
    URI VLCx
    VERSION 1.0
    RESOURCE_PREFIX /qt/qml
    SOURCES
        src/engine/VlcPlayer.h src/engine/VlcPlayer.cpp
        src/engine/VlcPlayerEffects.cpp
        src/engine/VlcPlayerMarks.cpp
        src/engine/Waveform.h src/engine/Waveform.cpp
        src/engine/VideoSurface.h src/engine/VideoSurface.cpp
        src/engine/MediaConverter.h src/engine/MediaConverter.cpp
        src/engine/NetworkBrowser.h src/engine/NetworkBrowser.cpp
        src/AppUtils.h src/AppUtils.cpp
        src/presets/PresetStore.h src/presets/PresetStore.cpp
        src/models/QueueModel.h src/models/QueueModel.cpp
        src/models/SubtitleCues.h src/models/SubtitleCues.cpp
        src/settings/AppSettings.h src/settings/AppSettings.cpp
        src/settings/Hotkeys.h src/settings/Hotkeys.cpp
        src/library/Library.h src/library/Library.cpp
        src/library/Thumbnailer.h src/library/Thumbnailer.cpp
        src/library/SeekPreview.h src/library/SeekPreview.cpp
        src/util/TimeFormat.h
    QML_FILES
        qml/Main.qml
        qml/Theme.qml
        qml/Icons.qml
        qml/controls/Icon.qml
        qml/controls/IconButton.qml
        qml/controls/PlayButton.qml
        qml/controls/SeekBar.qml
        qml/controls/ConeVolume.qml
        qml/controls/ControlBar.qml
        qml/controls/TopBar.qml
        qml/controls/Osd.qml
        qml/controls/EmptyState.qml
        qml/controls/TrackRow.qml
        qml/controls/TrackPopup.qml
        qml/controls/VButton.qml
        qml/controls/VTextField.qml
        qml/controls/VComboBox.qml
        qml/controls/VToggle.qml
        qml/menus/VMenu.qml
        qml/menus/VMenuItem.qml
        qml/menus/VMenuSeparator.qml
        qml/menus/ChoiceMenu.qml
        qml/menus/OpenMediaMenu.qml
        qml/menus/MoreMenu.qml
        qml/menus/PlayerContextMenu.qml
        qml/dialogs/VDialog.qml
        qml/dialogs/NetworkDialog.qml
        qml/dialogs/CaptureDialog.qml
        qml/dialogs/ConvertDialog.qml
        qml/dialogs/AboutDialog.qml
        qml/controls/VTabButton.qml
        qml/controls/VSlider.qml
        qml/sidebar/SidebarSection.qml
        qml/sidebar/SliderSetting.qml
        qml/sidebar/ChipGroup.qml
        qml/sidebar/LabeledRow.qml
        qml/sidebar/ColorField.qml
        qml/sidebar/EqCurve.qml
        qml/sidebar/PlaybackPage.qml
        qml/sidebar/VideoPage.qml
        qml/sidebar/AudioPage.qml
        qml/sidebar/SubtitlesPage.qml
        qml/sidebar/SubtitleTimeline.qml
        qml/sidebar/MarkRow.qml
        qml/sidebar/PresetBar.qml
        qml/sidebar/MediaSidebar.qml
        qml/controls/ResumePrompt.qml
        qml/queue/QueuePanel.qml
        qml/library/Thumb.qml
        qml/library/MediaTile.qml
        qml/library/MediaRow.qml
        qml/library/ItemMenu.qml
        qml/library/BrowsePage.qml
        qml/library/HomePage.qml
        qml/library/PlaylistsPage.qml
        qml/library/NetworkPage.qml
        qml/library/LibraryView.qml
        qml/library/FolderPanel.qml
        qml/dialogs/NewPlaylistDialog.qml
        qml/controls/NowPlaying.qml
        qml/settings/SettingRow.qml
        qml/settings/SettingsWindow.qml
        qml/settings/ShortcutsDialog.qml
)

target_compile_definitions(vlcx PRIVATE VLCX_VERSION="${PROJECT_VERSION}")
target_include_directories(vlcx PRIVATE src src/engine src/presets src/models src/library src/settings)
target_link_libraries(vlcx PRIVATE
    Qt6::Core Qt6::Gui Qt6::Network Qt6::Qml Qt6::Quick Qt6::QuickControls2 Qt6::Sql Qt6::Test
    PkgConfig::LIBVLC
)

if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(vlcx PRIVATE -Wall -Wextra -Wpedantic)
endif()

include(GNUInstallDirs)
install(TARGETS vlcx RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})

enable_testing()
add_subdirectory(tests)
