pragma Singleton
import QtQuick

// Design tokens - the single source of colours, sizes and timings (guardrails/03-design-system.md).
// Values sampled from the Juxtopposed Figma exports in assets/ (CC BY 4.0).
QtObject {
    id: theme

    // "dark" | "light" (System follows the platform once Settings exists)
    property string mode: "dark"
    readonly property bool dark: mode === "dark"

    // Accent palette from "Settings - global.png"
    readonly property var accents: ({
        orange: "#D37918", red: "#A03B26", olive: "#8C721B", green: "#147427", teal: "#137A96",
        blue: "#134396", purple: "#6631B5", pink: "#AA3C80", grey: "#7D7D7D"
    })
    property string accentName: "orange"

    // Colour tokens
    readonly property color video:      dark ? "#090909" : "#E9E9E9"
    readonly property color base:       dark ? "#0E0E0E" : "#F4F4F4"
    readonly property color surface:    dark ? "#181818" : "#FFFFFF"
    readonly property color raised:     dark ? "#232323" : "#ECECEC"
    readonly property color track:      dark ? "#313131" : "#D0D0D0"
    readonly property color border:     dark ? "#2A2A2A" : "#DDDDDD"
    readonly property color text:       dark ? "#B8B8B8" : "#2A2A2A"
    readonly property color textStrong: dark ? "#E6E6E6" : "#111111"
    readonly property color textMuted:  dark ? "#717171" : "#6A6A6A"
    readonly property color handle:     dark ? "#AFAFAF" : "#3A3A3A"
    readonly property color accent:     accents[accentName]
    // Status colours (phase 8): missing tracks in red, likely matches in amber; readable on both themes.
    readonly property color danger:     dark ? "#F0565C" : "#C42B2B"
    readonly property color warning:    dark ? "#E2B04A" : "#9A6A00"
    // Selected rows, chips and switches: a deep shade on dark, a pale tint on light (text stays readable).
    readonly property color accentSoft: softOf(accent)
    function softOf(c) { return dark ? Qt.darker(c, 3.8) : Qt.tint(c, "#BFFFFFFF") }

    // Shape
    readonly property int radiusSm: 4
    readonly property int radiusMd: 6
    readonly property int radiusLg: 12

    // Sizing ("Player.png": thin bottom row, thick seek bar)
    readonly property int barHeight: 36
    readonly property int seekHeight: 12
    readonly property int iconSize: 18
    readonly property int hitSize: 28
    readonly property int spacing: 8

    // Type
    readonly property string fontFamily: "Inter"
    readonly property int fontCaption: 11
    readonly property int fontBody: 13
    readonly property int fontHeader: 15
    readonly property int fontTitle: 20

    // Motion
    readonly property int fadeIn: 120
    readonly property int fadeOut: 200
    property int hideDelay: 2000    // Settings → Interface → Hide the controls after
}
