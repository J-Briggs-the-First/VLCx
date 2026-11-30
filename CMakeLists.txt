cmake_minimum_required(VERSION 3.22)

project(VLCx
    VERSION 0.14.0
    DESCRIPTION "A modern interface for the VLC engine"
    LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# Ubuntu 24.04 ships Qt 6.4.2 and libVLC 3.0.20 - that is the baseline (guardrails/05-architecture.md).
find_package(Qt6 6.4 REQUIRED COMPONENTS Core DBus Gui Network Qml Quick QuickControls2 Sql Test)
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
        src/library/LibraryMusic.cpp
        src/library/Thumbnailer.h src/library/Thumbnailer.cpp
        src/library/SeekPreview.h src/library/SeekPreview.cpp
        src/music/TrackMatcher.h src/music/TrackMatcher.cpp
        src/music/SpotifyAccount.h src/music/SpotifyAccount.cpp
        src/visual/Aurora.h src/visual/Aurora.cpp
        src/visual/BlueFire.h src/visual/BlueFire.cpp
        src/visual/OtherWorld.h src/visual/OtherWorld.cpp
        src/platform/Mpris.h src/platform/Mpris.cpp
        src/platform/SingleInstance.h src/platform/SingleInstance.cpp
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
        qml/controls/WindowEdges.qml
        qml/controls/ProgressLine.qml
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
        qml/library/MusicHeader.qml
        qml/library/MusicPlaylistsPage.qml
        qml/library/CoverEditOverlay.qml
        qml/library/SpotifyPlaylistPage.qml
        qml/music/SpotifyDialog.qml
        qml/library/FolderPanel.qml
        qml/dialogs/NewPlaylistDialog.qml
        qml/dialogs/RenameDialog.qml
        qml/dialogs/CoverDialog.qml
        qml/controls/NowPlaying.qml
        qml/controls/NowPlayingStrip.qml
        qml/settings/SettingRow.qml
        qml/settings/SettingsWindow.qml
        qml/settings/ShortcutsDialog.qml
    RESOURCES
        resources/branding/vlcx-256.png    # window and taskbar icon
)

target_compile_definitions(vlcx PRIVATE VLCX_VERSION="${PROJECT_VERSION}")
target_include_directories(vlcx PRIVATE src src/engine src/presets src/models src/library src/settings src/music src/visual src/platform)
target_link_libraries(vlcx PRIVATE
    Qt6::Core Qt6::DBus Qt6::Gui Qt6::Network Qt6::Qml Qt6::Quick Qt6::QuickControls2 Qt6::Sql Qt6::Test
    PkgConfig::LIBVLC
)

if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(vlcx PRIVATE -Wall -Wextra -Wpedantic)
endif()

# ---- Install (INSTALL.md): one binary (QML is compiled in), plus desktop integration.
# The app ID matches QGuiApplication::setDesktopFileName in src/main.cpp.
include(GNUInstallDirs)
set(VLCX_APP_ID "org.vlcx.VLCx")
install(TARGETS vlcx RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
if(UNIX AND NOT APPLE)
    install(FILES packaging/linux/${VLCX_APP_ID}.desktop DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)
    install(FILES packaging/linux/${VLCX_APP_ID}.metainfo.xml DESTINATION ${CMAKE_INSTALL_DATADIR}/metainfo)
    foreach(size 16 22 24 32 48 64 128 256 512)
        install(FILES resources/branding/hicolor/${size}x${size}/apps/vlcx.png
                DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/${size}x${size}/apps
                RENAME ${VLCX_APP_ID}.png)
    endforeach()
    install(FILES resources/branding/vlcx.svg
            DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/scalable/apps RENAME ${VLCX_APP_ID}.svg)
    install(FILES resources/branding/vlcx-symbolic.svg
            DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/symbolic/apps RENAME ${VLCX_APP_ID}-symbolic.svg)
    install(FILES README.md INSTALL.md DESTINATION ${CMAKE_INSTALL_DOCDIR})
endif()

# ---- Ubuntu/Debian package (tools/package-deb.sh → dist/vlcx_<version>_amd64.deb) ----------------------
# Library dependencies are worked out by dpkg-shlibdeps; what VLCx loads at run time (VLC's plugins, the
# QML modules, the SQLite driver) is listed here. Menus and icons are refreshed by dpkg's own triggers.
set(VLCX_MAINTAINER "VLCx contributors <noreply@vlcx.invalid>" CACHE STRING "Maintainer for the .deb (Name <e-mail>)")
set(CPACK_GENERATOR "DEB")
set(CPACK_PACKAGE_NAME "vlcx")
set(CPACK_PACKAGE_VERSION "${PROJECT_VERSION}")
set(CPACK_PACKAGE_VENDOR "The VLCx contributors")
set(CPACK_PACKAGE_DESCRIPTION_SUMMARY "Modern media player built on the VLC engine")
set(CPACK_PACKAGE_DESCRIPTION "VLCx plays everything VLC plays, with an interface that is easier to find your way around: \
a thin control bar, a media sidebar, a library with continue watching, music like a streaming app with Spotify \
import, settings in words, and desktop media controls (MPRIS).")
set(CPACK_PACKAGING_INSTALL_PREFIX "/usr")
set(CPACK_DEBIAN_FILE_NAME DEB-DEFAULT)
set(CPACK_DEBIAN_PACKAGE_MAINTAINER "${VLCX_MAINTAINER}")
set(CPACK_DEBIAN_PACKAGE_SECTION "video")
set(CPACK_DEBIAN_PACKAGE_PRIORITY "optional")
set(CPACK_DEBIAN_PACKAGE_HOMEPAGE "https://github.com/J-Briggs-the-First/VLCx")
set(CPACK_DEBIAN_PACKAGE_SHLIBDEPS ON)
set(CPACK_DEBIAN_PACKAGE_DEPENDS
    "vlc-plugin-base, vlc-plugin-video-output, libqt6sql6-sqlite, qml6-module-qtquick, qml6-module-qtquick-controls, \
qml6-module-qtquick-layouts, qml6-module-qtquick-window, qml6-module-qtquick-templates, qml6-module-qtqml-workerscript, \
qml6-module-qtquick-dialogs, qml6-module-qtquick-shapes")
set(CPACK_DEBIAN_PACKAGE_RECOMMENDS "vlc-plugin-samba, vlc-plugin-access-extra")
include(CPack)

option(VLCX_BUILD_TESTS "Build the test suites (needs ffmpeg at test time)" ON)
if(VLCX_BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()
