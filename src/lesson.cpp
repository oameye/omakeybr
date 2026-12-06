#include "lesson.h"

#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>

#include <algorithm>
#include <cmath>

std::optional<double> Target::confidence(std::optional<double> timeToType) const {
    if (!timeToType || *timeToType == 0 || !std::isfinite(*timeToType))
        return std::nullopt;
    return speedToTime(targetSpeed) / *timeToType;
}

const std::vector<LessonType> &allLessonTypes() {
    static const std::vector<LessonType> types = {LessonType::Guided, LessonType::WordList, LessonType::Books,
                                                  LessonType::Custom, LessonType::Code,     LessonType::Numbers};
    return types;
}

QString lessonTypeId(LessonType type) {
    switch (type) {
    case LessonType::Guided: return "guided";
    case LessonType::WordList: return "wordlist";
    case LessonType::Books: return "books";
    case LessonType::Custom: return "custom";
    case LessonType::Code: return "code";
    case LessonType::Numbers: return "numbers";
    }
    return "guided";
}

LessonType lessonTypeFromId(const QString &id, LessonType fallback) {
    for (LessonType type : allLessonTypes())
        if (lessonTypeId(type) == id)
            return type;
    return fallback;
}

QString textTypeOf(LessonType type) {
    switch (type) {
    case LessonType::Guided: return "generated";
    case LessonType::WordList:
    case LessonType::Books:
    case LessonType::Custom: return "natural";
    case LessonType::Code: return "code";
    case LessonType::Numbers: return "numbers";
    }
    return "generated";
}

LessonKeys LessonKeys::includeAll(const KeyStatsMap &keyStats, const Target &target) {
    std::vector<LessonKey> keys;
    for (const KeyStats &s : keyStats.all())
        keys.push_back({s.letter(), s.timeToType(), s.bestTimeToType(), target.confidence(s.timeToType()),
                        target.confidence(s.bestTimeToType()), true});
    return LessonKeys(std::move(keys));
}

std::vector<LessonKey> LessonKeys::included() const {
    std::vector<LessonKey> out;
    std::copy_if(m_keys.begin(), m_keys.end(), std::back_inserter(out), [](const LessonKey &k) { return k.included; });
    return out;
}

const LessonKey *LessonKeys::focused() const {
    const auto it = std::find_if(m_keys.begin(), m_keys.end(), [](const LessonKey &k) { return k.focused; });
    return it == m_keys.end() ? nullptr : &*it;
}

const LessonKey *LessonKeys::find(CodePoint codePoint) const {
    const auto it = std::find_if(m_keys.begin(), m_keys.end(),
                                 [&](const LessonKey &k) { return k.letter.codePoint == codePoint; });
    return it == m_keys.end() ? nullptr : &*it;
}

LessonKey *LessonKeys::get(CodePoint codePoint) { return const_cast<LessonKey *>(find(codePoint)); }

void LessonKeys::include(CodePoint codePoint) {
    if (LessonKey *k = get(codePoint))
        k->included = true;
}

void LessonKeys::force(CodePoint codePoint) {
    if (LessonKey *k = get(codePoint))
        k->included = k->forced = true;
}

void LessonKeys::focus(CodePoint codePoint) {
    if (LessonKey *k = get(codePoint))
        k->included = k->focused = true;
}

Dictionary::Dictionary(const QStringList &words) {
    for (const QString &w : words) {
        const size_t index = m_words.size();
        m_words.push_back({w, toWord(w)});
        for (CodePoint c : m_words.back().codePoints) {
            auto &list = m_byLetter[c];
            if (list.empty() || list.back() != index)
                list.push_back(index);
        }
    }
}

QStringList Dictionary::find(const Filter &filter) const {
    std::vector<size_t> candidates;
    if (filter.focused) {
        if (const auto it = m_byLetter.find(*filter.focused); it != m_byLetter.end())
            candidates = it->second;
    } else {
        for (size_t i = 0; i < m_words.size(); ++i)
            candidates.push_back(i);
    }
    QStringList out;
    for (size_t i : candidates) {
        const Entry &e = m_words[i];
        if (std::all_of(e.codePoints.begin(), e.codePoints.end(), [&](CodePoint c) { return filter.includes(c); }))
            out << e.value;
    }
    return out;
}

