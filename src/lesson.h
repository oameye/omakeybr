#pragma once

#include <QStringList>

#include <functional>
#include <memory>
#include <optional>

#include "phoneticmodel.h"
#include "result.h"

// The lesson settings keybr keeps under lesson.* (keybr-lesson/lib/settings.ts).
struct LessonSettings {
    double length = 0;         // 0..1: fragments of 100..200 characters.
    bool naturalWords = true;  // Real words where enough are typeable.
    double alphabetSize = 0;   // 0..1: letters forced in from the start.
    bool recoverKeys = false;  // Unlock on current speed rather than best.
    double capitals = 0;       // 0..1: chance a word is capitalized.
    double punctuators = 0;    // 0..1: chance a word gets punctuation.
    int repeatWords = 1;       // 1..10.
    double targetSpeed = 175;  // Characters per minute, 75..750.
    int dailyGoal = 30;        // Minutes, 0..120.
};

// `Target`: confidence is how close a letter's time is to the target speed's.
struct Target {
    double targetSpeed = 175;
    std::optional<double> confidence(std::optional<double> timeToType) const;
};

// A letter's place in the lesson, `LessonKey` in keybr-lesson/lib/key.ts.
struct LessonKey {
    Letter letter;
    std::optional<double> timeToType;
    std::optional<double> bestTimeToType;
    std::optional<double> confidence;
    std::optional<double> bestConfidence;
    bool included = false;
    bool focused = false;
    bool forced = false;
};

class LessonKeys {
public:
    LessonKeys() = default;
    explicit LessonKeys(std::vector<LessonKey> keys) : m_keys(std::move(keys)) {}
    const std::vector<LessonKey> &keys() const { return m_keys; }
    std::vector<LessonKey> included() const;
    const LessonKey *focused() const;
    const LessonKey *find(CodePoint codePoint) const;
    void include(CodePoint codePoint);
    void force(CodePoint codePoint);
    void focus(CodePoint codePoint);

private:
    LessonKey *get(CodePoint codePoint);
    std::vector<LessonKey> m_keys;
};

// Words grouped by the letters in them, `Dictionary` in dictionary.ts.
class Dictionary {
public:
    explicit Dictionary(const QStringList &words = {});
    QStringList find(const Filter &filter) const;

private:
    struct Entry {
        QString value;
        Word codePoints;
    };
    std::vector<Entry> m_words;
    std::unordered_map<CodePoint, std::vector<size_t>> m_byLetter;
};

QStringList loadWordList(const QString &languageId);

using WordGenerator = std::function<QString()>; // Empty when out of words.

// The adaptive lesson, `GuidedLesson` in keybr-lesson/lib/guided.ts: it
// starts with the six most frequent letters, adds the next one once every
// included letter has reached the target speed, and focuses each lesson on
// the weakest included letter.
class GuidedLesson {
public:
    GuidedLesson(LessonSettings settings, std::shared_ptr<PhoneticModel> model, const QStringList &wordList,
                 const QSet<CodePoint> &keyboardCodePoints);

    const std::vector<Letter> &letters() const { return m_model->letters(); }
    const LessonSettings &settings() const { return m_settings; }
    LessonKeys update(const KeyStatsMap &keyStats) const;
    QString generate(const LessonKeys &keys, Rng &rng) const;

private:
    LessonSettings m_settings;
    std::shared_ptr<PhoneticModel> m_model;
    QSet<CodePoint> m_codePoints;
    Dictionary m_dictionary;
};

// Word streams of keybr-lesson/lib/text/words.ts and fragment.ts.
WordGenerator uniqueWords(WordGenerator next);
WordGenerator mangledWords(WordGenerator next, const Language &language, std::vector<Letter> punctuators,
                           double withCapitals, double withPunctuators, Rng &random);
QString generateFragment(double length, const WordGenerator &next, int repeatWords);
