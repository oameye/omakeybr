#pragma once

#include <QElapsedTimer>
#include <QHash>
#include <QObject>
#include <QSet>
#include <QVariantList>
#include <QVariantMap>

#include <memory>
#include <optional>

#include "keyinput.h"
#include "learning.h"
#include "lesson.h"
#include "resultstats.h"
#include "rng.h"

class Keyboard;
class KeyEmulator;
class ResultStore;
class Settings;

// The practice session: the lesson the settings choose, the text being typed,
// and the statistics every finished lesson feeds back into the lesson, as
// page-practice's Progress and LessonState do upstream.
class Backend : public QObject {
    Q_OBJECT
    Q_PROPERTY(QList<int> chars READ chars NOTIFY textChanged)
    Q_PROPERTY(bool typing READ typing NOTIFY textChanged)
    Q_PROPERTY(QVariantList lessonKeys READ lessonKeys NOTIFY lessonChanged)
    Q_PROPERTY(bool guided READ guided NOTIFY lessonChanged)
    Q_PROPERTY(QString focusedLetter READ focusedLetter NOTIFY lessonChanged)
    Q_PROPERTY(double focusedConfidence READ focusedConfidence NOTIFY lessonChanged)
    Q_PROPERTY(double focusedRemainingLessons READ focusedRemainingLessons NOTIFY lessonChanged)
    Q_PROPERTY(int includedCount READ includedCount NOTIFY lessonChanged)
    Q_PROPERTY(int letterCount READ letterCount NOTIFY lessonChanged)
    Q_PROPERTY(double targetSpeed READ targetSpeed NOTIFY lessonChanged)
    Q_PROPERTY(int resultCount READ resultCount NOTIFY statsChanged)
    Q_PROPERTY(double lastSpeed READ lastSpeed NOTIFY statsChanged)
    Q_PROPERTY(double lastAccuracy READ lastAccuracy NOTIFY statsChanged)
    Q_PROPERTY(double lastScore READ lastScore NOTIFY statsChanged)
    Q_PROPERTY(double speedDelta READ speedDelta NOTIFY statsChanged)
    Q_PROPERTY(double accuracyDelta READ accuracyDelta NOTIFY statsChanged)
    Q_PROPERTY(double scoreDelta READ scoreDelta NOTIFY statsChanged)
    Q_PROPERTY(double topSpeed READ topSpeed NOTIFY statsChanged)
    Q_PROPERTY(double averageSpeed READ averageSpeed NOTIFY statsChanged)
    Q_PROPERTY(double dailyGoal READ dailyGoal NOTIFY statsChanged)
    Q_PROPERTY(double dailyGoalProgress READ dailyGoalProgress NOTIFY statsChanged)
    Q_PROPERTY(QString streakText READ streakText NOTIFY statsChanged)
    Q_PROPERTY(QString error READ error NOTIFY errorChanged)
    Q_PROPERTY(QStringList depressedKeys READ depressedKeys NOTIFY depressedKeysChanged)
    Q_PROPERTY(int nextCodePoint READ nextCodePoint NOTIFY textChanged)
    Q_PROPERTY(QString layoutId READ layoutId NOTIFY lessonChanged)
    Q_PROPERTY(QString geometryId READ geometryId NOTIFY lessonChanged)
    Q_PROPERTY(QString zonesId READ zonesId NOTIFY lessonChanged)
    Q_PROPERTY(QString languageId READ languageId NOTIFY lessonChanged)

public:
    // A fixed seed makes the lessons reproducible, for tests.
    Backend(Settings *settings, ResultStore *store, QObject *parent = nullptr, std::optional<double> seed = std::nullopt);
    ~Backend() override;

