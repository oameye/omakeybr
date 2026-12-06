#pragma once

#include <QString>

#include <optional>
#include <vector>

// Data-only id tables for the result file format: Layout.ALL in
// keybr-keyboard/lib/layout.ts and TextType.ALL in keybr-result/lib/texttype.ts.
struct LayoutId {
    const char *id;
    quint8 xid;
    const char *family;
};

const std::vector<LayoutId> &layoutIds();
std::optional<quint8> layoutXid(const QString &id);
QString layoutIdFromXid(quint8 xid); // Empty when unknown.
// The family of a layout id (qwerty, dvorak, ...); an unknown id is its own family.
QString layoutFamily(const QString &id);

std::optional<quint8> textTypeXid(const QString &id);
QString textTypeIdFromXid(quint8 xid); // Empty when unknown.
