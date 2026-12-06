#pragma once

#include <QString>

#include <memory>
#include <optional>
#include <vector>

#include "content.h"
#include "phoneticmodel.h"
#include "rng.h"
#include "textinput.h"

// The typing test's text generation and settings, from keybr's
// packages/page-typing-test (settings.ts, generators/, session/duration.ts).

// `TextSourceType` in settings.ts. Quotes is an addition: upstream has the
// quotes data but its typing test does not offer them.
enum class TextSourceType { CommonWords = 1, PseudoWords = 2, Book = 3, Quotes = 4 };

// `DurationType` and `Duration` in session/types.ts: a test lasts a time
// (milliseconds) or a number of characters.
enum class DurationType { Time = 1, Length = 2 };
struct Duration {
    DurationType type = DurationType::Time;
    double value = 15000;
};

// The settings of the typing test, `typingTestProps` in settings.ts.
struct TypingTestSettings {
    TextSourceType type = TextSourceType::CommonWords;
    QString language = "en";             // For words and pseudo-words.
    int wordListSize = 1000;             // 10..1000.
    QString book = "en-alice-wonderland";
    int bookParagraphIndex = 0;          // 0..1000.
    DurationType durationType = DurationType::Time;
    double durationValue = 0;            // 0 means 15 seconds.
};

// `toDuration`: the chosen duration, 15 seconds when none is set.
Duration toDuration(const TypingTestSettings &settings);

// The durations the page offers, `durations` in session/duration.ts.
struct NamedDuration {
    QString label;
    Duration duration;
};
const std::vector<NamedDuration> &namedDurations();

// How far a test has got, `Progress` in session/types.ts.
struct Progress {
    double time = 0;     // Milliseconds passed.
    int length = 0;      // Characters typed.
    double progress = 0; // 0..1 and beyond when it overruns.
    double speed = 0;    // Characters per minute so far.
};
struct ProgressUpdate {
    Progress progress;
    bool completed = false;
};
// `computeProgress` in session/duration.ts.
ProgressUpdate computeProgress(const Duration &duration, const std::vector<Step> &steps);

// Where a generator is, to go back to it: `TextGenerator.mark` and `reset`.
struct GeneratorMark {
    int32_t rng = 0;
    int paragraphIndex = 0; // The paragraph (or quote) being read.
    int wordIndex = 0;
};

// `TextGenerator` in generators/types.ts: an endless stream of words.
class TextGenerator {
public:
    virtual ~TextGenerator() = default;
    virtual QString nextWord() = 0;
    virtual GeneratorMark mark() const = 0;
    virtual void reset(const GeneratorMark &mark) = 0;
};

// `CommonWordsGenerator`: random words of the list's first `wordListSize`.
class CommonWordsGenerator : public TextGenerator {
public:
    CommonWordsGenerator(int wordListSize, const QStringList &wordList, Lcg rng = Lcg(1));
    QString nextWord() override;
    GeneratorMark mark() const override { return {m_rng.mark(), 0, 0}; }
    void reset(const GeneratorMark &mark) override { m_rng.reset(mark.rng); }

private:
    std::vector<QString> m_wordList;
    Lcg m_rng;
};

// `PseudoWordsGenerator`: words of a language's phonetic model, unfiltered.
class PseudoWordsGenerator : public TextGenerator {
public:
    PseudoWordsGenerator(std::shared_ptr<PhoneticModel> model, Lcg rng = Lcg(1));
    QString nextWord() override;
    GeneratorMark mark() const override { return {m_rng.mark(), 0, 0}; }
    void reset(const GeneratorMark &mark) override { m_rng.reset(mark.rng); }

private:
    std::shared_ptr<PhoneticModel> m_model;
    Lcg m_rng;
};

// `BookParagraphsGenerator`: a book's words in order from a paragraph, on to
// the next one and round to the start. Unlike upstream, a paragraph index
// past the last paragraph starts at the last one rather than failing.
class BookParagraphsGenerator : public TextGenerator {
public:
    BookParagraphsGenerator(int paragraphIndex, const Content &content);
    QString nextWord() override;
    GeneratorMark mark() const override { return {0, m_paragraphIndex, m_wordIndex}; }
    void reset(const GeneratorMark &mark) override;

private:
    QStringList m_paragraphs;
    int m_paragraphIndex = 0;
    QStringList m_words;
    int m_wordIndex = 0;
};

// Quotes with their authors, `nextQuote` in keybr-content-quotes, word by word.
class QuotesGenerator : public TextGenerator {
public:
    explicit QuotesGenerator(Lcg rng = Lcg(1));
    QString nextWord() override;
    GeneratorMark mark() const override { return {m_rng.mark(), m_quoteIndex, m_wordIndex}; }
    void reset(const GeneratorMark &mark) override;

private:
    void nextQuote();
    Lcg m_rng;
    int m_quoteIndex = 0;
    QStringList m_words;
    int m_wordIndex = 0;
};

// The generator the settings choose, as `TextGeneratorLoader` makes it, with
// `seed` (upstream uses the time) for the random sources. Null when the
// language or book has no data.
std::unique_ptr<TextGenerator> makeTextGenerator(const TypingTestSettings &settings, double seed);

// `generateExample` in generators/example.ts: a sample of words, after which
// the generator is where it was.
QString generateExample(TextGenerator &generator, int numWords = 20);

// `Session.#generateLine`: words and a trailing space each, for as long as
// the line stays within `numCols` characters.
QString generateLine(TextGenerator &generator, int numCols);

// `nextQuote` in keybr-content-quotes/lib/index.ts: "<text> <author>".
QString nextQuote(Rng &random);
