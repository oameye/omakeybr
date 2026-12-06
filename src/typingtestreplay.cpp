#include "typingtestreplay.h"

#include <algorithm>
#include <cmath>

namespace {

constexpr double waitMs = 3000;
constexpr int frameMs = 50;

// `computeSpeed` in keybr-textinput/lib/stats.ts, characters per minute.
double speedOf(int length, double time) { return time > 0 ? length / (time / 1000) * 60 : 0; }

// `splitLines` in replaystate.ts: the typed text cut at the first space
// after `limit` characters.
QStringList splitLines(const std::vector<Step> &steps, int limit = 50) {
    QStringList lines;
    QString line;
    bool space = false;
    for (const Step &step : steps) {
        const QString c = QString::fromUcs4(&step.codePoint, 1);
        if (step.codePoint == 0x20) {
            line += c;
            space = true;
        } else {
            if (space && line.size() >= limit) {
                lines << line;
                line.clear();
            }
            line += c;
            space = false;
        }
    }
    if (!line.isEmpty())
        lines << line;
    return lines;
}

} // namespace

TypingTestReplay::TypingTestReplay(QObject *parent) : QObject(parent) {
    m_stepTimer.setSingleShot(true);
    connect(&m_stepTimer, &QTimer::timeout, this, [this] {
        step();
        schedule();
    });
    m_frameTimer.setInterval(frameMs);
    connect(&m_frameTimer, &QTimer::timeout, this, &TypingTestReplay::timeChanged);
    m_timer.start();
    m_progressTimer.start();
}

void TypingTestReplay::load(const std::vector<Step> &steps, const std::vector<ReplayEvent> &events,
                            TextInputSettings settings) {
    stop();
    m_settings = settings;
    m_steps = steps;
    m_lines = splitLines(steps);
    // `shiftTimeStamps`: the first event is at time zero.
    m_events = events;
    if (!m_events.empty()) {
        const double first = m_events.front().timeStamp;
        for (ReplayEvent &event : m_events)
            event.timeStamp -= first;
    }
    resetTo(State::Starting);
}

void TypingTestReplay::clear() { load({}, {}, m_settings); }

QString TypingTestReplay::state() const {
    switch (m_state) {
    case State::Starting:
        return QStringLiteral("starting");
    case State::Running:
        return QStringLiteral("running");
    case State::Finished:
        break;
    }
    return QStringLiteral("finished");
}

QList<int> TypingTestReplay::chars() const {
    QList<int> out;
    if (!m_input)
        return out;
    for (const Char &c : m_input->chars())
        out << static_cast<int>(c.codePoint << 3 | static_cast<int>(c.attr));
    return out;
}

// `ReplayProgress.time`: the time of the last typed character, running on
// with the clock until the next one.
double TypingTestReplay::time() const {
    // ReplayProgress.tsx resets to zero on every state change and reads the
    // clock only while running or finished, so the wait before a run shows 0.
    if (m_state == State::Starting)
        return m_last = 0;
    if (m_index == static_cast<int>(m_steps.size()))
        return m_last = m_elapsed;
    return m_last = std::max(m_last, m_elapsed + static_cast<double>(m_progressTimer.nsecsElapsed()) / 1e6);
}

std::unique_ptr<TextInput> TypingTestReplay::makeInput() const {
    auto input = std::make_unique<TextInput>(m_lineIndex < m_lines.size() ? m_lines.at(m_lineIndex) : QString(), m_settings);
    return input;
}

void TypingTestReplay::bump() {
    if (m_index >= static_cast<int>(m_steps.size()))
        return;
    const Step &head = m_steps.front();
    const Step &curr = m_steps[static_cast<size_t>(m_index)];
    ++m_index;
    m_elapsed = curr.timeStamp - head.timeStamp;
    m_progressTimer.restart();
    m_speed = speedOf(m_index, m_elapsed);
}

void TypingTestReplay::resetTo(State state) {
    m_index = 0;
    m_elapsed = 0;
    m_progressTimer.restart();
    m_last = 0;
    m_speed = 0;
    m_state = state;
    m_timer.restart();
    m_lineIndex = 0;
    m_eventIndex = 0;
    m_input = makeInput();
    m_input->setStepCallback([this](const Step &) { bump(); });
    m_depressed.clear();
    emit changed();
    emit timeChanged();
}

void TypingTestReplay::reset(const QString &state) {
    resetTo(state == QLatin1String("running") ? State::Running
            : state == QLatin1String("finished") ? State::Finished
                                                 : State::Starting);
}

double TypingTestReplay::delay() const {
    if (m_state != State::Running)
        return waitMs;
    if (m_eventIndex >= static_cast<int>(m_events.size()))
        return waitMs;
    return std::max(0.0, m_events[static_cast<size_t>(m_eventIndex)].timeStamp - static_cast<double>(m_timer.nsecsElapsed()) / 1e6);
}

void TypingTestReplay::step() {
    switch (m_state) {
    case State::Starting:
        // Nothing to replay stays waiting.
        resetTo(m_events.empty() ? State::Starting : State::Running);
        return;
    case State::Finished:
        resetTo(State::Starting);
        return;
    case State::Running:
        break;
    }
    // Running with nothing left to replay (a reset to running with no events)
    // has nowhere to read from, so it just finishes.
    if (m_eventIndex >= static_cast<int>(m_events.size())) {
        m_state = State::Finished;
        emit changed();
        return;
    }
    const ReplayEvent &event = m_events[static_cast<size_t>(m_eventIndex)];
    switch (event.kind) {
    case ReplayEvent::Kind::Append:
        m_input->appendChar(event.timeStamp, event.codePoint, event.timeToType);
        break;
    case ReplayEvent::Kind::DeleteChar:
        m_input->clearChar();
        break;
    case ReplayEvent::Kind::DeleteWord:
        m_input->clearWord();
        break;
    case ReplayEvent::Kind::KeyDown:
        if (!m_depressed.contains(event.code))
            m_depressed << event.code;
        break;
    case ReplayEvent::Kind::KeyUp:
        m_depressed.removeAll(event.code);
        break;
    }
    if (event.kind == ReplayEvent::Kind::Append && m_input->completed()) {
        ++m_lineIndex;
        if (m_lineIndex < m_lines.size()) {
            m_input = makeInput();
            m_input->setStepCallback([this](const Step &) { bump(); });
        }
    }
    ++m_eventIndex;
    if (m_eventIndex == static_cast<int>(m_events.size()))
        m_state = State::Finished;
    emit changed();
}

void TypingTestReplay::schedule() { m_stepTimer.start(static_cast<int>(std::lround(delay()))); }

void TypingTestReplay::play() {
    resetTo(State::Starting);
    m_frameTimer.start();
    schedule();
}

void TypingTestReplay::stop() {
    m_stepTimer.stop();
    m_frameTimer.stop();
}
