pragma Singleton
import QtQuick

// Original monochrome icon set, drawn on a 20x20 grid (guardrails/03-design-system.md, "Icons").
// Each icon has optional "stroke" and "fill" SVG path data, rendered by controls/Icon.qml with
// Qt Quick Shapes, so no SVG image plugin is needed. No VideoLAN artwork is used.
QtObject {
    readonly property var paths: ({
        play:      { fill: "M6 3.5 L16.5 10 L6 16.5 Z" },
        pause:     { fill: "M5.5 4 H8.5 V16 H5.5 Z M11.5 4 H14.5 V16 H11.5 Z" },
        previous:  { stroke: "M4.75 4 V16", fill: "M15.5 4 L7.5 10 L15.5 16 Z" },
        next:      { stroke: "M15.25 4 V16", fill: "M4.5 4 L12.5 10 L4.5 16 Z" },
        speaker:   { fill: "M2.5 7.5 H5.5 L10 4 V16 L5.5 12.5 H2.5 Z",
                     stroke: "M12.75 7.5 Q14.5 10 12.75 12.5 M15 5.5 Q18.5 10 15 14.5" },
        speakerMuted: { fill: "M2.5 7.5 H5.5 L10 4 V16 L5.5 12.5 H2.5 Z",
                        stroke: "M12.5 7.5 L17.5 12.5 M17.5 7.5 L12.5 12.5" },
        audio:     { stroke: "M3 8 V12 M6.5 5.5 V14.5 M10 2.5 V17.5 M13.5 5.5 V14.5 M17 8 V12" },
        subtitles: { stroke: "M2.5 4.5 H17.5 V15.5 H2.5 Z M5 11 H8.5 M10.5 11 H15 M5 13.25 H12" },
        settings:  { stroke: "M12.5 10 A2.5 2.5 0 1 1 7.5 10 A2.5 2.5 0 1 1 12.5 10 Z "
                           + "M15.5 10 A5.5 5.5 0 1 1 4.5 10 A5.5 5.5 0 1 1 15.5 10 Z "
                           + "M15.5 10 H18 M4.5 10 H2 M10 15.5 V18 M10 4.5 V2 "
                           + "M13.9 13.9 L15.7 15.7 M6.1 13.9 L4.3 15.7 M6.1 6.1 L4.3 4.3 M13.9 6.1 L15.7 4.3" },
        queue:     { stroke: "M2.5 5 H17.5 M2.5 10 H17.5 M2.5 15 H10.5", fill: "M13 12 L18 15 L13 18 Z" },
        fullscreen:     { stroke: "M3 7.5 V3 H7.5 M12.5 3 H17 V7.5 M17 12.5 V17 H12.5 M7.5 17 H3 V12.5" },
        fullscreenExit: { stroke: "M7.5 3 V7.5 H3 M17 7.5 H12.5 V3 M12.5 17 V12.5 H17 M3 12.5 H7.5 V17" },
        more:      { fill: "M3 9 H5.5 V11.5 H3 Z M8.75 9 H11.25 V11.5 H8.75 Z M14.5 9 H17 V11.5 H14.5 Z" },
        open:      { stroke: "M2.5 5 H8 L10 7 H17.5 V15.5 H2.5 Z" },
        chevron:   { stroke: "M7.5 4.5 L13 10 L7.5 15.5" },
        check:     { stroke: "M4 10.5 L8 14.5 L16 5.5" },
        plus:      { stroke: "M10 4 V16 M4 10 H16" },
        minus:     { stroke: "M4 10 H16" },
        video:     { stroke: "M2.5 5 H17.5 V16 H2.5 Z M2.5 8.5 H17.5 M6 5 L7.5 8.5 M10.5 5 L12 8.5 M15 5 L16.5 8.5" },
        stop:      { fill: "M5 5 H15 V15 H5 Z" },
        record:    { stroke: "M17 10 A7 7 0 1 1 3 10 A7 7 0 1 1 17 10 Z", fill: "M13 10 A3 3 0 1 1 7 10 A3 3 0 1 1 13 10 Z" },
        hideUi:    { stroke: "M3 3 H17 V17 H3 Z M6.5 6.5 L13.5 13.5" },
        playback:  { stroke: "M17 10 A7 7 0 1 1 3 10 A7 7 0 1 1 17 10 Z", fill: "M8.25 6.5 L13.75 10 L8.25 13.5 Z" },
        quit:      { stroke: "M8.5 3 H3.5 V17 H8.5 M7.5 10 H17 M13.5 6.5 L17 10 L13.5 13.5" },
        loop:      { stroke: "M3.5 9.5 V6.5 H15.5 M13 4 L15.5 6.5 L13 9 M16.5 10.5 V13.5 H4.5 M7 11 L4.5 13.5 L7 16" },
        shuffle:   { stroke: "M2.5 6 H6 L13 14 H17 M2.5 14 H6 L8.2 11.5 M10.8 8.5 L13 6 H17 M15 4 L17 6 L15 8 M15 12 L17 14 L15 16" },
        snapshot:  { stroke: "M2.5 6.5 H6 L7.5 4.5 H12.5 L14 6.5 H17.5 V15.5 H2.5 Z M13 11 A3 3 0 1 1 7 11 A3 3 0 1 1 13 11 Z" },
        aspect:    { stroke: "M2.5 5 H17.5 V15 H2.5 Z M5.5 8 V12 H8 M14.5 12 V8 H12" },
        crop:      { stroke: "M5.5 2.5 V14.5 H17.5 M2.5 5.5 H14.5 V17.5" },
        speed:     { stroke: "M3 14 A7 7 0 0 1 17 14 M10 14 L13.5 9" },
        file:      { stroke: "M5 2.5 H11.5 L15 6 V17.5 H5 Z M11.5 2.5 V6 H15" },
        network:   { stroke: "M6.5 6.5 A5 5 0 0 0 6.5 13.5 M13.5 6.5 A5 5 0 0 1 13.5 13.5 M4 4 A8.5 8.5 0 0 0 4 16 M16 4 A8.5 8.5 0 0 1 16 16",
                     fill: "M11.25 10 A1.25 1.25 0 1 1 8.75 10 A1.25 1.25 0 1 1 11.25 10 Z" },
        capture:   { stroke: "M14.5 8.5 A4.5 4.5 0 1 1 5.5 8.5 A4.5 4.5 0 1 1 14.5 8.5 Z M6 17 H14 M10 13 V17",
                     fill: "M11.5 8.5 A1.5 1.5 0 1 1 8.5 8.5 A1.5 1.5 0 1 1 11.5 8.5 Z" },
        clipboard: { stroke: "M7 3 H13 V6 H7 Z M7 4.5 H4.5 V17.5 H15.5 V4.5 H13 M7 10 H13 M7 13 H11" },
        recent:    { stroke: "M17 10 A7 7 0 1 1 3 10 A7 7 0 1 1 17 10 Z M10 6 V10 L13 12" },
        convert:   { stroke: "M3 7 H15 M12 4 L15 7 L12 10 M17 13 H5 M8 10 L5 13 L8 16" },
        stream:    { stroke: "M2.5 8 V4.5 H17.5 V15.5 H11 M2.5 11 A4.5 4.5 0 0 1 7 15.5 M2.5 13.5 A2 2 0 0 1 4.5 15.5",
                     fill: "M2.5 15 H3.5 V16 H2.5 Z" },
        info:      { stroke: "M17 10 A7 7 0 1 1 3 10 A7 7 0 1 1 17 10 Z M10 9 V14", fill: "M9.25 5.75 H10.75 V7.25 H9.25 Z" },
        keyboard:  { stroke: "M2.5 5 H17.5 V15 H2.5 Z M5 8 H6 M8 8 H9 M11 8 H12 M14 8 H15 M6 12 H14" },
        close:     { stroke: "M5 5 L15 15 M15 5 L5 15" },
        library:   { stroke: "M3 3 H8.5 V8.5 H3 Z M11.5 3 H17 V8.5 H11.5 Z M3 11.5 H8.5 V17 H3 Z M11.5 11.5 H17 V17 H11.5 Z" },
        home:      { stroke: "M3 9 L10 3 L17 9 V17 H12 V12 H8 V17 H3 Z" },
        music:     { stroke: "M8 15 V4.5 L16 3 V13 M8 15 A2.25 2.25 0 1 1 3.5 15 A2.25 2.25 0 1 1 8 15 Z M16 13 A2.25 2.25 0 1 1 11.5 13 A2.25 2.25 0 1 1 16 13 Z" },
        pin:       { stroke: "M7 3 H13 M8 3 V8 L5.5 11.5 H14.5 L12 8 V3 M10 11.5 V17.5" },
        grid:      { stroke: "M3 3 H8.5 V8.5 H3 Z M11.5 3 H17 V8.5 H11.5 Z M3 11.5 H8.5 V17 H3 Z M11.5 11.5 H17 V17 H11.5 Z" },
        list:      { stroke: "M3 5 H4 M7 5 H17 M3 10 H4 M7 10 H17 M3 15 H4 M7 15 H17" },
        sort:      { stroke: "M6 3.5 V16.5 M3 13.5 L6 16.5 L9 13.5 M14 16.5 V3.5 M11 6.5 L14 3.5 L17 6.5" },
        search:    { stroke: "M14 8.5 A5.5 5.5 0 1 1 3 8.5 A5.5 5.5 0 1 1 14 8.5 Z M12.5 12.5 L17 17" },
        back:      { stroke: "M17 10 H3.5 M8.5 5 L3.5 10 L8.5 15" },
        forward:   { stroke: "M3 10 H16.5 M11.5 5 L16.5 10 L11.5 15" },
        drag:      { fill: "M7 4 H9 V6 H7 Z M11 4 H13 V6 H11 Z M7 9 H9 V11 H7 Z M11 9 H13 V11 H11 Z M7 14 H9 V16 H7 Z M11 14 H13 V16 H11 Z" },
        addQueue:  { stroke: "M2.5 5 H12.5 M2.5 10 H12.5 M2.5 15 H9 M15 11 V18 M11.5 14.5 H18.5" },
        playNext:  { stroke: "M2.5 15 H9 M2.5 10 H9 M13.5 5 V16", fill: "M2.5 3 L8 5.5 L2.5 8 Z" },
        watched:   { stroke: "M2 10 Q10 2.5 18 10 Q10 17.5 2 10 Z M12.5 10 A2.5 2.5 0 1 1 7.5 10 A2.5 2.5 0 1 1 12.5 10 Z" },
        bookmark:  { stroke: "M5.5 2.5 H14.5 V17.5 L10 13.5 L5.5 17.5 Z" },
        chapters:  { stroke: "M3 4 V16 M3 4 H11 M3 10 H14 M3 16 H9", fill: "M15 2.5 H17.5 V5.5 H15 Z M15 8.5 H17.5 V11.5 H15 Z" },
        edit:      { stroke: "M3.5 16.5 L4.5 12.5 L13 4 L16 7 L7.5 15.5 Z M11.5 5.5 L14.5 8.5" },
        // Juxtopposed's cone (Figma "VLC Redesign"); generated by tools/make-icons.py --qml. Drawn in the accent.
        cone:      { fill: "M8.29 3.96 L9.14 1.69 Q10 0.61 10.86 1.69 L11.71 3.96 Z M7.34 6.91 Q10 8.37 12.66 6.91 L13.56 10.21 Q10 11.93 6.44 10.21 Z M4.04 11.93 L5.8 11.93 Q10 16.99 14.2 11.93 L15.96 11.93 L17.63 18.57 Q17.71 19 17.29 19 L2.71 19 Q2.29 19 2.37 18.57 Z" },
        // Window buttons for VLCx's own title bar ("Player.png": ─ □ ⛶ ✕)
        winMinimize: { stroke: "M5 10.5 H15" },
        winMaximize: { stroke: "M5.25 5.25 H14.75 V14.75 H5.25 Z" },
        winRestore:  { stroke: "M5.25 7.75 H12.25 V14.75 H5.25 Z M7.75 7.75 V5.25 H14.75 V12.25 H12.25" },
        // Music (phase 8)
        heart:       { stroke: "M10 16.25 L4.1 10.35 A3.4 3.4 0 0 1 10 5.9 A3.4 3.4 0 0 1 15.9 10.35 Z" },
        heartFilled: { fill: "M10 16.6 L3.75 10.35 A3.75 3.75 0 0 1 10 5.35 A3.75 3.75 0 0 1 16.25 10.35 Z" },
        external:    { stroke: "M11.5 3.75 H16.25 V8.5 M16.25 3.75 L9.5 10.5 M14.25 11.5 V16.25 H3.75 V5.75 H8.5" },
        store:       { stroke: "M2.75 3.75 H5 L6.75 12.75 H15.25 L16.75 6.25 H5.6 M7.25 16.25 H8.75 M13.25 16.25 H14.75" },
        link:        { stroke: "M8.5 11.5 L11.5 8.5 M7.25 9.25 L5.25 11.25 A2.5 2.5 0 0 0 8.75 14.75 L10.75 12.75 M12.75 10.75 L14.75 8.75 A2.5 2.5 0 0 0 11.25 5.25 L9.25 7.25" },
        sync:        { stroke: "M15.75 8.5 A6 6 0 0 0 4.75 7.25 M4.25 11.5 A6 6 0 0 0 15.25 12.75 M4.75 3.75 V7.25 H8.25 M15.25 16.25 V12.75 H11.75" },
        timeline:  { stroke: "M2.5 10 H17.5 M10 3 V17", fill: "M3 5 H8 V8 H3 Z M11.5 12 H17 V15 H11.5 Z" }
    })
}
