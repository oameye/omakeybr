#include "lessons.h"

#include <algorithm>
#include <cmath>

#include "filtertext.h"

namespace {

// A clamp that, like keybr-lang's, applies the upper bound first.
int clampInt(int value, int min, int max) { return std::max(std::min(value, max), min); }

std::shared_ptr<const std::vector<QString>> shared(const QStringList &list) {
    return std::make_shared<const std::vector<QString>>(list.begin(), list.end());
}

// The code points a text lesson keeps: the keyboard's, and with `lettersOnly`
// only the language's letters (no digits or punctuation).
QSet<CodePoint> filterSet(const QSet<CodePoint> &keyboard, const Language &language, bool lettersOnly) {
    if (!lettersOnly)
        return keyboard;
    QSet<CodePoint> set;
    for (CodePoint c : keyboard)
        if (languageIncludes(language, c))
            set.insert(c);
    return set;
}

QString filterAndCase(const QString &text, const QSet<CodePoint> &set, const Language &language, bool lowercase) {
    const QString filtered = filterText(text, set);
    return lowercase ? language.lowerCase(filtered) : filtered;
}

} // namespace

const std::vector<Letter> &digitLetters() {
    static const std::vector<Letter> letters = {
        {0x30, 0.0, "0"},   {0x31, 0.301, "1"}, {0x32, 0.176, "2"}, {0x33, 0.125, "3"}, {0x34, 0.097, "4"},
        {0x35, 0.079, "5"}, {0x36, 0.067, "6"}, {0x37, 0.058, "7"}, {0x38, 0.051, "8"}, {0x39, 0.046, "9"},
    };
    return letters;
}

const std::vector<Letter> &programmingLetters() {
    // For paired characters upstream halves the frequency, since they come in pairs.
    static const std::vector<Letter> letters = [] {
        const std::vector<std::pair<char, double>> table = {
            {'(', 2.5}, {')', 2.4}, {'{', 1.8}, {'}', 1.7}, {'"', 1.7}, {'\'', 1.7}, {',', 1.6}, {';', 1.5},
            {'[', 1.5}, {']', 1.5}, {':', 1.4}, {'.', 1.3}, {'=', 1.2}, {'+', 1.1},  {'-', 1.0}, {'*', 0.9},
            {'/', 0.8}, {'%', 0.7}, {'|', 0.6}, {'&', 0.5}, {'!', 0.4}, {'?', 0.3},  {'<', 0.2}, {'>', 0.1},
            {'_', 0.1}, {'#', 0.1}, {'@', 0.1}, {'$', 0.1}, {'^', 0.1}, {'~', 0.1},  {'\\', 0.1}, {'`', 0.1},
        };
        std::vector<Letter> out;
        for (const auto &[c, f] : table)
            out.push_back({static_cast<CodePoint>(c), f, QString(QChar(c))});
        return out;
    }();
    return letters;
}

WordListLesson::WordListLesson(LessonSettings settings, std::shared_ptr<PhoneticModel> model,
                               const QStringList &wordList, const QSet<CodePoint> &keyboardCodePoints)
    : Lesson(std::move(settings), std::move(model), keyboardCodePoints) {
    for (const QString &word : filterWordList(wordList, m_codePoints))
        if (!m_settings.longWordsOnly || word.length() > 3)
            m_wordList << word;
    m_wordList = m_wordList.mid(0, m_settings.wordListSize);
}

LessonKeys WordListLesson::update(const KeyStatsMap &keyStats) const {
    return LessonKeys::includeAll(keyStats, Target{m_settings.targetSpeed});
}

QString WordListLesson::generate(const LessonKeys &, Rng &rng) const {
    const WordGenerator words =
        mangledWords(uniqueWords(randomWords(shared(m_wordList), rng)), m_model->language(),
                     Letters::restrict(Letters::punctuators(), m_codePoints), m_settings.capitals,
                     m_settings.punctuators, rng);
    return generateFragment(m_settings.length, words, m_settings.repeatWords);
}

BooksLesson::BooksLesson(LessonSettings settings, std::shared_ptr<PhoneticModel> model, const Book &book,
                         const Content &content, const QSet<CodePoint> &keyboardCodePoints)
    : Lesson(std::move(settings), std::move(model), keyboardCodePoints), m_book(book) {
    const Language &language = m_model->language();
    const QSet<CodePoint> set = filterSet(m_codePoints, language, m_settings.booksLettersOnly);
    for (const QString &paragraph : flattenContent(content))
        m_paragraphs << filterAndCase(paragraph, set, language, m_settings.booksLowercase);
    m_paragraphIndex = clampInt(m_settings.paragraphIndex, 0, static_cast<int>(m_paragraphs.size()));
    // The book from the chosen paragraph to its end, then from its start.
    std::vector<QString> words;
    for (qsizetype i = 0; i < m_paragraphs.size(); ++i)
        for (const QString &word : splitParagraph(m_paragraphs[(m_paragraphIndex + i) % m_paragraphs.size()]))
            words.push_back(word);
    m_wordList = std::make_shared<const std::vector<QString>>(std::move(words));
}