    QList<int> chars() const;
    bool typing() const { return m_input && m_input->pos() > 0; }
    QVariantList lessonKeys() const;
    bool guided() const;
    QString focusedLetter() const;
    double focusedConfidence() const;
    double focusedRemainingLessons() const;
    int includedCount() const;
    int letterCount() const { return static_cast<int>(m_lessonKeys.keys().size()); }
    double targetSpeed() const;
    int resultCount() const { return m_summary.count; }
    double lastSpeed() const { return m_summary.speed.last; }
    double lastAccuracy() const { return m_summary.accuracy.last; }
    double lastScore() const { return m_summary.score.last; }
    double speedDelta() const { return m_summary.speed.delta; }
    double accuracyDelta() const { return m_summary.accuracy.delta; }
    double scoreDelta() const { return m_summary.score.delta; }
    double topSpeed() const { return m_summary.speed.max; }
    double averageSpeed() const { return m_summary.speed.avg; }
    double dailyGoal() const { return m_dailyGoal.goal; }
    double dailyGoalProgress() const { return m_dailyGoal.value; }
    QString streakText() const;
    QString error() const { return m_error; }
    QStringList depressedKeys() const { return m_keys.depressed(); }
    int nextCodePoint() const;
    QString layoutId() const { return m_layoutId; }
    QString geometryId() const { return m_geometryId; }
    QString zonesId() const { return m_zonesId; }
    QString languageId() const { return m_languageId; }

    QString text() const { return m_input ? m_input->text() : QString(); }
    // The results this lesson counts: those typed on the same layout family.
    const std::vector<Result> &results() const { return m_results; }
    const KeyStatsMap &keyStats() const { return m_keyStats; }
    const Lesson *lesson() const { return m_lesson.get(); }

    // What the key popup shows for a letter, with speeds in `unit`
    // (`factor` times characters per minute): the texts of KeyDetails.tsx and
    // LearningRateDescription.tsx and the chart of KeyDetailsChart.tsx.
    Q_INVOKABLE QVariantMap keyDetails(int codePoint, double factor, const QString &unit) const;

    // keybr-lesson-ui's number formats, for the indicator rows.
    Q_INVOKABLE QString speedText(double cpm, double factor, const QString &unit) const;
    Q_INVOKABLE QString percentText(double value, int digits = 2) const;

    // Keys from the window. Returns whether the key was the lesson's.
    // Text an input method committed, as from a dead key and a letter.
    Q_INVOKABLE void inputText(const QString &text);
    Q_INVOKABLE bool keyPressed(int key, const QString &text, int modifiers, int nativeScanCode = 0,
                                bool isAutoRepeat = false);
    Q_INVOKABLE void keyReleased(int key, int nativeScanCode = 0, bool isAutoRepeat = false);
    // Forgets held keys, as when the window loses focus mid-press.
    Q_INVOKABLE void releaseAllKeys();
    // Starts this text over.
    Q_INVOKABLE void resetLesson();
    // Moves on to a new text.
    Q_INVOKABLE void skipLesson();
    // Builds the lesson and its statistics again from the stored results,
    // after they were imported or discarded.
    Q_INVOKABLE void reload();

    // Types text as if each character came `interval` ms after the last.
    void typeForTest(const QString &text, double interval);

signals:
    void textChanged();
    void lessonChanged();
    void statsChanged();
    void errorChanged();
    void depressedKeysChanged();
    // Each keystroke's outcome, as keybr's Feedback: 0 succeeded, 1 recovered, 2 failed.
    void feedback(int kind);
    void newLetter(const QString &label);
    void topSpeed(double speed, double previous);
    void topScore(double score, double previous);
    void dailyGoalReached();

private:
    double now() const;
    void input(double timeStamp, CodePoint codePoint, double timeToType);
    void finishLesson(double timeStamp);
    void appendResult(const Result &result, bool announce);
    void rebuild();
    void nextLesson();
    void setError(const QString &error);

    Settings *m_settings;
    ResultStore *m_store;
    TextInputSettings m_inputSettings;
    std::unique_ptr<Rng> m_rng;
    std::unique_ptr<Keyboard> m_keyboard;
    std::unique_ptr<KeyEmulator> m_emulator;
    QSet<CodePoint> m_codePoints;
    QSet<CodePoint> m_seenLetters; // Every letter ever included, grow-only.
    QString m_layoutId, m_geometryId, m_zonesId, m_languageId;
    KeyInput m_keys;
    std::unique_ptr<Lesson> m_lesson;
    KeyStatsMap m_keyStats;
    LessonKeys m_lessonKeys;
    std::vector<Result> m_results;
    MutableSummaryStats m_summaryAcc;
    SummaryStats m_summary;
    std::unique_ptr<MutableStreakList> m_streaks;
    std::unique_ptr<MutableDailyGoal> m_dailyGoalAcc;
    DailyGoal m_dailyGoal;
    double m_topSpeed = 0, m_topScore = 0;
    std::unique_ptr<TextInput> m_input;
    QString m_error;

    QElapsedTimer m_clock;
    double m_clockBase = 0;
};
