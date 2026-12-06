#include "keyinput.h"

#include "keyemulator.h"

namespace {

bool isDead(int key) { return key >= Qt::Key_Dead_Grave && key <= Qt::Key_Dead_Longsolidusoverlay; }

bool isModifier(int key) {
    return key == Qt::Key_Shift || key == Qt::Key_Alt || key == Qt::Key_AltGr || isDead(key);
}

} // namespace

double KeyInput::measureTimeToType(double timeStamp) {
    const auto held = static_cast<double>(m_modifiersDown.size());
    m_modifiersDown.clear();
    const double duration = timeStamp - m_lastInput;
    m_lastInput = timeStamp;
    return duration / (held + 1);
}

KeyInput::Press KeyInput::press(int key, const QString &text, int modifiers, int nativeScanCode, double timeStamp,
                            bool isAutoRepeat) {
    Press out;
    if (isAutoRepeat) {
        out.repeat = true;
        return out;
    }
    // The physical key, for the virtual keyboard, and the character the
    // layout emulation makes of it (keybr-textinput-events/lib/emulation.ts).
    std::optional<CodePoint> typed;
    if (nativeScanCode > 0 && m_emulator) {
        const KeyEmulator::Result r = m_emulator->process(static_cast<unsigned>(nativeScanCode),
                                                          Qt::KeyboardModifiers(modifiers), text);
        m_pressedCodes.insert(nativeScanCode, r.code);
        if (!r.code.isEmpty() && !m_depressed.contains(r.code)) {
            m_depressed << r.code;
            out.depressedChanged = true;
        }
        typed = r.codePoint;
    } else if (const QList<uint> ucs4 = text.toUcs4(); ucs4.size() == 1) {
        typed = ucs4.first();
    }
    if (isModifier(key)) {
        m_modifiersDown.insert(key, timeStamp);
        return out;
    }
    if (modifiers & (Qt::ControlModifier | Qt::MetaModifier)) {
        if (key == Qt::Key_Backspace && (modifiers & Qt::ControlModifier))
            out.kind = Press::Kind::DeleteWord;
        return out;
    }
    if (key == Qt::Key_Backspace) {
        out.kind = Press::Kind::DeleteChar;
        return out;
    }
    if (key == Qt::Key_Return || key == Qt::Key_Enter)
        typed = 0x20;
    if (!typed || *typed < 0x20 || *typed == 0x7f)
        return out;
    out.kind = Press::Kind::Append;
    out.codePoint = *typed;
    out.timeToType = measureTimeToType(timeStamp);
    return out;
}

bool KeyInput::release(int key, int nativeScanCode, bool isAutoRepeat) {
    if (isAutoRepeat)
        return false;
    bool changed = false;
    if (nativeScanCode > 0 && m_emulator) {
        // Release what the press chose; reverse emulation remaps the code by
        // the typed text, which a release does not carry.
        const QString code = m_pressedCodes.take(nativeScanCode);
        changed = m_depressed.removeAll(code) > 0;
    }
    const auto it = m_modifiersDown.constFind(key);
    if (it == m_modifiersDown.constEnd())
        return changed;
    if (isDead(key))
        m_lastInput = it.value();
    m_modifiersDown.remove(key);
    return changed;
}

KeyInput::Press KeyInput::commit(CodePoint codePoint, double timeStamp) {
    Press out;
    if (codePoint < 0x20 || codePoint == 0x7f)
        return out;
    out.kind = Press::Kind::Append;
    out.codePoint = codePoint;
    out.timeToType = measureTimeToType(timeStamp);
    return out;
}

bool KeyInput::releaseAll() {
    m_modifiersDown.clear();
    m_pressedCodes.clear();
    if (m_depressed.isEmpty())
        return false;
    m_depressed.clear();
    return true;
}
