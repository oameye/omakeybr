#pragma once

#include <QElapsedTimer>
#include <QHash>
#include <QObject>
#include <QVariantList>

#include <memory>

#include "lesson.h"
#include "rng.h"

// The practice session: the adaptive lesson, the text being typed, and the
// statistics every finished lesson feeds back into the lesson.
class Backend : public QObject {
    Q_OBJECT
    Q_PROPERTY(QList<int> chars READ chars NOTIFY textChanged)
    Q_PROPERTY(QVariantList lessonKeys READ lessonKeys NOTIFY lessonChanged)
    Q_PROPERTY(QString focusedLetter READ focusedLetter NOTIFY lessonChanged)
    Q_PROPERTY(double focusedConfidence READ focusedConfidence NOTIFY lessonChanged)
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
    Q_PROPERTY(bool typing READ typing NOTIFY textChanged)
    Q_PROPERTY(QString error READ error CONSTANT)

public:
    // A fixed seed makes the lessons reproducible, for tests.
    explicit Backend(QObject *parent = nullptr, std::optional<double> seed = std::nullopt);

    QList<int> chars() const;
    QVariantList lessonKeys() const;
    QString focusedLetter() const;
    double focusedConfidence() const;
    int includedCount() const;
    int letterCount() const { return static_cast<int>(m_lessonKeys.keys().size()); }
    double targetSpeed() const { return m_settings.targetSpeed; }
    int resultCount() const { return static_cast<int>(m_results.size()); }
    double lastSpeed() const;
    double lastAccuracy() const;
    double lastScore() const;
    double speedDelta() const;
    double accuracyDelta() const;
    double scoreDelta() const;
    double topSpeed() const;
    double averageSpeed() const;
    bool typing() const { return m_input && m_input->pos() > 0; }
    QString error() const { return m_error; }

    const QString &text() const { return m_input->text(); }
    const std::vector<Result> &results() const { return m_results; }

    // Keys from the window. Returns whether the key was the lesson's.
    Q_INVOKABLE bool keyPressed(int key, const QString &text, int modifiers);
    Q_INVOKABLE void keyReleased(int key);
    // Starts this text over.
    Q_INVOKABLE void resetLesson();
    // Moves on to a new text.
    Q_INVOKABLE void skipLesson();

    // Types text as if each character came `interval` ms after the last.
    void typeForTest(const QString &text, double interval);
    // Adds a finished lesson, as completing one does.
    void addResult(const Result &result);

signals:
    void textChanged();
    void lessonChanged();
    void statsChanged();
    void newLetter(const QString &label);

private:
    double now() const;
    double measureTimeToType(double timeStamp);
    void input(double timeStamp, CodePoint codePoint);
    void finishLesson(double timeStamp);
    void nextLesson();

    LessonSettings m_settings;
    TextInputSettings m_inputSettings;
    QString m_layout = "en-us";
    std::unique_ptr<Rng> m_rng;
    std::unique_ptr<GuidedLesson> m_lesson;
    KeyStatsMap m_keyStats;
    LessonKeys m_lessonKeys;
    std::vector<Result> m_results;
    std::unique_ptr<TextInput> m_input;
    QString m_error;

    QElapsedTimer m_clock;
    double m_clockBase = 0;
    double m_lastInput = 0;
    QHash<int, double> m_modifiersDown; // Key to the time it went down.
};
