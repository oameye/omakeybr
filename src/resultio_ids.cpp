#include "resultio_ids.h"

#include <algorithm>

// Layout.ALL in keybr-keyboard/lib/layout.ts, listing only what result files
// need: the id, the byte stored in a record, and the family results group by.
// Keep the order and values: a record written with one xid must read back
// as the same layout on keybr.com.
const std::vector<LayoutId> &layoutIds() {
    static const std::vector<LayoutId> table = {
    {"en-us", 0x10, "qwerty"},
    {"en-dvorak", 0x18, "dvorak"},
    {"en-dvorak-prog", 0x15, "dvorak"},
    {"en-colemak", 0x19, "colemak"},
    {"en-colemak-dh", 0x1b, "colemak-dh"},
    {"en-colemak-dh-wide", 0x1f, "colemak-dh-wide"},
    {"en-colemak-dh-iso", 0x16, "colemak-dh-iso"},
    {"en-colemak-dh-iso-wide", 0x17, "colemak-dh-iso-wide"},
    {"en-colemak-dh-matrix", 0x1c, "colemak-dh-matrix"},
    {"en-workman", 0x1a, "workman"},
    {"en-canary", 0x1e, "canary"},
    {"en-canary-matrix", 0x1d, "canary-matrix"},
    {"en-nerps", 0x93, "nerps"},
    {"en-nerps-matrix", 0x94, "nerps-matrix"},
    {"en-night-matrix", 0xa9, "night"},
    {"en-hands-down-neu", 0x95, "hands-down-neu"},
    {"en-hands-down-promethium", 0xa3, "en-hands-down-promethium"},
    {"en-hands-down-promethium-inverted", 0xaf, "en-hands-down-promethium"},
    {"en-sturdy", 0x96, "sturdy"},
    {"en-norman", 0x8b, "norman"},
    {"en-halmak", 0x8c, "halmak"},
    {"en-engram", 0x92, "en-engram"},
    {"en-gallium", 0xa1, "gallium"},
    {"en-gallium-matrix", 0xa2, "gallium-matrix"},
    {"en-gallium-nl", 0xb0, "gallium-nl"},
    {"en-graphite", 0x99, "en-graphite"},
    {"en-graphite-angle-kp", 0xad, "en-graphite-angle-kp"},
    {"en-aptv3", 0xa4, "en-aptv3"},
    {"en_focal", 0xa5, "focal"},
    {"en-enthium-v6", 0xa8, "enthium"},
    {"en-enthium-v10", 0xb8, "enthium"},
    {"en-enthium-v11", 0xb9, "enthium"},
    {"en-enthium-v13", 0xba, "enthium"},
    {"en-enthium-v14", 0xbb, "enthium"},
    {"en-kuntem", 0xae, "kuntem"},
    {"en-uk", 0x11, "qwerty"},
    {"en-jp", 0x12, "qwerty"},
    {"en-mtgap", 0xaa, "MTGAP"},
    {"el-gr", 0x83, "greek"},
    {"br-chwerty-maths", 0xb1, "chwerty"},
    {"cs-cz", 0x81, "qwertz"},
    {"da-dk", 0xa7, "qwerty"},
    {"de-de", 0x20, "qwertz"},
    {"de-ch", 0x21, "qwertz"},
    {"de-neo-2", 0x22, "de-neo-2"},
    {"de-bone", 0x23, "de-bone"},
    {"de-mine", 0x24, "de-mine"},
    {"de-noted", 0x25, "de-noted"},
    {"de-cmos", 0x26, "de-cmos"},
    {"de-adnw-but-xcv", 0xa6, "de-adnw"},
    {"fi-fi", 0x4a, "qwerty"},
    {"fr-fr", 0x30, "azerty"},
    {"fr-ca", 0x31, "qwerty"},
    {"fr-ch", 0x32, "qwertz"},
    {"fr-bepo", 0x33, "fr-bepo"},
    {"fr-ergol", 0x34, "fr-ergol"},
    {"fr-ergopti", 0x37, "fr-ergopti"},
    {"fr-erglace", 0x36, "fr-erglace"},
    {"fr-optimot-ergo", 0x35, "fr-optimot-ergo"},
    {"he-il", 0x84, "hebrew"},
    {"he-il-arkn", 0x90, "hebrew-arkn"},
    {"hu-hu", 0x87, "qwertz"},
    {"hy-am-phonetic", 0xbc, "hy-am-phonetic"},
    {"hy-am-typewriter", 0xbd, "hy-am-typewriter"},
    {"hy-am-eastern", 0xbe, "hy-am-eastern"},
    {"it-it", 0x40, "qwerty"},
    {"ja-jp", 0xb0, "ja-jp"},
    {"lt-lt", 0x48, "lt-lt"},
    {"lv-lv", 0x49, "lv-lv"},
    {"nb-no", 0x88, "qwerty"},
    {"nb-no-dvorak", 0x9f, "dvorak"},
    {"nb-no-kvikk", 0x9d, "kvikk"},
    {"nb-no-skarp", 0x9e, "skarp"},
    {"nl-nl", 0x85, "qwerty"},
    {"nl-be", 0x86, "azerty"},
    {"es-es", 0x50, "qwerty"},
    {"es-mx", 0x97, "qwerty"},
    {"es-dvorak", 0xab, "dvorak"},
    {"es-latam-dvorak", 0xac, "dvorak"},
    {"et-ee", 0x4b, "qwerty"},
    {"pl-pl", 0x58, "qwerty"},
    {"pl-fwyr", 0x98, "fwyr"},
    {"pt-br", 0x60, "qwerty"},
    {"pt-pt", 0x62, "qwerty"},
    {"be-by", 0x74, "йцукен"},
    {"sl-si", 0x82, "qwertz"},
    {"sv-se", 0x80, "qwerty"},
    {"uk-ua", 0x78, "йцукен"},
    {"ru-ru", 0x70, "йцукен"},
    {"ru-statica-3x5", 0x71, "statica"},
    {"tr-tr-q", 0x89, "qwerty"},
    {"tr-tr-f", 0x8a, "tr-tr-f"},
    {"ar-sa", 0x8d, "arabic"},
    {"ar-sa-102", 0x8e, "arabic"},
    {"fa-ir", 0x91, "persian"},
    {"fa-ir-legacy", 0x8f, "persian"},
    {"th-th", 0x9a, "th-th"},
    {"th-th-pat", 0x9b, "th-th-pat"},
    {"th-th-man", 0x9c, "th-th-man"},
    {"ro-ro", 0xa0, "qwerty"},
    };
    return table;
}

