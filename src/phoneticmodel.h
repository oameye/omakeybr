#pragma once

#include <QByteArray>
#include <QLocale>
#include <QSet>
#include <QString>

#include <memory>
#include <optional>
#include <string>
#include <unordered_map>
#include <vector>

#include "rng.h"

using CodePoint = char32_t;
using Word = std::u32string;

QString toQString(const Word &word);
Word toWord(const QString &text);

// A language, `Language` in keybr-keyboard/lib/language.ts: its script,
// alphabet and casing rules. Only the id is stored; the rest comes from the
// compiled-in table (data/keyboard.json), so `Language{"de"}` stays valid.
struct Language {
    QString id = "en";

    bool operator==(const Language &other) const { return id == other.id; }

    // "arabic", "armenian", "cyrillic", "greek", "hebrew", "hiragana", "latin"
    // or "thai"; "latin" for an unknown id.
    QString script() const;
    // "ltr" or "rtl".
    QString direction() const;
    const std::vector<CodePoint> &alphabet() const;
    // Whether the code point can be a letter of this language's script.
    bool includes(CodePoint codePoint) const;
    // Whether the text is made only of the alphabet's letters, case-insensitive.
    bool test(const QString &text) const;
    QString exampleText() const;
    std::vector<CodePoint> exampleLetters() const;

    QString lowerCase(const QString &text) const;
    QString capitalCase(const QString &text) const;
    QString letterName(CodePoint codePoint) const;

    // `Language.ALL`: the languages offered in settings, in upstream order.
    static const std::vector<Language> &all();
    // Every language upstream defines, including those not offered (Japanese).
    static const std::vector<Language> &known();
    static std::optional<Language> find(const QString &id);
};

// `Letter` in keybr-phonetic-model/lib/letter.ts.
struct Letter {
    CodePoint codePoint = 0;
    double f = 0; // Relative frequency.
    QString label;
    bool operator==(const Letter &other) const { return codePoint == other.codePoint; }
};

namespace Letters {
std::vector<Letter> punctuators();
std::vector<Letter> frequencyOrder(std::vector<Letter> letters);
std::vector<Letter> normalize(const std::vector<Letter> &letters);
std::vector<Letter> restrict(const std::vector<Letter> &letters, const QSet<CodePoint> &codePoints);
} // namespace Letters

// `Filter`: the letters words are made of, and one that each word must have.
struct Filter {
    std::optional<QSet<CodePoint>> codePoints;
    std::optional<CodePoint> focused;
    bool includes(CodePoint codePoint) const { return !codePoints || codePoints->contains(codePoint); }
};

// A Markov chain of letters, read from keybr's model-<lang>.data, byte for
// byte as `TransitionTable.load` in transitiontable.ts reads it.
class TransitionTable {
public:
    struct Entry {
        CodePoint codePoint;
        int frequency;
    };
    using Segment = std::vector<Entry>;

    // Empty on malformed data.
    static std::optional<TransitionTable> load(const QByteArray &data);

    int order() const { return m_order; }
    const std::vector<CodePoint> &alphabet() const { return m_alphabet; }
    const Segment &segment(const Word &chain) const;
    std::vector<Letter> letters(const Language &language) const;
    // `toNgram1` and `toNgram2`: how often each letter, and each pair of letters,
    // occurs in the table. Space is in the alphabet; callers skip it.
    std::vector<std::pair<CodePoint, double>> ngram1() const;
    struct Pair {
        CodePoint first, second;
        double frequency;
    };
    std::vector<Pair> ngram2() const;

private:
    int index(CodePoint codePoint) const;

    int m_order = 0;
    std::vector<CodePoint> m_alphabet;
    std::vector<int> m_offsets;
    std::vector<Segment> m_segments;
};

// Words to leave out, `getBlacklist` in blacklist/blacklist.ts. The lists
// ship scrambled, as upstream keeps them.
class Blacklist {
public:
    Blacklist() = default;
    Blacklist(const Language &language, const QByteArray &json);
    bool allow(const QString &word) const;
    static QString unscramble(const QString &word);

private:
    Language m_language;
    QSet<QString> m_words;
};

// Generates pseudo-words of a language, `makePhoneticModel` in
// phoneticmodel.ts, censored as `censor` in censor.ts does.
class PhoneticModel {
public:
    PhoneticModel(const Language &language, TransitionTable table, Blacklist blacklist = {});

    // The language's model and blacklist from the compiled-in data, or null.
    static std::shared_ptr<PhoneticModel> load(const Language &language);

    const Language &language() const { return m_language; }
    const std::vector<Letter> &letters() const { return m_letters; }
    const TransitionTable &table() const { return m_table; }
    // Keeps only the letters the keyboard can type, as `PhoneticModel.restrict`.
    void restrict(const QSet<CodePoint> &codePoints);

    QString nextWord(const Filter &filter, Rng &random) const;

private:
    Word nextRawWord(const Filter &filter, Rng &random) const;
    void walk(Word &word);
    std::vector<const Word *> findPrefixes(const Filter &filter) const;

    Language m_language;
    TransitionTable m_table;
    Blacklist m_blacklist;
    std::vector<Letter> m_letters;
    std::vector<std::unique_ptr<Word>> m_prefixStore;
    std::unordered_map<CodePoint, std::vector<const Word *>> m_prefixes;
};