QStringList loadWordList(const QString &languageId) {
    QFile file(":/data/words/words-" + languageId + ".json");
    QStringList words;
    if (file.open(QIODevice::ReadOnly))
        for (const QJsonValue &v : QJsonDocument::fromJson(file.readAll()).array())
            words << v.toString();
    return words;
}

QStringList filterWordList(const QStringList &words, const QSet<CodePoint> &codePoints) {
    QStringList out;
    for (const QString &w : words) {
        const Word cps = toWord(w);
        if (std::all_of(cps.begin(), cps.end(), [&](CodePoint c) { return codePoints.contains(c); }))
            out << w;
    }
    return out;
}

Lesson::Lesson(LessonSettings settings, std::shared_ptr<PhoneticModel> model, QSet<CodePoint> keyboardCodePoints)
    : m_settings(std::move(settings)), m_model(std::move(model)), m_codePoints(std::move(keyboardCodePoints)) {
    m_model->restrict(m_codePoints);
}

GuidedLesson::GuidedLesson(LessonSettings settings, std::shared_ptr<PhoneticModel> model, const QStringList &wordList,
                           const QSet<CodePoint> &keyboardCodePoints)
    : Lesson(std::move(settings), std::move(model), keyboardCodePoints) {
    QStringList typeable;
    for (const QString &w : filterWordList(wordList, m_codePoints))
        if (w.length() > 2)
            typeable << w;
    m_dictionary = Dictionary(typeable);
}

LessonKeys GuidedLesson::update(const KeyStatsMap &keyStats) const {
    // `#getLetters`: by frequency, or by key weight first when the lesson
    // follows the keyboard (`Letter.weightedFrequencyOrder`).
    std::vector<Letter> letters = Letters::frequencyOrder(m_model->letters());
    if (m_settings.keyboardOrder)
        std::stable_sort(letters.begin(), letters.end(), [this](const Letter &a, const Letter &b) {
            return m_keyWeights.value(a.codePoint, 1000) < m_keyWeights.value(b.codePoint, 1000);
        });
    const int minSize = 6;
    const int maxSize = minSize + static_cast<int>(std::floor((static_cast<int>(letters.size()) - minSize) * m_settings.alphabetSize + 0.5));
    const Target target{m_settings.targetSpeed};

    std::vector<LessonKey> keys;
    for (const Letter &l : letters) {
        const KeyStats &s = keyStats.get(l);
        keys.push_back({l, s.timeToType(), s.bestTimeToType(), target.confidence(s.timeToType()),
                        target.confidence(s.bestTimeToType())});
    }
    LessonKeys lessonKeys(keys);

    for (const LessonKey &key : keys) {
        const std::vector<LessonKey> included = lessonKeys.included();
        const int n = static_cast<int>(included.size());
        if (n < minSize) {
            lessonKeys.include(key.letter.codePoint);
            continue;
        }
        if (n < maxSize) {
            lessonKeys.force(key.letter.codePoint);
            continue;
        }
        if (key.bestConfidence.value_or(0) >= 1) {
            lessonKeys.include(key.letter.codePoint); // Every letter once at target stays in.
            continue;
        }
        const bool allConfident = std::all_of(included.begin(), included.end(), [&](const LessonKey &k) {
            return (m_settings.recoverKeys ? k.confidence : k.bestConfidence).value_or(0) >= 1;
        });
        if (allConfident)
            lessonKeys.include(key.letter.codePoint);
    }

    auto confidenceOf = [&](const LessonKey &k) {
        return (m_settings.recoverKeys ? k.confidence : k.bestConfidence).value_or(0);
    };
    std::vector<LessonKey> weakest;
    for (const LessonKey &k : lessonKeys.included())
        if (confidenceOf(k) < 1)
            weakest.push_back(k);
    std::stable_sort(weakest.begin(), weakest.end(),
                     [&](const LessonKey &a, const LessonKey &b) { return confidenceOf(a) < confidenceOf(b); });
    if (!weakest.empty())
        lessonKeys.focus(weakest.front().letter.codePoint);
    return lessonKeys;
}

