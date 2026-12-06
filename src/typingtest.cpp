#include "typingtest.h"

#include <algorithm>
#include <cmath>

#include "lesson.h"

Duration toDuration(const TypingTestSettings &settings) {
    if (settings.durationValue == 0)
        return {DurationType::Time, 15000};
    return {settings.durationType, settings.durationValue};
}

const std::vector<NamedDuration> &namedDurations() {
    static const std::vector<NamedDuration> durations = {
        {"15 seconds", {DurationType::Time, 15000}},    {"30 seconds", {DurationType::Time, 30000}},
        {"one minute", {DurationType::Time, 60000}},    {"100 characters", {DurationType::Length, 100}},
        {"500 characters", {DurationType::Length, 500}}, {"1000 characters", {DurationType::Length, 1000}},
    };
    return durations;
}

ProgressUpdate computeProgress(const Duration &duration, const std::vector<Step> &steps) {
    ProgressUpdate update;
    const int length = static_cast<int>(steps.size());
    if (length == 0)
        return update;
    const double time = steps.back().timeStamp - steps.front().timeStamp;
    update.progress.time = time;
    update.progress.length = length;
    // `computeSpeed` in keybr-textinput/lib/stats.ts.
    update.progress.speed = time > 0 ? (length / (time / 1000)) * 60 : 0;
    switch (duration.type) {
    case DurationType::Time:
        update.progress.progress = time / duration.value;
        update.completed = time >= duration.value;
        break;
    case DurationType::Length:
        update.progress.progress = length / duration.value;
        update.completed = length >= duration.value;
        break;
    }
    return update;
}

CommonWordsGenerator::CommonWordsGenerator(int wordListSize, const QStringList &wordList, Lcg rng) : m_rng(rng) {
    const qsizetype size = std::min<qsizetype>(std::max(wordListSize, 0), wordList.size());
    m_wordList.assign(wordList.begin(), wordList.begin() + size);
}

QString CommonWordsGenerator::nextWord() { return m_wordList.empty() ? QString() : randomSample(m_wordList, m_rng); }

PseudoWordsGenerator::PseudoWordsGenerator(std::shared_ptr<PhoneticModel> model, Lcg rng)
    : m_model(std::move(model)), m_rng(rng) {}

QString PseudoWordsGenerator::nextWord() { return m_model->nextWord(Filter{}, m_rng); }

BookParagraphsGenerator::BookParagraphsGenerator(int paragraphIndex, const Content &content)
    : m_paragraphs(flattenContent(content)) {
    const int last = std::max(static_cast<int>(m_paragraphs.size()) - 1, 0);
    m_paragraphIndex = std::clamp(paragraphIndex, 0, last);
    if (!m_paragraphs.isEmpty())
        m_words = splitParagraph(m_paragraphs[m_paragraphIndex]);
}

QString BookParagraphsGenerator::nextWord() {
    if (m_paragraphs.isEmpty())
        return QString();
    if (m_wordIndex >= m_words.size()) {
        if (++m_paragraphIndex >= m_paragraphs.size())
            m_paragraphIndex = 0;
        m_words = splitParagraph(m_paragraphs[m_paragraphIndex]);
        m_wordIndex = 0;
    }
    return m_words[m_wordIndex++];
}

void BookParagraphsGenerator::reset(const GeneratorMark &mark) {
    m_paragraphIndex = mark.paragraphIndex;
    if (!m_paragraphs.isEmpty())
        m_words = splitParagraph(m_paragraphs[m_paragraphIndex]);
    m_wordIndex = mark.wordIndex;
}

QuotesGenerator::QuotesGenerator(Lcg rng) : m_rng(rng) {
    // Start with a quote already drawn; the first word comes off its start.
    nextQuote();
}

void QuotesGenerator::nextQuote() {
    const std::vector<Quote> &quotes = allQuotes();
    if (quotes.empty())
        return;
    m_quoteIndex = jsToInt32(m_rng() * static_cast<double>(quotes.size()));
    const Quote &quote = quotes[static_cast<size_t>(m_quoteIndex)];
    m_words = splitParagraph(quote.text + " " + quote.author);
    m_wordIndex = 0;
}

QString QuotesGenerator::nextWord() {
    if (allQuotes().empty())
        return QString();
    if (m_wordIndex >= m_words.size())
        nextQuote();
    return m_words[m_wordIndex++];
}

void QuotesGenerator::reset(const GeneratorMark &mark) {
    m_rng.reset(mark.rng);
    m_quoteIndex = mark.paragraphIndex;
    const std::vector<Quote> &quotes = allQuotes();
    if (!quotes.empty()) {
        const Quote &quote = quotes[static_cast<size_t>(m_quoteIndex)];
        m_words = splitParagraph(quote.text + " " + quote.author);
    }
    m_wordIndex = mark.wordIndex;
}

std::unique_ptr<TextGenerator> makeTextGenerator(const TypingTestSettings &settings, double seed) {
    switch (settings.type) {
    case TextSourceType::CommonWords: {
        const QStringList words = loadWordList(settings.language);
        if (words.isEmpty())
            return nullptr;
        return std::make_unique<CommonWordsGenerator>(settings.wordListSize, words, Lcg(seed));
    }
    case TextSourceType::PseudoWords: {
        auto model = PhoneticModel::load(Language{settings.language});
        if (!model)
            return nullptr;
        return std::make_unique<PseudoWordsGenerator>(std::move(model), Lcg(seed));
    }
    case TextSourceType::Book: {
        const Book *book = findBook(settings.book);
        if (!book)
            book = &defaultBook();
        const std::optional<Content> content = loadBookContent(*book);
        if (!content)
            return nullptr;
        return std::make_unique<BookParagraphsGenerator>(settings.bookParagraphIndex, *content);
    }
    case TextSourceType::Quotes:
        return std::make_unique<QuotesGenerator>(Lcg(seed));
    }
    return nullptr;
}

QString generateExample(TextGenerator &generator, int numWords) {
    QStringList words;
    const GeneratorMark mark = generator.mark();
    while (words.size() < numWords)
        words << generator.nextWord();
    generator.reset(mark);
    return words.join(' ');
}

QString generateLine(TextGenerator &generator, int numCols) {
    QString line;
    while (true) {
        const GeneratorMark mark = generator.mark();
        const QString word = generator.nextWord();
        if (word.isEmpty())
            break; // A source without words would otherwise fill the line with spaces forever.
        if (line.length() > 0 && line.length() + word.length() + 1 > numCols) {
            generator.reset(mark);
            break;
        }
        line += word + ' ';
    }
    return line;
}

QString nextQuote(Rng &random) {
    const std::vector<Quote> &quotes = allQuotes();
    if (quotes.empty())
        return QString();
    const Quote &quote = randomSample(quotes, random);
    return quote.text + " " + quote.author;
}
