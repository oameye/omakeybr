#pragma once

#include <QElapsedTimer>
#include <QObject>
#include <QTimer>
#include <QVariantList>
#include <QVariantMap>

#include <functional>
#include <memory>
#include <optional>
#include <vector>

#include "keyinput.h"
#include "textinput.h"
#include "typingtest.h"
#include "typingtestreplay.h"

class Keyboard;
class KeyEmulator;
class Settings;

// The typing test of keybr's page-typing-test (session/session.ts and
// TestScreen.tsx): a few lines of generated text of which the first key
// starts the clock, ending after a time or a number of characters, then a
// report. Upstream does not keep typing test results with the lessons', so
// neither does this.
class TypingTestSession : public QObject {
    Q_OBJECT
    // Each line as the packed characters TextBoard draws: code point << 3
    // | attribute. Only the line being typed has a caret.
    Q_PROPERTY(QVariantList lines READ lines NOTIFY linesChanged)
    // The code point to type next, 0 when there is none.
    Q_PROPERTY(int nextCodePoint READ nextCodePoint NOTIFY linesChanged)
    Q_PROPERTY(int lineCount READ lineCount CONSTANT)
    Q_PROPERTY(int activeLine READ activeLine NOTIFY linesChanged)
    // "ready" before the first key, "running", then "finished".
    Q_PROPERTY(QString state READ state NOTIFY stateChanged)
    // The progress of `computeProgress`: milliseconds since the first key,
    // characters typed, 0..1 of the duration and characters per minute.
    Q_PROPERTY(double elapsed READ elapsed NOTIFY progressChanged)
    Q_PROPERTY(int length READ length NOTIFY progressChanged)
    Q_PROPERTY(double progress READ progress NOTIFY progressChanged)
    Q_PROPERTY(double speed READ speed NOTIFY progressChanged)
    // Milliseconds left in a timed test, characters left in the other kind.
    Q_PROPERTY(double remaining READ remaining NOTIFY progressChanged)
    // "time" or "length", and the milliseconds or characters of the test.
    Q_PROPERTY(QString durationType READ durationType NOTIFY configChanged)
    Q_PROPERTY(double durationValue READ durationValue NOTIFY configChanged)
    // The books the test can read, [{id, title, author}].
    Q_PROPERTY(QVariantList books READ books CONSTANT)
    Q_PROPERTY(QString error READ error NOTIFY errorChanged)
    // The share of the characters so far that were typed right, as the
    // `accuracy` of `makeStats` has it: 0 before the second character.
    Q_PROPERTY(double accuracy READ accuracy NOTIFY progressChanged)
    // The report's replay of the test, started when the test is over.
    Q_PROPERTY(TypingTestReplay *replay READ replay CONSTANT)
    // After the test: speed (characters per minute), accuracy 0..1, time
    // (milliseconds), errors, length, `points` the rolling speed over the
    // test as [seconds, cpm, ...] and `errorPoints` the same for the typos,
    // and the charts of the report screen (testreport.h): `speedChart`,
    // `accuracyChart`, `timeToTypeChart` and `rollingChart`, with `speedBeats`
    // and `accuracyBeats`, the shares of other people the test beat.
    Q_PROPERTY(QVariantMap report READ report NOTIFY reportChanged)

public:
    using Clock = std::function<double()>; // Milliseconds, steadily increasing.

    // A fixed seed makes the text reproducible and a clock of the caller's
    // lets tests move time by hand; both default to the real ones.
    TypingTestSession(Settings *settings, QObject *parent = nullptr, std::optional<double> seed = std::nullopt,
                      Clock clock = {});
    ~TypingTestSession() override;

    static constexpr int numLines = 5; // `numLines` in TestScreen.tsx.
    static constexpr int numCols = 55;

    QVariantList lines() const;
    int nextCodePoint() const;
    int lineCount() const { return numLines; }
    int activeLine() const { return m_active; }
    QString state() const;
    double elapsed() const { return m_progress.time; }
    int length() const { return m_progress.length; }
    double progress() const { return m_progress.progress; }
    double speed() const { return m_progress.speed; }
    double remaining() const;
    double accuracy() const { return m_progress.length >= 2 ? m_accuracy : 0; }
    TypingTestReplay *replay() { return &m_replay; }
    QString durationType() const;
    double durationValue() const { return m_duration.value; }
    QVariantList books() const;
    QString error() const { return m_error; }
    QVariantMap report() const { return m_report; }

    // Keys from the window. Returns whether the key was the test's.
    Q_INVOKABLE bool keyPressed(int key, const QString &text, int modifiers, int nativeScanCode = 0,
                                bool isAutoRepeat = false);
    Q_INVOKABLE void keyReleased(int key, int nativeScanCode = 0, bool isAutoRepeat = false);
    Q_INVOKABLE void releaseAllKeys();
    // What the settings dialog previews of the text source (CommonWordsSettings,
    // PseudoWordsSettings, BookSettings): `text` the word list, an example or
    // the chosen paragraph, and for words `wordCount` and `avgWordLength`, for
    // a book `paragraphCount`, `title` and `author`.
    Q_INVOKABLE QVariantMap sourceInfo() const;
    // The same text from the start.
    Q_INVOKABLE void restart();
    // A new text, the next of the source's endless stream.
    Q_INVOKABLE void newTest();
    // Ends a timed test whose time has run out while nobody typed. The
    // session's own timer calls it; tests call it after moving their clock.
    Q_INVOKABLE void tick();

    // The characters of the test so far, across every line.
    const std::vector<Step> &steps() const { return m_steps; }
    // The keys and input of the test so far, for the replay.
    const std::vector<ReplayEvent> &events() const { return m_events; }

signals:
    void linesChanged();
    void stateChanged();
    void progressChanged();
    void configChanged();
    void errorChanged();
    void reportChanged();
    // Each keystroke's outcome, as keybr's Feedback: 0 succeeded, 1 recovered, 2 failed.
    void feedback(int kind);

private:
    enum class State { Ready, Running, Finished };
    struct Line {
        QString text;
        std::vector<Char> chars;
    };

    void rebuild();
    void setDuration();
    void begin(const GeneratorMark &mark);
    void appendLine();
    void activateLine();
    void input(double timeStamp, CodePoint codePoint, double timeToType);
    void updateProgress();
    void finish();
    void setError(const QString &error);
    void setState(State state);
    void recordKeys(const QStringList &before, double timeStamp);

    Settings *m_settings;
    Clock m_clock;
    QElapsedTimer m_elapsed;
    double m_clockBase = 0;
    double m_seed = 0;
    KeyInput m_keys;
    std::unique_ptr<Keyboard> m_keyboard;
    std::unique_ptr<KeyEmulator> m_emulator;
    TextInputSettings m_inputSettings;
    Duration m_duration;
    TypingTestSettings m_testSettings;
    std::unique_ptr<TextGenerator> m_generator;
    GeneratorMark m_startMark;
    std::vector<Line> m_lines;
    int m_active = 0;
    std::unique_ptr<TextInput> m_input;
    // Every step fired by the lines' text inputs, append-only as in upstream:
    // deleting a word does not un-count its keystrokes.
    std::vector<Step> m_steps;
    std::vector<ReplayEvent> m_events;
    TypingTestReplay m_replay;
    Progress m_progress;
    double m_accuracy = 0;
    State m_state = State::Ready;
    QString m_error;
    QVariantMap m_report;
    QTimer m_timer;
};
