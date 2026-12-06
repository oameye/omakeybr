#include "typingtestsession.h"

#include <QDateTime>

#include <algorithm>
#include <cmath>

#include "content.h"
#include "keyboard.h"
#include "keyboardoptions.h"
#include "keyemulator.h"
#include "settings.h"

namespace {

constexpr double tickInterval = 100; // Milliseconds between updates of the clock.

// `computeSpeed` in keybr-textinput/lib/stats.ts, characters per minute.
double speedOf(int length, double time) { return time > 0 ? length / (time / 1000) * 60 : 0; }

QList<int> pack(const std::vector<Char> &chars) {
    // Packed as the practice session does, so one list of integers repaints.
    QList<int> out;
    out.reserve(static_cast<qsizetype>(chars.size()));
    for (const Char &c : chars)
        out << static_cast<int>(c.codePoint << 3 | static_cast<int>(c.attr));
    return out;
}

} // namespace

TypingTestSession::TypingTestSession(Settings *settings, QObject *parent, std::optional<double> seed, Clock clock)
    : QObject(parent), m_settings(settings), m_clock(std::move(clock)) {
    m_elapsed.start();
    m_clockBase = static_cast<double>(QDateTime::currentMSecsSinceEpoch());
    if (!m_clock)
        m_clock = [this] { return m_clockBase + static_cast<double>(m_elapsed.nsecsElapsed()) / 1e6; };
    m_seed = seed.value_or(m_clockBase);
    m_timer.setInterval(static_cast<int>(tickInterval));
    connect(&m_timer, &QTimer::timeout, this, &TypingTestSession::tick);
    connect(m_settings, &Settings::changed, this, [this](const QString &key) {
        if (key.startsWith("typingTest.duration."))
            setDuration();
        else if (key.startsWith("typingTest.") || key.startsWith("keyboard.") || key == "textInput.stopOnError"
                 || key == "textInput.forgiveErrors" || key == "textInput.spaceSkipsWords")
            rebuild();
    });
    rebuild();
}

TypingTestSession::~TypingTestSession() = default;

QString TypingTestSession::state() const {
    switch (m_state) {
    case State::Ready:
        return QStringLiteral("ready");
    case State::Running:
        return QStringLiteral("running");
    case State::Finished:
        break;
    }
    return QStringLiteral("finished");
}

QString TypingTestSession::durationType() const {
    return m_duration.type == DurationType::Time ? QStringLiteral("time") : QStringLiteral("length");
}

double TypingTestSession::remaining() const {
    const double done = m_duration.type == DurationType::Time ? m_progress.time : m_progress.length;
    return std::max(0.0, m_duration.value - done);
}

QVariantList TypingTestSession::books() const {
    QVariantList out;
    for (const Book &b : allBooks())
        out << QVariantMap{{"id", b.id}, {"title", b.title}, {"author", b.author}};
    return out;
}

QVariantList TypingTestSession::lines() const {
    QVariantList out;
    for (size_t i = 0; i < m_lines.size(); ++i)
        out << QVariant::fromValue(pack(static_cast<int>(i) == m_active && m_input ? m_input->chars() : m_lines[i].chars));
    return out;
}

int TypingTestSession::nextCodePoint() const {
    if (!m_input || m_input->completed())
        return 0;
    return static_cast<int>(m_input->text().toUcs4().value(m_input->pos()));
}

const std::vector<Step> &TypingTestSession::steps() const {
    m_steps = m_done;
    if (m_input)
        m_steps.insert(m_steps.end(), m_input->steps().begin(), m_input->steps().end());
    return m_steps;
}

void TypingTestSession::setError(const QString &error) {
    if (error == m_error)
        return;
    m_error = error;
    emit errorChanged();
}

void TypingTestSession::setState(State state) {
    if (state == m_state)
        return;
    m_state = state;
    if (state == State::Running)
        m_timer.start();
    else
        m_timer.stop();
    emit stateChanged();
}

void TypingTestSession::setDuration() {
    m_testSettings = m_settings->typingTestSettings();
    m_duration = toDuration(m_testSettings);
    emit configChanged();
    restart();
}

void TypingTestSession::rebuild() {
    m_inputSettings = m_settings->textInputSettings();
    // The keyboard the settings name, for the layout emulation of the keys.
    const KeyboardOptions options =
        KeyboardOptions::fromIds(m_settings->keyboardLanguage(), m_settings->keyboardLayout(),
                                 m_settings->text("keyboard.geometry"), m_settings->text("keyboard.zones"));
    m_keys.setEmulator(nullptr);
    m_emulator.reset();
    m_keyboard = std::make_unique<Keyboard>(options.keyboard());
    m_emulator = std::make_unique<KeyEmulator>(m_keyboard.get(), emulationFromInt(static_cast<int>(m_settings->emulation())));
    m_keys.setEmulator(m_emulator.get());

    m_testSettings = m_settings->typingTestSettings();
    m_duration = toDuration(m_testSettings);
    emit configChanged();
    m_generator = makeTextGenerator(m_testSettings, m_seed);
    if (!m_generator) {
        setError(tr("The text source is missing from this build."));
        m_lines.clear();
        m_input.reset();
        m_done.clear();
        m_active = 0;
        m_progress = Progress();
        m_report.clear();
        setState(State::Ready);
        emit linesChanged();
        emit progressChanged();
        emit reportChanged();
        return;
    }
    setError(QString());
    begin(m_generator->mark());
}

