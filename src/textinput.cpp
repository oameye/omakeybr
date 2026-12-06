#include "textinput.h"

#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>

#include <cmath>
#include <unordered_map>

namespace {
constexpr int recoverBufferLength = 3;
constexpr int garbageBufferLength = 10;
constexpr CodePoint space = 0x20;

const std::unordered_map<CodePoint, CodePoint> &replaceMap() {
    static const std::unordered_map<CodePoint, CodePoint> map = [] {
        std::unordered_map<CodePoint, CodePoint> m;
        QFile file(":/data/unicode.json");
        if (file.open(QIODevice::ReadOnly)) {
            const QJsonObject replace = QJsonDocument::fromJson(file.readAll()).object().value("replace").toObject();
            for (auto it = replace.begin(); it != replace.end(); ++it)
                m[static_cast<CodePoint>(it.key().toUInt())] = static_cast<CodePoint>(it.value().toInt());
        }
        return m;
    }();
    return map;
}

// JavaScript's Math.round: halves round up, toward positive infinity.
int jsRound(double v) { return static_cast<int>(std::floor(v + 0.5)); }
} // namespace

CodePoint normalizeCodePoint(CodePoint codePoint) {
    const auto it = replaceMap().find(codePoint);
    return it == replaceMap().end() ? codePoint : it->second;
}

bool validateSample(const Sample &sample) {
    // Faster than 1500 CPM or slower than 5 CPM is noise.
    return sample.timeToType <= 0 || (sample.timeToType >= 40 && sample.timeToType <= 12000);
}

Histogram::Histogram(std::vector<Sample> samples) {
    for (const Sample &s : samples)
        m_samples[s.codePoint] = s;
}

Histogram Histogram::fromSteps(const std::vector<Step> &steps) {
    struct Acc {
        int hit = 0, miss = 0, count = 0;
        double time = 0;
    };
    std::map<CodePoint, Acc> acc;
    for (const Step &s : steps) {
        Acc &a = acc[s.codePoint];
        a.hit += 1;
        if (s.typo) {
            a.miss += 1;
        } else if (s.timeToType > 0) {
            a.time += s.timeToType;
            a.count += 1;
        }
    }
    std::vector<Sample> samples;
    for (const auto &[codePoint, a] : acc) {
        const Sample sample{codePoint, a.hit, a.miss, a.time > 0 && a.count > 0 ? jsRound(a.time / a.count) : 0};
        if (validateSample(sample))
            samples.push_back(sample);
    }
    return Histogram(std::move(samples));
}

const Sample *Histogram::get(CodePoint codePoint) const {
    const auto it = m_samples.find(codePoint);
    return it == m_samples.end() ? nullptr : &it->second;
}

bool Histogram::validate() const {
    if (m_samples.size() < 3)
        return false;
    for (const auto &[c, s] : m_samples)
        if (!validateSample(s))
            return false;
    return true;
}

Stats makeStats(const std::vector<Step> &steps) {
    Stats stats;
    if (steps.size() < 2)
        return stats;
    stats.length = static_cast<int>(steps.size());
    stats.time = jsRound(steps.back().timeStamp - steps.front().timeStamp);
    stats.speed = stats.time > 0 ? stats.length / (stats.time / 1000.0) * 60 : 0;
    for (const Step &s : steps)
        if (s.typo)
            ++stats.errors;
    stats.accuracy = static_cast<double>(stats.length - stats.errors) / stats.length;
    // The first keystroke only starts the clock, so its time is not a sample.
    stats.histogram = Histogram::fromSteps(std::vector<Step>(steps.begin() + 1, steps.end()));
    return stats;
}

TextInput::TextInput(const QString &text, TextInputSettings settings, QList<int> classes)
    : m_text(text), m_settings(settings), m_classes(std::move(classes)) {
    for (uint c : text.toUcs4())
        m_chars.push_back(static_cast<CodePoint>(c));
    reset();
}

void TextInput::reset() {
    m_typed.clear();
    m_steps.clear();
    m_garbage.clear();
    m_typo = false;
    finish(Feedback::Succeeded);
}

Feedback TextInput::clearChar() {
    if (!m_garbage.empty())
        m_garbage.pop_back();
    m_typo = true;
    return finish(Feedback::Succeeded);
}

