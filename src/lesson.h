#pragma once

#include <QHash>
#include <QStringList>

#include <functional>
#include <memory>
#include <optional>

#include "code.h"
#include "phoneticmodel.h"
#include "result.h"

// `LessonType` in keybr-lesson/lib/lessontype.ts.
enum class LessonType { Guided, WordList, Books, Custom, Code, Numbers };

// Every type, in upstream's order, and its id, as `LessonType.ALL` has them.
const std::vector<LessonType> &allLessonTypes();
QString lessonTypeId(LessonType type);
LessonType lessonTypeFromId(const QString &id, LessonType fallback = LessonType::Guided);
// `TextType` id of the results the lesson type makes: "generated", "natural",
// "code" or "numbers" (keybr-result/lib/texttype.ts).
QString textTypeOf(LessonType type);

// The lesson settings keybr keeps under lesson.* (keybr-lesson/lib/settings.ts).
struct LessonSettings {
    LessonType type = LessonType::Guided;
    double length = 0;         // 0..1: fragments of 100..200 characters.
    bool naturalWords = true;  // Real words where enough are typeable.
    double alphabetSize = 0;   // 0..1: letters forced in from the start.
    bool recoverKeys = false;  // Unlock on current speed rather than best.
    bool keyboardOrder = false; // Unlock home row keys first, by key weight.
    double capitals = 0;       // 0..1: chance a word is capitalized.
    double punctuators = 0;    // 0..1: chance a word gets punctuation.
    int repeatWords = 1;       // 1..10.
    double targetSpeed = 175;  // Characters per minute, 75..750.
    int dailyGoal = 30;        // Minutes, 0..120.

    // lesson.wordList.*
    int wordListSize = 1000;   // 10..1000: the most frequent words used.
    bool longWordsOnly = false;
    // lesson.books.*
    QString book = "en-alice-wonderland";
    int paragraphIndex = 0;    // 0..1000: where in the book the lesson starts.
    bool booksLettersOnly = false;
    bool booksLowercase = false;
    // lesson.customText.*
    QString customContent = "The quick brown fox jumps over the lazy dog.";
    bool customLettersOnly = true;
    bool customLowercase = true;
    bool randomize = false;
    // lesson.numbers.*
    bool benford = true;       // First digits follow Benford's law.
    // lesson.code.*
    QString codeSyntax = "html";
    QStringList codeFlags = {"capitals", "comments", "defs", "numbers", "strings", "types"};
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
    // `LessonKeys.includeAll`: every letter of the map, in lesson.
    static LessonKeys includeAll(const KeyStatsMap &keyStats, const Target &target);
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

// `filterWordList` in dictionary.ts: the words made only of these letters.
QStringList filterWordList(const QStringList &words, const QSet<CodePoint> &codePoints);

// A lesson, `Lesson` in keybr-lesson/lib/lesson.ts: which letters it trains,
// which of them the next text uses, and that text. A lesson restricts the
// phonetic model it is given to the keyboard's letters, so it needs a model
// of its own rather than one shared with another lesson.
class Lesson {
public:
    virtual ~Lesson() = default;

    virtual const std::vector<Letter> &letters() const { return m_model->letters(); }
    virtual LessonKeys update(const KeyStatsMap &keyStats) const = 0;
    virtual QString generate(const LessonKeys &keys, Rng &rng) const = 0;
    // The text with the class of each code point, which only code lessons
    // have (upstream's `StyledText`); the others give plain text.
    virtual code::StyledText generateStyled(const LessonKeys &keys, Rng &rng) const {
        return {generate(keys, rng), {}};
    }
    // The `TextType` id its results carry.
    virtual QString textType() const = 0;

    const LessonSettings &settings() const { return m_settings; }
    // The keyboard's key weights (1 home row, 2 top row, 1000 the rest),
    // which order the guided lesson's letters when keyboardOrder is set.
    void setKeyWeights(QHash<CodePoint, int> weights) { m_keyWeights = std::move(weights); }

protected:
    Lesson(LessonSettings settings, std::shared_ptr<PhoneticModel> model, QSet<CodePoint> keyboardCodePoints);

    LessonSettings m_settings;
    std::shared_ptr<PhoneticModel> m_model;
    QSet<CodePoint> m_codePoints;
    QHash<CodePoint, int> m_keyWeights;
};

// The adaptive lesson, `GuidedLesson` in keybr-lesson/lib/guided.ts: it
// starts with the six most frequent letters, adds the next one once every
// included letter has reached the target speed, and focuses each lesson on
// the weakest included letter.
class GuidedLesson : public Lesson {
public:
    GuidedLesson(LessonSettings settings, std::shared_ptr<PhoneticModel> model, const QStringList &wordList,
                 const QSet<CodePoint> &keyboardCodePoints);

    LessonKeys update(const KeyStatsMap &keyStats) const override;
    QString generate(const LessonKeys &keys, Rng &rng) const override;
    QString textType() const override { return "generated"; }

private:
    Dictionary m_dictionary;
};

// Word streams of keybr-lesson/lib/text/words.ts and fragment.ts.
// `randomWords`: a random word of the list, or none when it is empty.
WordGenerator randomWords(std::shared_ptr<const std::vector<QString>> wordList, Rng &random);
// `wordSequence`: the words in order, wrapping around; `cursor` is where to
// continue, shared with the lesson so it survives between texts.
WordGenerator wordSequence(std::shared_ptr<const std::vector<QString>> wordList, int &cursor);
WordGenerator uniqueWords(WordGenerator next);
WordGenerator mangledWords(WordGenerator next, const Language &language, std::vector<Letter> punctuators,
                           double withCapitals, double withPunctuators, Rng &random);
QString generateFragment(double length, const WordGenerator &next, int repeatWords);
