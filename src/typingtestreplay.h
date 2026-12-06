#pragma once

#include <QElapsedTimer>
#include <QList>
#include <QObject>
#include <QString>
#include <QStringList>
#include <QTimer>

#include <memory>
#include <vector>

#include "textinput.h"

// What the typing test records of a keystroke, for the report's replay: the
// `AnyEvent`s of keybr-textinput-events, a key going down or up and the
// input the key made.
struct ReplayEvent {
    enum class Kind { Append, DeleteChar, DeleteWord, KeyDown, KeyUp };
    Kind kind = Kind::Append;
    double timeStamp = 0;  // Milliseconds.
    CodePoint codePoint = 0; // For Append.
    double timeToType = 0;   // For Append.
    QString code;            // For a key: the KeyboardEvent.code, such as "KeyA".
};

// `ReplayState` and `ReplayProgress` in page-typing-test/session/replaystate.ts
// with the loop of Replay.tsx: three seconds of waiting, the test typed again
// at its own pace, three seconds of waiting, and round again.
class TypingTestReplay : public QObject {
    Q_OBJECT
    // The line being typed, as the packed characters TextBoard draws.
    Q_PROPERTY(QList<int> chars READ chars NOTIFY changed)
    // KeyboardEvent.code names of the keys held down.
    Q_PROPERTY(QStringList depressedKeys READ depressedKeys NOTIFY changed)
    // "starting", "running" or "finished".
    Q_PROPERTY(QString state READ state NOTIFY changed)
    // Characters typed so far, of `length`.
    Q_PROPERTY(int progress READ progress NOTIFY changed)
    Q_PROPERTY(int length READ length NOTIFY changed)
    // Milliseconds of the replay so far, and characters per minute.
    Q_PROPERTY(double time READ time NOTIFY timeChanged)
    Q_PROPERTY(double speed READ speed NOTIFY changed)

public:
    enum class State { Starting, Running, Finished };

    explicit TypingTestReplay(QObject *parent = nullptr);

    void load(const std::vector<Step> &steps, const std::vector<ReplayEvent> &events, TextInputSettings settings);
    // Forgets the test.
    void clear();

    QList<int> chars() const;
    QStringList depressedKeys() const { return m_depressed; }
    QString state() const;
    int progress() const { return m_index; }
    int length() const { return static_cast<int>(m_steps.size()); }
    double time() const;
    double speed() const { return m_speed; }
    // The text the replay types, in lines of about fifty characters.
    QStringList lines() const { return m_lines; }

    // Milliseconds until the next `step`.
    Q_INVOKABLE double delay() const;
    // Moves on by one event, or between the states.
    Q_INVOKABLE void step();
    Q_INVOKABLE void reset(const QString &state = QStringLiteral("starting"));
    // Runs the loop on timers, or stops it.
    Q_INVOKABLE void play();
    Q_INVOKABLE void stop();

signals:
    void changed();
    void timeChanged();

private:
    void resetTo(State state);
    void bump();
    void schedule();
    std::unique_ptr<TextInput> makeInput() const;

    TextInputSettings m_settings;
    std::vector<Step> m_steps;
    std::vector<ReplayEvent> m_events; // Shifted to start at zero.
    QStringList m_lines;
    State m_state = State::Starting;
    QElapsedTimer m_timer;
    int m_lineIndex = 0;
    int m_eventIndex = 0;
    std::unique_ptr<TextInput> m_input;
    QStringList m_depressed;
    // `ReplayProgress`.
    int m_index = 0;
    double m_elapsed = 0;
    QElapsedTimer m_progressTimer;
    mutable double m_last = 0;
    double m_speed = 0;
    QTimer m_stepTimer;
    QTimer m_frameTimer;
};
