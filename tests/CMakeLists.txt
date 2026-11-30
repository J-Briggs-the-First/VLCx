find_package(Qt6 REQUIRED COMPONENTS Test)

# Unit tests for pure helpers.
qt_add_executable(tst_timeformat tst_timeformat.cpp)
target_include_directories(tst_timeformat PRIVATE ${PROJECT_SOURCE_DIR}/src)
target_link_libraries(tst_timeformat PRIVATE Qt6::Core Qt6::Test)
add_test(NAME timeformat COMMAND tst_timeformat)

# Smoke test: start the real app offscreen, load every QML file, and fail on any QML warning.
add_test(NAME qml_smoke COMMAND vlcx --quit-after 1500)
set_tests_properties(qml_smoke PROPERTIES
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_QUICK_BACKEND=software"
    TIMEOUT 30)

# Integration test against the real libVLC (multi-track fixture generated with ffmpeg).
set(VLCX_TESTED_SOURCES
    ${PROJECT_SOURCE_DIR}/src/engine/VlcPlayer.h ${PROJECT_SOURCE_DIR}/src/engine/VlcPlayer.cpp
    ${PROJECT_SOURCE_DIR}/src/engine/VlcPlayerEffects.cpp
    ${PROJECT_SOURCE_DIR}/src/engine/VlcPlayerMarks.cpp
    ${PROJECT_SOURCE_DIR}/src/engine/Waveform.h ${PROJECT_SOURCE_DIR}/src/engine/Waveform.cpp
    ${PROJECT_SOURCE_DIR}/src/engine/VideoSurface.h ${PROJECT_SOURCE_DIR}/src/engine/VideoSurface.cpp
    ${PROJECT_SOURCE_DIR}/src/engine/MediaConverter.h ${PROJECT_SOURCE_DIR}/src/engine/MediaConverter.cpp
    ${PROJECT_SOURCE_DIR}/src/engine/NetworkBrowser.h ${PROJECT_SOURCE_DIR}/src/engine/NetworkBrowser.cpp
    ${PROJECT_SOURCE_DIR}/src/AppUtils.h ${PROJECT_SOURCE_DIR}/src/AppUtils.cpp
    ${PROJECT_SOURCE_DIR}/src/presets/PresetStore.h ${PROJECT_SOURCE_DIR}/src/presets/PresetStore.cpp
    ${PROJECT_SOURCE_DIR}/src/models/QueueModel.h ${PROJECT_SOURCE_DIR}/src/models/QueueModel.cpp
    ${PROJECT_SOURCE_DIR}/src/models/SubtitleCues.h ${PROJECT_SOURCE_DIR}/src/models/SubtitleCues.cpp
    ${PROJECT_SOURCE_DIR}/src/settings/AppSettings.h ${PROJECT_SOURCE_DIR}/src/settings/AppSettings.cpp
    ${PROJECT_SOURCE_DIR}/src/settings/Hotkeys.h ${PROJECT_SOURCE_DIR}/src/settings/Hotkeys.cpp
    ${PROJECT_SOURCE_DIR}/src/library/Library.h ${PROJECT_SOURCE_DIR}/src/library/Library.cpp
    ${PROJECT_SOURCE_DIR}/src/library/LibraryMusic.cpp
    ${PROJECT_SOURCE_DIR}/src/library/Thumbnailer.h ${PROJECT_SOURCE_DIR}/src/library/Thumbnailer.cpp
    ${PROJECT_SOURCE_DIR}/src/library/SeekPreview.h ${PROJECT_SOURCE_DIR}/src/library/SeekPreview.cpp
    ${PROJECT_SOURCE_DIR}/src/music/TrackMatcher.h ${PROJECT_SOURCE_DIR}/src/music/TrackMatcher.cpp
    ${PROJECT_SOURCE_DIR}/src/music/SpotifyAccount.h ${PROJECT_SOURCE_DIR}/src/music/SpotifyAccount.cpp
    ${PROJECT_SOURCE_DIR}/src/visual/Aurora.h ${PROJECT_SOURCE_DIR}/src/visual/Aurora.cpp
    ${PROJECT_SOURCE_DIR}/src/visual/BlueFire.h ${PROJECT_SOURCE_DIR}/src/visual/BlueFire.cpp
    ${PROJECT_SOURCE_DIR}/src/visual/OtherWorld.h ${PROJECT_SOURCE_DIR}/src/visual/OtherWorld.cpp
    ${PROJECT_SOURCE_DIR}/src/platform/Mpris.h ${PROJECT_SOURCE_DIR}/src/platform/Mpris.cpp
    ${PROJECT_SOURCE_DIR}/src/platform/SingleInstance.h ${PROJECT_SOURCE_DIR}/src/platform/SingleInstance.cpp
)
find_package(Qt6 REQUIRED COMPONENTS DBus Gui Network Quick Sql)

foreach(name vlcplayer units library)
    qt_add_executable(tst_${name} tst_${name}.cpp ${VLCX_TESTED_SOURCES})
    target_include_directories(tst_${name} PRIVATE ${PROJECT_SOURCE_DIR}/src)
    target_compile_definitions(tst_${name} PRIVATE VLCX_VERSION="${PROJECT_VERSION}" VLCX_SOURCE_DIR="${PROJECT_SOURCE_DIR}")
    target_link_libraries(tst_${name} PRIVATE
        Qt6::Core Qt6::DBus Qt6::Gui Qt6::Network Qt6::Qml Qt6::Quick Qt6::Sql Qt6::Test PkgConfig::LIBVLC)
    add_test(NAME ${name} COMMAND tst_${name})
endforeach()
set_tests_properties(vlcplayer PROPERTIES TIMEOUT 180)

# D-Bus (MPRIS 2 and org.vlcx.VLCx), on a private session bus.
qt_add_executable(tst_mpris tst_mpris.cpp ${VLCX_TESTED_SOURCES})
target_include_directories(tst_mpris PRIVATE ${PROJECT_SOURCE_DIR}/src)
target_compile_definitions(tst_mpris PRIVATE VLCX_VERSION="${PROJECT_VERSION}" VLCX_SOURCE_DIR="${PROJECT_SOURCE_DIR}")
target_link_libraries(tst_mpris PRIVATE
    Qt6::Core Qt6::DBus Qt6::Gui Qt6::Network Qt6::Qml Qt6::Quick Qt6::Sql Qt6::Test PkgConfig::LIBVLC)
find_program(DBUS_RUN_SESSION dbus-run-session)
if(DBUS_RUN_SESSION)
    add_test(NAME mpris COMMAND ${DBUS_RUN_SESSION} -- $<TARGET_FILE:tst_mpris>)
else()
    add_test(NAME mpris COMMAND tst_mpris)   # skips itself without a session bus
endif()
set_tests_properties(mpris PROPERTIES TIMEOUT 120)
set_tests_properties(units PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
set_tests_properties(library PROPERTIES TIMEOUT 180 ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