std::optional<quint8> layoutXid(const QString &id) {
    const auto &table = layoutIds();
    const auto it = std::find_if(table.begin(), table.end(), [&](const LayoutId &l) { return id == QLatin1String(l.id); });
    if (it == table.end())
        return std::nullopt;
    return it->xid;
}

QString layoutIdFromXid(quint8 xid) {
    const auto &table = layoutIds();
    const auto it = std::find_if(table.begin(), table.end(), [&](const LayoutId &l) { return l.xid == xid; });
    return it == table.end() ? QString() : QString::fromLatin1(it->id);
}

QString layoutFamily(const QString &id) {
    const auto &table = layoutIds();
    const auto it = std::find_if(table.begin(), table.end(), [&](const LayoutId &l) { return id == QLatin1String(l.id); });
    return it == table.end() ? id : QString::fromLatin1(it->family);
}

// TextType.ALL in keybr-result/lib/texttype.ts.
static const struct {
    const char *id;
    quint8 xid;
} textTypes[] = {{"generated", 1}, {"natural", 2}, {"numbers", 3}, {"code", 4}};

std::optional<quint8> textTypeXid(const QString &id) {
    for (const auto &t : textTypes)
        if (id == QLatin1String(t.id))
            return t.xid;
    return std::nullopt;
}

QString textTypeIdFromXid(quint8 xid) {
    for (const auto &t : textTypes)
        if (t.xid == xid)
            return QString::fromLatin1(t.id);
    return QString();
}
