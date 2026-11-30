# Visualisations

A visualisation is the scene that fills the now-playing screen while music plays. Two come with VLCx:

- **Aurora:** northern lights hanging below the top bar.
- **Flames:** blue flames burning up from the bottom of the screen, with smoke and sparks rising from them. They burn behind the control bar and keep burning when it hides.

You choose one, or *None, just the cover*, from the **✦ menu at the top right of the now-playing screen**, or in *Settings → Interface → Visualisation*. With a visualisation, the song moves to a small card at the lower left, above the play bar.

## Adding your own

More can be added without rebuilding VLCx: they're plain QML files in a **visualisations folder**.

| System | Folder |
|---|---|
| Linux | `~/.local/share/VLCx/VLCx/visualisations/`, and `/usr/share/vlcx/visualisations/` for a package |
| Windows | `%APPDATA%\VLCx\VLCx\visualisations\`, and `visualisations\` beside `vlcx.exe` |
| Android | Not yet (the folder is inside VLCx's private storage) |

*Open visualisations folder* in the ✦ menu creates your folder (with a short README) and opens it.

Each visualisation is either:

- **one file**, `Name.qml`; or
- **a folder**, `Name/`, with `main.qml` inside, plus anything it uses (other `.qml` files, images, shaders).

Add `Name.json` (or `Name/visualisation.json`) to give it a nicer name and a description:

```json
{ "name": "Star field", "description": "Stars flying out of the middle of the screen." }
```

Without one, the name comes from the file: `night_rain.qml` is shown as *Night rain*. If your folder and the shared one both have a visualisation of the same name, yours is used.

After adding or editing one, choose **Reload visualisations** in the ✦ menu. VLCx reads the folders again and loads fresh copies of the files, with no restart. The new ones appear in the menu after Aurora and Flames.

## What VLCx gives it

The root item fills the now-playing screen, from below the top bar to the bottom edge of the window, behind the control bar. VLCx sets these properties **if the root item declares them** (all optional):

| Property | Type | What it is |
|---|---|---|
| `level` | `real` | The music's loudness right now, 0–1, about 20 times a second. Rises and falls with the beat. |
| `playing` | `bool` | True while the screen is shown and the music plays. Stop animating when it's false. |
| `title`, `artist`, `album` | `string` | The song. |
| `art` | `string` | The cover's address, or `""`. |

Anything from QtQuick works: `Canvas`, `ShaderEffect`, `ParticleSystem` (if Qt's particles module is installed), `Image`, animations. Keep the lower left fairly calm, since the song's card sits there, and keep the cost low: it runs while music plays.

If a file doesn't load (a typo, a missing import), the menu still lists it and the screen stays empty behind the card. Run VLCx from a terminal to see QML's error message.

## An example

[examples/Starfield.qml](visualisations/examples/Starfield.qml) is a star field that speeds up with the music. Copy it and [examples/Starfield.json](visualisations/examples/Starfield.json) into your visualisations folder, then choose *Reload visualisations*:

```bash
mkdir -p ~/.local/share/VLCx/VLCx/visualisations
```

```bash
cp docs/visualisations/examples/Starfield.* ~/.local/share/VLCx/VLCx/visualisations/
```

The bones of one:

```qml
import QtQuick

Item {
    property real level: 0
    property bool playing: false

    Rectangle {
        anchors.centerIn: parent
        width: 80 + parent.level * 300
        height: width
        radius: width / 2
        color: "#3D7BFF"
        opacity: 0.25 + parent.level * 0.6
        Behavior on width { NumberAnimation { duration: 80 } }
    }
}
```

## Built-in ones (for developers)

Aurora and Flames are C++ items (`src/visual/Aurora`, `src/visual/BlueFlames`), drawn on the CPU at low resolution and scaled up smoothly. `src/visual/Visualisations` lists the built-ins and scans the folders; `qml/controls/NowPlaying.qml` shows the chosen one, loading folder ones with a `Loader`. Their ids are `aurora`, `flames` and `ext:<Name>`, as saved in the `interface_scene` setting.