QString GuidedLesson::generate(const LessonKeys &keys, Rng &rng) const {
    Filter filter;
    QSet<CodePoint> included;
    for (const LessonKey &k : keys.included())
        included.insert(k.letter.codePoint);
    filter.codePoints = included;
    if (const LessonKey *f = keys.focused())
        filter.focused = f->letter.codePoint;

    auto model = m_model;
    WordGenerator pseudoWords = [model, filter, &rng] { return model->nextWord(filter, rng); };
    WordGenerator generator = pseudoWords;
    if (m_settings.naturalWords) {
        QStringList words = m_dictionary.find(filter).mid(0, 1000);
        while (words.size() < 15) {
            const QString w = pseudoWords();
            if (w.isEmpty())
                break;
            words << w;
        }
        if (words.isEmpty())
            words << "?";
        auto list = std::make_shared<std::vector<QString>>(words.begin(), words.end());
        generator = [list, &rng] { return randomSample(*list, rng); };
    }
    const WordGenerator words =
        mangledWords(uniqueWords(generator), m_model->language(), Letters::restrict(Letters::punctuators(), m_codePoints),
                     m_settings.capitals, m_settings.punctuators, rng);
    return generateFragment(m_settings.length, words, m_settings.repeatWords);
}

WordGenerator randomWords(std::shared_ptr<const std::vector<QString>> wordList, Rng &random) {
    return [wordList, &random] { return wordList->empty() ? QString() : randomSample(*wordList, random); };
}

WordGenerator wordSequence(std::shared_ptr<const std::vector<QString>> wordList, int &cursor) {
    return [wordList, &cursor] {
        const int length = static_cast<int>(wordList->size());
        if (length == 0)
            return QString();
        int index = cursor;
        if (index >= length)
            index = 0;
        cursor = index + 1;
        return (*wordList)[static_cast<size_t>(index)];
    };
}

WordGenerator uniqueWords(WordGenerator next) {
    auto last = std::make_shared<QString>();
    return [next, last] {
        QString word;
        for (int n = 0; n < 3; ++n) {
            word = next();
            if (word.isEmpty())
                return QString();
            if (word != *last) {
                *last = word;
                return word;
            }
        }
        return word;
    };
}

WordGenerator mangledWords(WordGenerator next, const Language &language, std::vector<Letter> punctuators,
                           double withCapitals, double withPunctuators, Rng &random) {
    return [next, language, punctuators, withCapitals, withPunctuators, &random] {
        QString word = next();
        if (word.isEmpty())
            return word;
        if (withCapitals > 0 && withCapitals >= random())
            word = language.capitalCase(word);
        if (withPunctuators > 0 && withPunctuators >= random() && !punctuators.empty()) {
            const Letter &p = weightedRandomSample(punctuators, [](const Letter &l) { return l.f; }, random);
            switch (p.codePoint) {
            case 0x21: word += "!"; break;
            case 0x22: word = "\"" + word + "\""; break;
            case 0x27: word = "'" + word + "'"; break;
            case 0x2c: word += ","; break;
            case 0x2d: word += "-" + next(); break;
            case 0x2e: word += "."; break;
            case 0x3a: word += ":"; break;
            case 0x3b: word += ";"; break;
            case 0x3f: word += "?"; break;
            default: break;
            }
        }
        return word;
    };
}

QString generateFragment(double length, const WordGenerator &next, int repeatWords) {
    const int target = 100 + static_cast<int>(std::floor(length * 100 + 0.5));
    QStringList words;
    qsizetype total = 0;
    while (true) {
        QString word = next();
        if (word.isEmpty())
            word = "?";
        for (int i = 1; i <= repeatWords; ++i) {
            words << word;
            total += word.length();
            if (total >= target)
                return words.join(' ');
        }
    }
}