// Starts a test whose text is generated from `mark`: upstream's `nextTest`.
void TypingTestSession::begin(const GeneratorMark &mark) {
    m_startMark = mark;
    m_generator->reset(mark);
    m_lines.clear();
    m_done.clear();
    m_active = 0;
    m_progress = Progress();
    m_report.clear();
    m_keys.forgetModifiers();
    while (static_cast<int>(m_lines.size()) < numLines)
        appendLine();
    activateLine();
    setState(State::Ready);
    emit linesChanged();
    emit progressChanged();
    emit reportChanged();
}

void TypingTestSession::appendLine() {
    Line line;
    line.text = generateLine(*m_generator, numCols);
    for (uint c : line.text.toUcs4())
        line.chars.push_back({static_cast<CodePoint>(c), CharAttr::Normal});
    m_lines.push_back(std::move(line));
}

void TypingTestSession::activateLine() {
    m_input = std::make_unique<TextInput>(m_lines[static_cast<size_t>(m_active)].text, m_inputSettings);
}

void TypingTestSession::restart() {
    if (m_generator)
        begin(m_startMark);
}

void TypingTestSession::newTest() {
    if (m_generator)
        begin(m_generator->mark());
}

bool TypingTestSession::keyPressed(int key, const QString &text, int modifiers, int nativeScanCode) {
    if (!m_generator || !m_input)
        return false;
    const double timeStamp = m_clock();
    if (m_state == State::Finished) {
        // keybr's report screen starts the next test on Enter.
        if (key != Qt::Key_Return && key != Qt::Key_Enter)
            return false;
        newTest();
        return true;
    }
    const KeyInput::Press press = m_keys.press(key, text, modifiers, nativeScanCode, timeStamp);
    switch (press.kind) {
    case KeyInput::Press::Kind::DeleteWord:
        m_input->clearWord();
        emit linesChanged();
        break;
    case KeyInput::Press::Kind::DeleteChar:
        m_input->clearChar();
        emit linesChanged();
        break;
    case KeyInput::Press::Kind::Append:
        input(timeStamp, press.codePoint, press.timeToType);
        break;
    case KeyInput::Press::Kind::Ignored:
        break;
    }
    return press.handled();
}

void TypingTestSession::keyReleased(int key, int nativeScanCode) { m_keys.release(key, nativeScanCode); }

void TypingTestSession::releaseAllKeys() { m_keys.releaseAll(); }

void TypingTestSession::input(double timeStamp, CodePoint codePoint, double timeToType) {
    const Feedback result = m_input->appendChar(timeStamp, codePoint, timeToType);
    emit feedback(static_cast<int>(result));
    if (m_state == State::Ready)
        setState(State::Running);
    const ProgressUpdate update = computeProgress(m_duration, steps());
    m_progress = update.progress;
    if (m_input->completed()) {
        // The finished line stays, as typed. Like upstream, the caret moves
        // down to the third line and from there the lines scroll up.
        Line &line = m_lines[static_cast<size_t>(m_active)];
        line.chars = m_input->chars();
        m_done.insert(m_done.end(), m_input->steps().begin(), m_input->steps().end());
        if (m_active < numLines - 3) {
            ++m_active;
        } else {
            m_lines.erase(m_lines.begin());
            appendLine();
        }
        activateLine();
    }
    emit linesChanged();
    emit progressChanged();
    if (update.completed)
        finish();
}

void TypingTestSession::tick() {
    if (m_state != State::Running)
        return;
    const std::vector<Step> &all = steps();
    if (all.empty())
        return;
    // Between keys the clock still runs, which `computeProgress` only sees
    // at a key.
    const double time = std::max(m_progress.time, m_clock() - all.front().timeStamp);
    m_progress.time = time;
    if (m_duration.type == DurationType::Time)
        m_progress.progress = time / m_duration.value;
    emit progressChanged();
    if (m_duration.type == DurationType::Time && time >= m_duration.value)
        finish();
}

void TypingTestSession::finish() {
    const std::vector<Step> &all = steps();
    const Stats stats = makeStats(all);
    QVariantList points, errorPoints;
    // `RollingSpeedChart`: the speed over the last ten characters.
    for (size_t i = 1; i < all.size(); ++i) {
        const int delta = static_cast<int>(std::min<size_t>(10, i));
        const double speed = speedOf(delta, all[i].timeStamp - all[i - static_cast<size_t>(delta)].timeStamp);
        const double seconds = (all[i].timeStamp - all.front().timeStamp) / 1000;
        points << seconds << speed;
        if (all[i].typo)
            errorPoints << seconds << speed;
    }
    m_report = {{"speed", stats.speed},   {"accuracy", stats.accuracy}, {"time", stats.time},
                {"errors", stats.errors}, {"length", stats.length},     {"points", points},
                {"errorPoints", errorPoints}};
    // A test that ran out of time between keys has had its clock run on.
    m_progress.progress = std::min(1.0, m_progress.progress);
    setState(State::Finished);
    emit reportChanged();
    emit progressChanged();
}
