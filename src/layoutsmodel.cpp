#include "layoutsmodel.h"

#include <QPointF>
#include <QQmlEngine>

#include <algorithm>
#include <cmath>
#include <memory>

#include "keyboard.h"
#include "phoneticmodel.h"
#include "settingscatalog.h"

namespace {
constexpr double margin = 15, keySize = 40, keyGap = 2;

// `getShape` of stats.ts: the key of a code point, never for space.
const KeyShape *shapeOf(const Keyboard &keyboard, CodePoint codePoint) {
    if (codePoint == 0x20)
        return nullptr;
    const KeyCombo *combo = keyboard.getCombo(codePoint);
    return combo ? keyboard.getShape(combo->id) : nullptr;
}

QPointF centerOf(const KeyShape &shape) {
    return {margin + shape.x * keySize + shape.w * (keySize - keyGap) / 2,
            margin + shape.y * keySize + shape.h * (keySize - keyGap) / 2};
}

double ratio(double a, double b) { return a + b > 0 ? a / (a + b) : 0; }
} // namespace

void LayoutsModel::registerQmlType() { qmlRegisterType<LayoutsModel>("Omakeybr", 1, 0, "LayoutsModel"); }

QVariantList LayoutsModel::languages() const {
    QVariantList list;
    for (const Language &language : Language::all())
        list << QVariantMap{{"id", language.id}, {"name", SettingsCatalog::languageName(language.id)}};
    return list;
}

QString LayoutsModel::alphabet(const QString &languageId) const {
    const auto language = Language::find(languageId);
    const auto model = language ? PhoneticModel::load(*language) : nullptr;
    if (!model)
        return {};
    QString text;
    for (const Letter &letter : model->letters())
        text += letter.label;
    return text;
}

bool LayoutsModel::rightToLeft(const QString &languageId) const {
    const auto language = Language::find(languageId);
    return language && language->direction() == QLatin1String("rtl");
}

QVariantList LayoutsModel::layouts(const QString &languageId) const {
    QVariantList list;
    for (const Layout &layout : Layout::all())
        if (layout.language.id == languageId)
            list << QVariantMap{{"id", layout.id}, {"name", SettingsCatalog::layoutName(layout.name)}};
    return list;
}

QVariantMap LayoutsModel::stats(const QString &layoutId, const QString &languageId) const {
    const Layout *layout = Layout::find(layoutId);
    const auto language = Language::find(languageId);
    const auto model = language ? PhoneticModel::load(*language) : nullptr;
    if (!layout || !model)
        return {};
    const Keyboard keyboard = Keyboard::load(*layout);

    const auto ngram1 = model->table().ngram1();
    const auto ngram2 = model->table().ngram2();

    const auto inZone = [&](Zone zone) {
        double a = 0, b = 0;
        for (const auto &[codePoint, f] : ngram1)
            if (const KeyShape *shape = shapeOf(keyboard, codePoint))
                (shape->inZone(zone) ? a : b) += f;
        return ratio(a, b);
    };
    const auto switches = [&](std::optional<Zone> KeyShape::*part) {
        double a = 0, b = 0;
        for (const auto &pair : ngram2) {
            const KeyShape *s0 = shapeOf(keyboard, pair.first);
            const KeyShape *s1 = shapeOf(keyboard, pair.second);
            if (s0 && s1 && (s0->*part) && (s1->*part))
                ((s0->*part) != (s1->*part) ? a : b) += pair.frequency;
        }
        return ratio(a, b);
    };

    QVariantMap heatmap;
    for (const auto &[codePoint, f] : ngram1)
        heatmap.insert(QString::number(static_cast<uint>(codePoint)), f);

    // `TransitionsLayer`: the 100 most frequent pairs, scaled to 0..1, the
    // least frequent drawn first.
    struct Arc {
        QPointF from, to;
        double f;
    };
    std::vector<Arc> arcs;
    auto pairs = ngram2;
    // Stable, as the JavaScript sort is, so ties keep matrix order.
    std::stable_sort(pairs.begin(), pairs.end(), [](const auto &a, const auto &b) { return a.frequency > b.frequency; });
    if (pairs.size() > 100)
        pairs.resize(100);
    for (const auto &pair : pairs) {
        const KeyShape *s0 = shapeOf(keyboard, pair.first);
        const KeyShape *s1 = shapeOf(keyboard, pair.second);
        if (s0 && s1)
            arcs.push_back({centerOf(*s0), centerOf(*s1), pair.frequency});
    }
    double lo = INFINITY, hi = -INFINITY;
    for (const Arc &arc : arcs) {
        lo = std::min(lo, arc.f);
        hi = std::max(hi, arc.f);
    }
    for (Arc &arc : arcs)
        arc.f = hi > lo ? (arc.f - lo) / (hi - lo) : 0.5;
    std::stable_sort(arcs.begin(), arcs.end(), [](const Arc &a, const Arc &b) { return a.f < b.f; });
    QVariantList arcList;
    for (const Arc &arc : arcs)
        if (arc.from != arc.to)
            arcList << QVariantMap{{"x0", arc.from.x()}, {"y0", arc.from.y()}, {"x1", arc.to.x()}, {"y1", arc.to.y()}, {"f", arc.f}};

    double cols = 0;
    for (const KeyShape &shape : keyboard.shapes())
        cols = std::max(cols, shape.x + shape.w);

    return QVariantMap{{"homeRow", inZone(Zone::Home)},
            {"topRow", inZone(Zone::Top)},
            {"bottomRow", inZone(Zone::Bottom)},
            {"sameHand", 1 - switches(&KeyShape::hand)},
            {"sameFinger", 1 - switches(&KeyShape::finger)},
            {"heatmap", heatmap},
            {"arcs", arcList},
            {"frameWidth", margin * 2 + cols * keySize - keyGap}};
}
