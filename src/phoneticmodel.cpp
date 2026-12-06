#include "phoneticmodel.h"

#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>

#include <algorithm>
#include <cmath>

namespace {
constexpr int minLength = 3;
constexpr int maxLength = 10;
constexpr CodePoint space = 0x20;
const QByteArray signature = "keybr.com";
} // namespace

QString toQString(const Word &word) { return QString::fromUcs4(word.data(), static_cast<qsizetype>(word.size())); }

Word toWord(const QString &text) {
    const QList<uint> ucs4 = text.toUcs4();
    return Word(ucs4.begin(), ucs4.end());
}

namespace Letters {

std::vector<Letter> punctuators() {
    return {{0x2c, 9.0, ","}, {0x2e, 8.0, "."}, {0x21, 2.0, "!"}, {0x3f, 2.0, "?"}, {0x3b, 1.0, ";"},
            {0x3a, 1.0, ":"}, {0x27, 1.0, "'"}, {0x22, 1.0, "\""}, {0x2d, 1.0, "-"}};
}

std::vector<Letter> frequencyOrder(std::vector<Letter> letters) {
    std::stable_sort(letters.begin(), letters.end(), [](const Letter &a, const Letter &b) {
        return a.f != b.f ? a.f > b.f : a.codePoint < b.codePoint;
    });
    return letters;
}

std::vector<Letter> normalize(const std::vector<Letter> &letters) {
    double sum = 0;
    for (const Letter &l : letters)
        sum += l.f;
    std::vector<Letter> out;
    for (const Letter &l : letters)
        out.push_back({l.codePoint, sum > 0 ? l.f / sum : 0, l.label});
    return out;
}

std::vector<Letter> restrict(const std::vector<Letter> &letters, const QSet<CodePoint> &codePoints) {
    std::vector<Letter> out;
    std::copy_if(letters.begin(), letters.end(), std::back_inserter(out),
                 [&](const Letter &l) { return codePoints.contains(l.codePoint); });
    return out;
}

} // namespace Letters

std::optional<TransitionTable> TransitionTable::load(const QByteArray &data) {
    const auto *bytes = reinterpret_cast<const uchar *>(data.constData());
    const qsizetype size = data.size();
    qsizetype at = 0;
    auto u8 = [&](bool &ok) -> int {
        if (at >= size) {
            ok = false;
            return 0;
        }
        return bytes[at++];
    };
    bool ok = true;
    for (char c : signature)
        if (u8(ok) != static_cast<uchar>(c) || !ok)
            return std::nullopt;
    TransitionTable table;
    table.m_order = u8(ok);
    const int alphabetSize = u8(ok);
    for (int i = 0; i < alphabetSize && ok; ++i) {
        const int hi = u8(ok), lo = u8(ok); // Big-endian, as DataView reads it.
        table.m_alphabet.push_back(static_cast<CodePoint>(hi << 8 | lo));
    }
    if (!ok || table.m_order < 1)
        return std::nullopt;
    for (int i = 0; i < table.m_order; ++i)
        table.m_offsets.push_back(static_cast<int>(std::pow(alphabetSize, table.m_order - i - 1)));
    const int segments = static_cast<int>(std::pow(alphabetSize, table.m_order - 1));
    table.m_segments.reserve(segments);
    for (int s = 0; s < segments; ++s) {
        Segment segment;
        const int length = u8(ok);
        if (!ok || length > alphabetSize)
            return std::nullopt;
        for (int e = 0; e < length; ++e) {
            const int index = u8(ok), frequency = u8(ok);
            if (!ok || index >= alphabetSize || frequency == 0)
                return std::nullopt;
            segment.push_back({table.m_alphabet[index], frequency});
        }
        table.m_segments.push_back(std::move(segment));
    }
    if (at != size)
        return std::nullopt;
    return table;
}

int TransitionTable::index(CodePoint codePoint) const {
    const auto it = std::find(m_alphabet.begin(), m_alphabet.end(), codePoint);
    return it == m_alphabet.end() ? -1 : static_cast<int>(it - m_alphabet.begin());
}

