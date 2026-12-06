#pragma once

#include <QObject>
#include <QString>
#include <QVariantList>
#include <QVariantMap>

// What keybr's layouts page computes (page-layouts, KeyFrequencyHeatmap.tsx):
// the layouts of a language and, for each, how a language's letters and letter
// pairs fall on the keyboard.
class LayoutsModel : public QObject {
    Q_OBJECT

public:
    explicit LayoutsModel(QObject *parent = nullptr) : QObject(parent) {}
    static void registerQmlType();

    // [{id, name}] for the languages offered in settings, in upstream order.
    Q_INVOKABLE QVariantList languages() const;
    // The language's letters as the model lists them, and its layouts as [{id, name}].
    Q_INVOKABLE QString alphabet(const QString &languageId) const;
    Q_INVOKABLE bool rightToLeft(const QString &languageId) const;
    Q_INVOKABLE QVariantList layouts(const QString &languageId) const;
    // `computeStats` of keyboard stats.ts, as fractions, plus the inputs of the
    // heatmap and transitions layers: "heatmap" is counts per code point for
    // KeyboardView, "arcs" the 100 most frequent letter pairs on different
    // keys as {x0, y0, x1, y1, f} in the keyboard's frame units, f from 0 to 1,
    // least frequent first, and "frameWidth" the width of that frame.
    Q_INVOKABLE QVariantMap stats(const QString &layoutId, const QString &languageId) const;
};
