#pragma once

#include <QString>
#include <QStringList>
#include <QVariantMap>

#include <vector>

// One face of keybr's text fonts: keybr-themes/lib/fonts/index.ts (the list,
// names, weights, styles and scripts, imported into data/fonts/fonts.json by
// scripts/import-fonts) and keybr-textinput/lib/font.ts (`Font`).
struct TextFont {
    QString id;     // `${family}-${weight}-${style}`, what textDisplay.font stores.
    QString name;   // "Ubuntu Mono (Bold Italic)".
    QString family;
    int weight = 400;
    bool italic = false;
    QStringList fallbacks; // CSS generic families, or "whitespace".
    QStringList scripts;
    QStringList files; // The woff2 subsets under :/data/fonts/.

    // The family, then its fallbacks, as a QML `font.families`.
    QStringList families() const;
    // {id, name, family, families, weight, italic}, for QML.
    QVariantMap toMap() const;
};

class TextFonts {
public:
    // Registers every bundled font file with QFontDatabase, once, and returns
    // how many files Qt accepted. Needs a QGuiApplication.
    static int load();
    // Open Sans, keybr's interface font.
    static QString interfaceFamily();

    // `Font.ALL`, in upstream order.
    static const std::vector<TextFont> &all();
    // `Font.default`: Ubuntu Mono.
    static const TextFont &defaultFont();
    // The font with this id, or null.
    static const TextFont *byId(const QString &id);
    // `Font.select`: the fonts that cover the script, in `all()` order.
    static std::vector<const TextFont *> select(const QString &script);
    // `Font.find`: the font itself when the selection has it, else the first of the selection.
    static const TextFont &find(const std::vector<const TextFont *> &fonts, const TextFont &font);
    // What a stored id and a language's script make: an unknown id reads as
    // the default font, then `find` over `select`.
    static const TextFont &resolve(const QString &storedId, const QString &script);
};