const TransitionTable::Segment &TransitionTable::segment(const Word &chain) const {
    // `Chain.segmentIndex`: the last order-1 letters, padded with spaces. An
    // unknown letter gives index -1, as indexOf does upstream.
    const auto length = static_cast<long>(chain.size());
    long index = 0;
    for (int i = 0; i < m_order - 1; ++i) {
        const long at = length - m_order + i + 1;
        CodePoint codePoint = at >= 0 && at < length ? chain[static_cast<size_t>(at)] : 0;
        if (codePoint == 0)
            codePoint = space;
        index += static_cast<long>(this->index(codePoint)) * m_offsets[static_cast<size_t>(i + 1)];
    }
    static const Segment empty;
    if (index < 0 || index >= static_cast<long>(m_segments.size()))
        return empty;
    return m_segments[static_cast<size_t>(index)];
}

std::vector<Letter> TransitionTable::letters(const Language &language) const {
    std::vector<double> sums(m_alphabet.size(), 0);
    for (const Segment &segment : m_segments)
        for (const Entry &e : segment)
            sums[static_cast<size_t>(index(e.codePoint))] += e.frequency;
    std::vector<Letter> out;
    for (size_t i = 0; i < m_alphabet.size(); ++i)
        out.push_back({m_alphabet[i], sums[i], language.letterName(m_alphabet[i])});
    return out;
}

std::vector<std::pair<CodePoint, double>> TransitionTable::ngram1() const {
    std::vector<double> sums(m_alphabet.size(), 0);
    for (const Segment &segment : m_segments)
        for (const Entry &e : segment)
            sums[static_cast<size_t>(index(e.codePoint))] += e.frequency;
    std::vector<std::pair<CodePoint, double>> out;
    for (size_t i = 0; i < m_alphabet.size(); ++i)
        if (sums[i] > 0)
            out.emplace_back(m_alphabet[i], sums[i]);
    return out;
}

std::vector<TransitionTable::Pair> TransitionTable::ngram2() const {
    // Segment i follows the letter at i modulo the alphabet size, as toNgram2
    // walks it. A letter pair recurs across segments, so the frequencies are
    // summed into one alphabet by alphabet matrix, as Ngram2.add does.
    const size_t size = m_alphabet.size();
    std::vector<double> matrix(size * size, 0.0);
    size_t at = 0;
    for (const Segment &segment : m_segments) {
        for (const Entry &e : segment)
            if (const int j = index(e.codePoint); j >= 0)
                matrix[at * size + static_cast<size_t>(j)] += e.frequency;
        if (++at == size)
            at = 0;
    }
    std::vector<Pair> out;
    for (size_t i = 0; i < size; ++i)
        for (size_t j = 0; j < size; ++j)
            if (matrix[i * size + j] > 0)
                out.push_back({m_alphabet[i], m_alphabet[j], matrix[i * size + j]});
    return out;
}

Blacklist::Blacklist(const Language &language, const QByteArray &json) : m_language(language) {
    for (const QJsonValue &v : QJsonDocument::fromJson(json).array())
        m_words.insert(unscramble(v.toString()));
}

QString Blacklist::unscramble(const QString &word) {
    const Word a = toWord(word);
    const size_t length = a.size();
    if (length == 0)
        return word;
    Word s(length, 0);
    for (size_t i = 0; i < length; ++i)
        s[i] = a[(23 * i + 13) % length];
    return toQString(s);
}

bool Blacklist::allow(const QString &word) const { return m_words.isEmpty() || !m_words.contains(m_language.lowerCase(word)); }

PhoneticModel::PhoneticModel(const Language &language, TransitionTable table, Blacklist blacklist)
    : m_language(language), m_table(std::move(table)), m_blacklist(std::move(blacklist)) {
    std::vector<Letter> letters;
    for (const Letter &l : m_table.letters(language))
        if (l.codePoint != space)
            letters.push_back(l);
    m_letters = Letters::normalize(letters);
    for (CodePoint c : m_table.alphabet())
        m_prefixes[c];
    Word word;
    walk(word);
}

