import QtQuick
import QtMultimedia

// keybr's keystroke sounds (keybr-textinput-sounds/lib/player.ts). It lives
// in a Loader that is only active while sounds are on, so Qt Multimedia
// never starts for someone who keeps them off.
Item {
    id: root
    property string soundTheme: "default"
    property real volume: 0.5
    // "all", "errorsonly" or "keysonly", as textInput.playSounds.
    property string mode: "all"

    readonly property var clickCounts: ({ "default": 1, "mechanical1": 9, "mechanical2": 5, "typewriter1": 9, "typewriter2": 9 })
    readonly property int clickCount: clickCounts[soundTheme] || 1

    function clickSource(i) {
        return soundTheme === "default" ? "qrc:/data/sounds/default-click.wav"
                                        : "qrc:/data/sounds/" + soundTheme + "-click" + (i + 1) + ".wav"
    }

    // 0 succeeded, 1 recovered, 2 failed, as Backend's feedback signal.
    function play(kind) {
        if (kind === 2) {
            if (mode === "all" || mode === "errorsonly")
                blip.play()
        } else if (mode === "all" || mode === "keysonly") {
            const effect = clicks.objectAt(Math.floor(Math.random() * clicks.count))
            if (effect)
                effect.play()
        }
    }

    SoundEffect { id: blip; source: "qrc:/data/sounds/blip.wav"; volume: root.volume }

    Instantiator {
        id: clicks
        model: root.clickCount
        delegate: SoundEffect {
            required property int index
            source: root.clickSource(index)
            volume: root.volume
        }
    }
}
