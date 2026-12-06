#include "backend.h"

#include <QDateTime>
#include <QVariantMap>

#include <algorithm>

namespace {

// The characters an en-us keyboard types; layouts arrive with phase 4.
QSet<CodePoint> usKeyboard() {
    QSet<CodePoint> set;
    for (CodePoint c = 0x20; c <= 0x7e; ++c)
        set.insert(c);
    return set;
}

bool isModifier(int key) {
    return key == Qt::Key_Shift || key == Qt::Key_Alt || key == Qt::Key_AltGr || (key >= Qt::Key_Dead_Grave && key <= Qt::Key_Dead_Longsolidusoverlay);
}

bool isDead(int key) { return key >= Qt::Key_Dead_Grave && key <= Qt::Key_Dead_Longsolidusoverlay; }

} // namespace

Backend::Backend(QObject *parent, std::optional<double> seed) : QObject(parent) {
    m_clock.start();
    m_clockBase = static_cast<double>(QDateTime::currentMSecsSinceEpoch());
    m_rng = std::make_unique<Lcg>(seed.value_or(m_clockBase));

    const Language language{"en"};
    auto model = PhoneticModel::load(language);
    if (!model) {
        m_error = tr("The English language model is missing from this build.");
        m_input = std::make_unique<TextInput>(QString(), m_inputSettings);
        return;
    }
    m_lesson = std::make_unique<GuidedLesson>(m_settings, model, loadWordList(language.id), usKeyboard());
    m_keyStats = KeyStatsMap(m_lesson->letters());
    m_lessonKeys = m_lesson->update(m_keyStats);
    nextLesson();
}

double Backend::now() const { return m_clockBase + static_cast<double>(m_clock.nsecsElapsed()) / 1e6; }

QList<int> Backend::chars() const {
    // Packed as code point << 3 | attribute, so a keystroke repaints from
    // one small list rather than a list of maps.
    QList<int> out;
    for (const Char &c : m_input->chars())
        out << static_cast<int>(c.codePoint << 3 | static_cast<int>(c.attr));
    return out;
}

QVariantList Backend::lessonKeys() const {
    QVariantList out;
    for (const LessonKey &k : m_lessonKeys.keys()) {
        out << QVariantMap{{"label", k.letter.label},
                           {"included", k.included},
                           {"focused", k.focused},
                           {"forced", k.forced},
                           {"confidence", k.confidence.value_or(-1)},
                           {"bestConfidence", k.bestConfidence.value_or(-1)}};
    }
    return out;
}

QString Backend::focusedLetter() const {
    const LessonKey *k = m_lessonKeys.focused();
    return k ? k->letter.label : QString();
}

double Backend::focusedConfidence() const {
    const LessonKey *k = m_lessonKeys.focused();
    return k ? k->bestConfidence.value_or(0) : 1;
}

int Backend::includedCount() const { return static_cast<int>(m_lessonKeys.included().size()); }

double Backend::lastSpeed() const { return m_results.empty() ? 0 : m_results.back().speed(); }
double Backend::lastAccuracy() const { return m_results.empty() ? 0 : m_results.back().accuracy(); }
double Backend::lastScore() const { return m_results.empty() ? 0 : m_results.back().score(); }

namespace {
// The last lesson against the average of all before it, as keybr shows it.
template <typename F>
double delta(const std::vector<Result> &results, F value) {
    if (results.size() < 2)
        return 0;
    double sum = 0;
    for (size_t i = 0; i + 1 < results.size(); ++i)
        sum += value(results[i]);
    return value(results.back()) - sum / static_cast<double>(results.size() - 1);
}
} // namespace

double Backend::speedDelta() const { return delta(m_results, [](const Result &r) { return r.speed(); }); }
double Backend::accuracyDelta() const { return delta(m_results, [](const Result &r) { return r.accuracy(); }); }
double Backend::scoreDelta() const { return delta(m_results, [](const Result &r) { return r.score(); }); }

double Backend::topSpeed() const {
    double top = 0;
    for (const Result &r : m_results)
        top = std::max(top, r.speed());
    return top;
}

double Backend::averageSpeed() const {
    if (m_results.empty())
        return 0;
    double sum = 0;
    for (const Result &r : m_results)
        sum += r.speed();
    return sum / static_cast<double>(m_results.size());
}

double Backend::measureTimeToType(double timeStamp) {
    // `TimeToType` in keybr-textinput-events/lib/timetotype.ts: a character
    // that took modifier keys gets its time shared among those presses.
    const auto held = static_cast<double>(m_modifiersDown.size());
    m_modifiersDown.clear();
    const double duration = timeStamp - m_lastInput;
    m_lastInput = timeStamp;
    return duration / (held + 1);
}

bool Backend::keyPressed(int key, const QString &text, int modifiers) {
    if (!m_lesson)
        return false;
    if (isModifier(key)) {
        m_modifiersDown.insert(key, now());
        return false;
    }
    if (modifiers & (Qt::ControlModifier | Qt::MetaModifier)) {
        if (key == Qt::Key_Backspace && (modifiers & Qt::ControlModifier)) {
            m_input->clearWord();
            emit textChanged();
            return true;
        }
        return false;
    }
    if (key == Qt::Key_Backspace) {
        m_input->clearChar();
        emit textChanged();
        return true;
    }
    if (key == Qt::Key_Return || key == Qt::Key_Enter) {
        input(now(), 0x20);
        return true;
    }
    const QList<uint> ucs4 = text.toUcs4();
    if (ucs4.size() != 1 || ucs4.first() < 0x20 || ucs4.first() == 0x7f)
        return false;
    input(now(), ucs4.first());
    return true;
}

void Backend::keyReleased(int key) {
    const auto it = m_modifiersDown.constFind(key);
    if (it == m_modifiersDown.constEnd())
        return;
    if (isDead(key))
        m_lastInput = it.value();
    m_modifiersDown.remove(key);
}

void Backend::input(double timeStamp, CodePoint codePoint) {
    const double timeToType = measureTimeToType(timeStamp);
    m_input->appendChar(timeStamp, codePoint, timeToType);
    emit textChanged();
    if (m_input->completed())
        finishLesson(timeStamp);
}

void Backend::typeForTest(const QString &text, double interval) {
    double t = now();
    for (uint c : text.toUcs4()) {
        t += interval;
        input(t, c);
    }
}

void Backend::finishLesson(double timeStamp) {
    const Result result =
        Result::fromStats(m_layout, "generated", std::floor(timeStamp), makeStats(m_input->steps()));
    if (result.validate())
        addResult(result);
    nextLesson();
}

void Backend::addResult(const Result &result) {
    QSet<CodePoint> before;
    for (const LessonKey &k : m_lessonKeys.included())
        before.insert(k.letter.codePoint);
    m_results.push_back(result);
    m_keyStats.append(result);
    m_lessonKeys = m_lesson->update(m_keyStats);
    for (const LessonKey &k : m_lessonKeys.included())
        if (!before.contains(k.letter.codePoint))
            emit newLetter(k.letter.label);
    emit statsChanged();
    emit lessonChanged();
}

void Backend::resetLesson() {
    if (!m_lesson)
        return;
    m_input->reset();
    emit textChanged();
}

void Backend::skipLesson() {
    if (m_lesson)
        nextLesson();
}

void Backend::nextLesson() {
    m_input = std::make_unique<TextInput>(m_lesson->generate(m_lessonKeys, *m_rng), m_inputSettings);
    m_modifiersDown.clear();
    emit textChanged();
}
