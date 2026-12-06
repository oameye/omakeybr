#pragma once

#include <QJsonObject>

// The compiled-in data/keyboard.json that scripts/import-keybr.py writes from
// keybr-keyboard: languages, layouts, geometries and the diacritics table.
// Parsed once on first use; empty if the resource is missing.
namespace KeyboardData {
const QJsonObject &root();
}