LessonKeys BooksLesson::update(const KeyStatsMap &keyStats) const {
    return LessonKeys::includeAll(keyStats, Target{m_settings.targetSpeed});
}

QString BooksLesson::generate(const LessonKeys &, Rng &) const {
    return generateFragment(m_settings.length, wordSequence(m_wordList, m_wordIndex), 1);
}

CustomTextLesson::CustomTextLesson(LessonSettings settings, std::shared_ptr<PhoneticModel> model,
                                   const QSet<CodePoint> &keyboardCodePoints)
    : Lesson(std::move(settings), std::move(model), keyboardCodePoints) {
    const Language &language = m_model->language();
    const QSet<CodePoint> set = filterSet(m_codePoints, language, m_settings.customLettersOnly);
    const QString text = filterAndCase(m_settings.customContent, set, language, m_settings.customLowercase);
    m_wordList = shared(splitWhitespace(text));
}

LessonKeys CustomTextLesson::update(const KeyStatsMap &keyStats) const {
    return LessonKeys::includeAll(keyStats, Target{m_settings.targetSpeed});
}

QString CustomTextLesson::generate(const LessonKeys &, Rng &rng) const {
    const WordGenerator words = m_settings.randomize && !m_wordList->empty()
                                    ? uniqueWords(randomWords(m_wordList, rng))
                                    : wordSequence(m_wordList, m_wordIndex);
    return generateFragment(m_settings.length, words, 1);
}

NumbersLesson::NumbersLesson(LessonSettings settings, std::shared_ptr<PhoneticModel> model,
                             const QSet<CodePoint> &keyboardCodePoints)
    : Lesson(std::move(settings), std::move(model), keyboardCodePoints) {}

LessonKeys NumbersLesson::update(const KeyStatsMap &keyStats) const {
    return LessonKeys::includeAll(keyStats, Target{m_settings.targetSpeed});
}

QString NumbersLesson::generate(const LessonKeys &, Rng &rng) const {
    QStringList words;
    qsizetype total = 0;
    while (total < 50) {
        words << nextWord(rng);
        total += words.last().length();
    }
    return words.join(' ');
}

QString NumbersLesson::nextWord(Rng &rng) const {
    const std::vector<Letter> &digits = digitLetters();
    const std::vector<Letter> nonZero(digits.begin() + 1, digits.end());
    const int length = static_cast<int>(std::floor(3 + rng() * 4));
    QString word;
    CodePoint last = 0;
    for (int i = 0; i < length; ++i) {
        while (true) {
            const Letter &digit = i == 0 ? (m_settings.benford ? weightedRandomSample(nonZero, [](const Letter &l) { return l.f; }, rng)
                                                                : randomSample(nonZero, rng))
                                         : randomSample(digits, rng);
            if (digit.codePoint != last) {
                word += QChar(static_cast<char16_t>(digit.codePoint));
                last = digit.codePoint;
                break;
            }
        }
    }
    return word;
}

CodeLesson::CodeLesson(LessonSettings settings, std::shared_ptr<PhoneticModel> model,
                       const QSet<CodePoint> &keyboardCodePoints)
    : Lesson(std::move(settings), std::move(model), keyboardCodePoints) {}

LessonKeys CodeLesson::update(const KeyStatsMap &keyStats) const {
    return LessonKeys::includeAll(keyStats, Target{m_settings.targetSpeed});
}

QString CodeLesson::generate(const LessonKeys &keys, Rng &rng) const { return generateStyled(keys, rng).text; }

code::StyledText CodeLesson::generateStyled(const LessonKeys &, Rng &rng) const {
    const code::Syntax *syntax = code::findSyntax(m_settings.codeSyntax);
    if (!syntax)
        syntax = code::findSyntax("html"); // Upstream's item settings fall back to their default too.
    return syntax->generateStyled(m_settings.codeFlags, rng);
}

std::unique_ptr<Lesson> makeLesson(const LessonSettings &settings, std::shared_ptr<PhoneticModel> model,
                                   const QStringList &wordList, const QSet<CodePoint> &keyboardCodePoints) {
    switch (settings.type) {
    case LessonType::Guided:
        return std::make_unique<GuidedLesson>(settings, std::move(model), wordList, keyboardCodePoints);
    case LessonType::WordList:
        return std::make_unique<WordListLesson>(settings, std::move(model), wordList, keyboardCodePoints);
    case LessonType::Books: {
        const Book *book = findBook(settings.book);
        if (!book)
            book = &defaultBook();
        const std::optional<Content> content = loadBookContent(*book);
        if (!content)
            return nullptr;
        return std::make_unique<BooksLesson>(settings, std::move(model), *book, *content, keyboardCodePoints);
    }
    case LessonType::Custom:
        return std::make_unique<CustomTextLesson>(settings, std::move(model), keyboardCodePoints);
    case LessonType::Code:
        return std::make_unique<CodeLesson>(settings, std::move(model), keyboardCodePoints);
    case LessonType::Numbers:
        return std::make_unique<NumbersLesson>(settings, std::move(model), keyboardCodePoints);
    }
    return nullptr;
}
