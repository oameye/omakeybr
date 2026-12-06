#pragma once

#include <QString>
#include <Qt>

#include <optional>

#include "keyboard.h"
#include "keyboardoptions.h"

// Layout emulation, keybr-textinput-events/lib/emulation.ts. keybr lets a
// user type on a keyboard whose layout differs from the one being practiced:
//
//   Forward  trusts the physical key and looks the character up in the
//            layout table, ignoring what the OS reports.
//   Reverse  trusts the character the OS reports and finds the physical key
//            of the layout that types it, undoing a hardware layout switch.
//   None     trusts both.
//
// Only layouts flagged `emulate` are emulated; the US layout is not, as it
// is what the OS reports anyway.
class KeyEmulator {
public:
    struct Result {
        // The physical key for the virtual keyboard: the real one, or for
        // Reverse the one the layout puts the typed character on. Empty if the
        // scan code has no name.
        QString code;
        // The character to append to the lesson, if the key typed one.
        std::optional<CodePoint> codePoint;
    };

    // The keyboard must outlive the emulator.
    KeyEmulator(const Keyboard *keyboard, Emulation mode) : m_keyboard(keyboard), m_mode(mode) {}

    // `emulateLayout`: None when the layout is not emulated.
    Emulation mode() const;

    // `nativeScanCode` is QKeyEvent::nativeScanCode(), `text` its text(). Shift
    // and AltGr (Qt::GroupSwitchModifier) pick the layout level; Control, Alt
    // and Meta make the press a shortcut, which types nothing.
    Result process(unsigned nativeScanCode, Qt::KeyboardModifiers modifiers, const QString &text) const;
    std::optional<CodePoint> translate(unsigned nativeScanCode, Qt::KeyboardModifiers modifiers,
                                       const QString &text) const {
        return process(nativeScanCode, modifiers, text).codePoint;
    }

    // `isTextInput` in modifiers.ts.
    static bool isTextInput(Qt::KeyboardModifiers modifiers);

private:
    const Keyboard *m_keyboard;
    Emulation m_mode;
};
