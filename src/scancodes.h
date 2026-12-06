#pragma once

#include <QString>

// Physical keys, named as `KeyboardEvent.code` and keybr's geometries name
// them ("KeyA", "Digit1", "IntlBackslash", ...). On Linux Qt reports
// QKeyEvent::nativeScanCode() as the XKB keycode, which is the evdev code
// plus 8, on Wayland and on X11 alike.
namespace ScanCodes {

constexpr unsigned xkbOffset = 8;

// "" for a key without a name here.
QString codeFromEvdev(unsigned evdev);
// 0 for an unknown name.
unsigned evdevFromCode(const QString &code);

QString codeFromNativeScanCode(unsigned nativeScanCode);
// 0 for an unknown name.
unsigned nativeScanCodeFromCode(const QString &code);

} // namespace ScanCodes
