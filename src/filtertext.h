#pragma once

#include <QSet>
#include <QString>

#include "phoneticmodel.h"
#include "textinput.h"

// Character classes of keybr-unicode (whitespace.ts, diacritics.ts).
bool isControl(CodePoint codePoint);
bool isLinebreak(CodePoint codePoint);
bool isWhitespace(CodePoint codePoint);
bool isDiacritic(CodePoint codePoint);

// `expand` in keybr-unicode/lib/normalize.ts: the letters a look-alike spells
// out (an ellipsis is three dots), or an empty list.
std::vector<CodePoint> expandCodePoint(CodePoint codePoint);

// `filterText` in keybr-keyboard/lib/filter.ts: removes any character the
// keyboard cannot type, folds look-alikes to ones it can, and collapses
// whitespace to single spaces and newlines.
QString filterText(const QString &text, const QSet<CodePoint> &allowed);

// `Language.includes` in keybr-keyboard/lib/language.ts: whether a code point
// can be a letter of the language's script.
bool languageIncludes(const Language &language, CodePoint codePoint);

// `text.split(/\s+/)` as JavaScript reads `\s`, empty parts kept.
QStringList splitWhitespace(const QString &text);
