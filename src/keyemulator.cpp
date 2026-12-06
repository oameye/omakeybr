// keybr-textinput-events/lib/emulation.ts
#include "keyemulator.h"

#include "scancodes.h"

namespace {

// The one code point of a typed text, if it is a printable character. Enter,
// Backspace and Tab arrive as control characters and are not lesson text.
std::optional<CodePoint> typedCodePoint(const QString &text) {
    const Word word = toWord(text);
    if (word.size() != 1 || word[0] < 0x20 || word[0] == 0x7f)
        return std::nullopt;
    return word[0];
}

} // namespace

Emulation KeyEmulator::mode() const { return m_keyboard->layout().emulate ? m_mode : Emulation::None; }

bool KeyEmulator::isTextInput(Qt::KeyboardModifiers modifiers) {
    return !(modifiers & (Qt::ControlModifier | Qt::AltModifier | Qt::MetaModifier));
}

KeyEmulator::Result KeyEmulator::process(unsigned nativeScanCode, Qt::KeyboardModifiers modifiers,
                                         const QString &text) const {
    Result result;
    result.code = ScanCodes::codeFromNativeScanCode(nativeScanCode);
    const bool textInput = isTextInput(modifiers);
    switch (mode()) {
    case Emulation::Forward: {
        // `fixKey`: a key the layout does not define types nothing.
        const KeyCharacters *characters = m_keyboard->getCharacters(result.code);
        if (characters != nullptr && textInput) {
            const KeyModifier level =
                keyModifierFrom(modifiers.testFlag(Qt::ShiftModifier), modifiers.testFlag(Qt::GroupSwitchModifier));
            result.codePoint = characters->codePoint(level);
        }
        break;
    }
    case Emulation::Reverse: {
        // `fixCode`: only a single UTF-16 unit is looked up, as upstream does.
        if (text.size() == 1) {
            if (const KeyCombo *combo = m_keyboard->getCombo(text.at(0).unicode()))
                result.code = combo->id;
        }
        if (textInput)
            result.codePoint = typedCodePoint(text);
        break;
    }
    case Emulation::None:
        if (textInput)
            result.codePoint = typedCodePoint(text);
        break;
    }
    return result;
}
