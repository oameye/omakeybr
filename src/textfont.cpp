#include "textfont.h"

#include <QFile>
#include <QFontDatabase>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>

#include <algorithm>

namespace {

// `fontName` of keybr-themes/lib/fonts/index.ts.
QString faceName(const QString &family, int weight, bool italic) {
    QString w;
    switch (weight) {
    case 100: w = QStringLiteral("Thin"); break;
    case 200: w = QStringLiteral("Extra Light"); break;
    case 300: w = QStringLiteral("Light"); break;
    case 500: w = QStringLiteral("Medium"); break;
    case 600: w = QStringLiteral("Semi Bold"); break;
    case 700: w = QStringLiteral("Bold"); break;
    case 800: w = QStringLiteral("Extra Bold"); break;
    case 900: w = QStringLiteral("Black"); break;
    default: break; // 400, Regular.
    }
    const QString s = italic ? QStringLiteral("Italic") : QString();
    if (w.isEmpty() && s.isEmpty())
        return family;
    if (w.isEmpty())
        return QStringLiteral("%1 (%2)").arg(family, s);
    if (s.isEmpty())
        return QStringLiteral("%1 (%2)").arg(family, w);
    return QStringLiteral("%1 (%2 %3)").arg(family, w, s);
}

QStringList strings(const QJsonValue &value) {
    QStringList out;
    for (const QJsonValue &v : value.toArray())
        out << v.toString();
    return out;
}

const std::vector<TextFont> &table() {
    static const std::vector<TextFont> fonts = [] {
        std::vector<TextFont> out;
        QFile file(QStringLiteral(":/data/fonts/fonts.json"));
        if (!file.open(QIODevice::ReadOnly))
            return out;
        for (const QJsonValue &value : QJsonDocument::fromJson(file.readAll()).array()) {
            const QJsonObject o = value.toObject();
            TextFont font;
            font.family = o["family"].toString();
            font.weight = o["weight"].toInt();
            font.italic = o["style"].toString() == QLatin1String("italic");
            font.id = QStringLiteral("%1-%2-%3").arg(font.family).arg(font.weight).arg(o["style"].toString());
            font.name = faceName(font.family, font.weight, font.italic);
            font.fallbacks = strings(o["fallbacks"]);
            font.scripts = strings(o["scripts"]);
            font.files = strings(o["files"]);
            out.push_back(std::move(font));
        }
        return out;
    }();
    return fonts;
}

} // namespace

QStringList TextFont::families() const { return QStringList{family} + fallbacks; }

QVariantMap TextFont::toMap() const {
    return {{"id", id},         {"name", name},     {"family", family},
            {"families", families()}, {"weight", weight}, {"italic", italic}};
}

int TextFonts::load() {
    static const int loaded = [] {
        int count = 0;
        QStringList seen;
        auto add = [&](const QString &name) {
            if (seen.contains(name))
                return;
            seen << name;
            if (QFontDatabase::addApplicationFont(QStringLiteral(":/data/fonts/") + name) >= 0)
                ++count;
        };
        for (const TextFont &font : table())
            for (const QString &name : font.files)
                add(name);
        add(QStringLiteral("whitespace-em1000.woff2"));
        return count;
    }();
    return loaded;
}

QString TextFonts::interfaceFamily() { return QStringLiteral("Open Sans"); }

const std::vector<TextFont> &TextFonts::all() { return table(); }

const TextFont &TextFonts::defaultFont() {
    static const TextFont fallback;
    const auto it = std::find_if(table().begin(), table().end(),
                                 [](const TextFont &f) { return f.name == QLatin1String("Ubuntu Mono"); });
    if (it != table().end())
        return *it;
    return table().empty() ? fallback : table().front();
}

const TextFont *TextFonts::byId(const QString &id) {
    const auto it = std::find_if(table().begin(), table().end(), [&](const TextFont &f) { return f.id == id; });
    return it == table().end() ? nullptr : &*it;
}

std::vector<const TextFont *> TextFonts::select(const QString &script) {
    std::vector<const TextFont *> out;
    for (const TextFont &font : table())
        if (font.scripts.contains(script))
            out.push_back(&font);
    return out;
}

const TextFont &TextFonts::find(const std::vector<const TextFont *> &fonts, const TextFont &font) {
    if (std::find(fonts.begin(), fonts.end(), &font) != fonts.end() || fonts.empty())
        return font;
    return *fonts.front();
}

const TextFont &TextFonts::resolve(const QString &storedId, const QString &script) {
    const TextFont *stored = byId(storedId);
    return find(select(script), stored ? *stored : defaultFont());
}