Feedback TextInput::clearWord() {
    m_garbage.clear();
    while (pos() > 0 && at(pos() - 1) != space) {
        m_typed.pop_back();
        m_steps.pop_back();
    }
    m_typo = true;
    return finish(Feedback::Succeeded);
}

Feedback TextInput::appendChar(double timeStamp, CodePoint codePoint, double timeToType) {
    if (completed())
        return Feedback::Succeeded;
    const CodePoint expected = at(pos());
    if (expected != space && codePoint == space) {
        if (m_settings.spaceSkipsWords && ((pos() > 0 && at(pos() - 1) != space) || m_typo)) {
            skipWord(timeStamp);
            return finish(Feedback::Recovered);
        }
        if (m_garbage.empty() && !m_typo)
            return finish(Feedback::Succeeded); // A stray space between words is ignored.
    }
    if ((expected == codePoint || normalizeCodePoint(expected) == codePoint)
        && (m_settings.forgiveErrors || m_garbage.empty())) {
        const bool typo = m_typo;
        addStep({timeStamp, codePoint, timeToType, typo}, {expected, CharAttr::Normal});
        m_garbage.clear();
        m_typo = false;
        return finish(typo ? Feedback::Recovered : Feedback::Succeeded);
    }
    m_typo = true;
    if ((!m_settings.stopOnError || m_settings.forgiveErrors) && m_garbage.size() < garbageBufferLength)
        m_garbage.push_back({{timeStamp, codePoint, timeToType, false}, {codePoint, CharAttr::Garbage}});
    if (m_settings.forgiveErrors && (handleReplacedCharacter() || handleSkippedCharacter()))
        return finish(Feedback::Recovered);
    return finish(Feedback::Failed);
}

void TextInput::addStep(const Step &step, Char ch) {
    ch.attr = step.typo ? CharAttr::Miss : CharAttr::Hit;
    m_typed.push_back({step, ch});
    m_steps.push_back(step);
    if (m_onStep)
        m_onStep(step);
}

void TextInput::skipWord(double timeStamp) {
    while (pos() < length() && at(pos()) != space)
        addStep({timeStamp, at(pos()), 0, true}, {at(pos()), CharAttr::Normal});
    if (pos() < length() && at(pos()) == space)
        addStep({timeStamp, at(pos()), 0, false}, {at(pos()), CharAttr::Normal});
    m_garbage.clear();
    m_typo = false;
}

bool TextInput::handleReplacedCharacter() {
    // text: abcd, garbage: xbcd. One letter was typed wrong; carry on.
    if (pos() + recoverBufferLength + 1 > length() || static_cast<int>(m_garbage.size()) < recoverBufferLength + 1)
        return false;
    for (int i = 0; i < recoverBufferLength; ++i)
        if (at(pos() + i + 1) != m_garbage[static_cast<size_t>(i + 1)].step.codePoint)
            return false;
    const std::vector<TypedStep> garbage = m_garbage;
    addStep({garbage[0].step.timeStamp, at(pos()), 0, true}, {at(pos()), CharAttr::Normal});
    for (size_t i = 1; i < garbage.size(); ++i)
        addStep(garbage[i].step, garbage[i].ch);
    m_garbage.clear();
    m_typo = false;
    return true;
}

bool TextInput::handleSkippedCharacter() {
    // text: abcd, garbage: bcd. One letter was left out; carry on.
    if (pos() + recoverBufferLength + 1 > length() || static_cast<int>(m_garbage.size()) < recoverBufferLength)
        return false;
    for (int i = 0; i < recoverBufferLength; ++i)
        if (at(pos() + i + 1) != m_garbage[static_cast<size_t>(i)].step.codePoint)
            return false;
    const std::vector<TypedStep> garbage = m_garbage;
    addStep({garbage[0].step.timeStamp, at(pos()), 0, true}, {at(pos()), CharAttr::Normal});
    for (const TypedStep &g : garbage)
        addStep(g.step, g.ch);
    m_garbage.clear();
    m_typo = false;
    return true;
}

Feedback TextInput::finish(Feedback feedback) {
    m_output.clear();
    for (const TypedStep &t : m_typed)
        m_output.push_back(t.ch);
    if (!m_settings.stopOnError)
        for (const TypedStep &g : m_garbage)
            m_output.push_back(g.ch);
    for (int i = pos(); i < length(); ++i)
        m_output.push_back({at(i), i == pos() ? CharAttr::Cursor : CharAttr::Normal, m_classes.value(i)});
    return feedback;
}