std::shared_ptr<PhoneticModel> PhoneticModel::load(const Language &language) {
    QFile file(":/data/models/model-" + language.id + ".data");
    if (!file.open(QIODevice::ReadOnly))
        return nullptr;
    auto table = TransitionTable::load(file.readAll());
    if (!table)
        return nullptr;
    Blacklist blacklist;
    if (QFile list(":/data/blacklist/blacklist-" + language.id + ".json"); list.open(QIODevice::ReadOnly))
        blacklist = Blacklist(language, list.readAll());
    return std::make_shared<PhoneticModel>(language, std::move(*table), std::move(blacklist));
}

void PhoneticModel::restrict(const QSet<CodePoint> &codePoints) { m_letters = Letters::restrict(m_letters, codePoints); }

void PhoneticModel::walk(Word &word) {
    // `PrefixList`: every prefix up to minLength letters, filed under its last
    // letter. Upstream files a prefix once per distinct letter in it, which
    // weights its draw; that is kept so the same seed draws the same prefix.
    for (const TransitionTable::Entry &e : m_table.segment(word)) {
        if (e.codePoint == space)
            continue;
        word.push_back(e.codePoint);
        m_prefixStore.push_back(std::make_unique<Word>(word));
        const Word *prefix = m_prefixStore.back().get();
        QSet<CodePoint> distinct(word.begin(), word.end());
        for (qsizetype i = 0; i < distinct.size(); ++i)
            m_prefixes[e.codePoint].push_back(prefix);
        if (static_cast<int>(word.size()) < minLength)
            walk(word);
        word.pop_back();
    }
}

std::vector<const Word *> PhoneticModel::findPrefixes(const Filter &filter) const {
    std::vector<const Word *> found;
    if (!filter.focused)
        return found;
    const auto it = m_prefixes.find(*filter.focused);
    if (it != m_prefixes.end())
        for (const Word *prefix : it->second)
            if (std::all_of(prefix->begin(), prefix->end(), [&](CodePoint c) { return filter.includes(c); }))
                found.push_back(prefix);
    return found;
}

Word PhoneticModel::nextRawWord(const Filter &filter, Rng &random) const {
    std::vector<const Word *> prefixes = findPrefixes(filter);
    Word fallback;
    if (filter.focused && prefixes.empty()) {
        fallback = Word(1, *filter.focused);
        prefixes.push_back(&fallback);
    }
    Word word;
    int attempt = 0;
    auto retry = [&]() {
        if (attempt >= 5)
            return false;
        ++attempt;
        word.clear();
        if (!prefixes.empty())
            word = *randomSample(prefixes, random);
        return true;
    };
    retry();
    while (true) {
        struct Weighted {
            CodePoint codePoint;
            double frequency;
        };
        std::vector<Weighted> entries;
        for (const TransitionTable::Entry &e : m_table.segment(word)) {
            if (e.codePoint == space) {
                if (static_cast<int>(word.size()) < minLength)
                    continue; // Too short to end yet.
                // Boosting the space makes shorter words.
                entries.push_back({e.codePoint, e.frequency * std::pow(1.3, static_cast<double>(word.size()))});
            } else if (filter.includes(e.codePoint)) {
                entries.push_back({e.codePoint, static_cast<double>(e.frequency)});
            }
        }
        if (entries.empty()) {
            if (retry())
                continue;
            return word;
        }
        const Weighted &entry = weightedRandomSample(entries, [](const Weighted &w) { return w.frequency; }, random);
        if (entry.codePoint == space)
            return word;
        if (static_cast<int>(word.size()) > maxLength) {
            if (retry())
                continue;
            return word;
        }
        word.push_back(entry.codePoint);
    }
}

QString PhoneticModel::nextWord(const Filter &filter, Rng &random) const {
    while (true) {
        const QString word = toQString(nextRawWord(filter, random));
        if (m_blacklist.allow(word))
            return word;
    }
}
