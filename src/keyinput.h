#pragma once

#include <QHash>
#include <QString>
#include <QStringList>
#include <Qt>

#include "phoneticmodel.h"

class KeyEmulator;

// Turns the window's key events into what a text input understands, for the
// practice session and the typing test alike: the layout emulation of
// keybr-textinput-events, the held modifier keys that share a character's
// time (`TimeToType`), and the physical keys held down for the keyboard view.
class KeyInput {
public:
    struct Press {
        enum class Kind { Ignored, Append, DeleteChar, DeleteWord };
        Kind kind = Kind::Ignored;
        CodePoint codePoint = 0; // For Append.
        double timeToType = 0;   // For Append, milliseconds.
        bool depressedChanged = false;
        // An auto-repeat of a held key, which is swallowed without typing.
        bool repeat = false;

        // Whether the key was the text input's, as `Backend::keyPressed` returns.
        bool handled() const { return kind != Kind::Ignored || repeat; }
    };

    // The emulator is not owned and may be null, which types the character
    // the system reports.
    void setEmulator(const KeyEmulator *emulator) { m_emulator = emulator; }

    // `timeStamp` is the key's time in milliseconds. An auto-repeat is
    // ignored, as `handleKeyboard` in keybr-textinput-events does.
    Press press(int key, const QString &text, int modifiers, int nativeScanCode, double timeStamp,
                bool isAutoRepeat = false);
    // Returns whether the held physical keys changed.
    bool release(int key, int nativeScanCode, bool isAutoRepeat = false);
    bool releaseAll();
    // A character an input method made, such as a dead key and a letter
    // composed into one, typed with the time since the last character.
    Press commit(CodePoint codePoint, double timeStamp);

    // `TimeToType` in keybr-textinput-events/lib/timetotype.ts: a character
    // that took modifier keys gets its time shared among those presses.
    double measureTimeToType(double timeStamp);
    void forgetModifiers() { m_modifiersDown.clear(); }

    const QStringList &depressed() const { return m_depressed; }

private:
    const KeyEmulator *m_emulator = nullptr;
    QStringList m_depressed;
    // The code each native scan code pressed, since the code a press chose
    // from its text may differ from what a release could look up.
    QHash<int, QString> m_pressedCodes;
    QHash<int, double> m_modifiersDown; // Key to the time it went down.
    double m_lastInput = 0;
};
