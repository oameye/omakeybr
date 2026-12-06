#pragma once

#include "code.h"
#include "content.h"
#include "lesson.h"

// The lessons besides the guided one, from keybr-lesson/lib.

// `Letter.digits` and `Letter.programming` in keybr-phonetic-model/lib/letter.ts.
const std::vector<Letter> &digitLetters();
const std::vector<Letter> &programmingLetters();

// Words of the language's frequency list, random ones, `WordListLesson` in
// wordlist.ts. The list is cut to the typeable words, then to the
// `wordListSize` most frequent.
class WordListLesson : public Lesson {
public:
    WordListLesson(LessonSettings settings, std::shared_ptr<PhoneticModel> model, const QStringList &wordList,
                   const QSet<CodePoint> &keyboardCodePoints);

    LessonKeys update(const KeyStatsMap &keyStats) const override;
    QString generate(const LessonKeys &keys, Rng &rng) const override;
    QString textType() const override { return "natural"; }
    const QStringList &wordList() const { return m_wordList; }

private:
    QStringList m_wordList;
};

// A book read paragraph by paragraph, `BooksLesson` in books.ts. Each text
// continues where the last one stopped; the paragraphs are filtered to what
// the keyboard types, and the book starts at `paragraphIndex`.
class BooksLesson : public Lesson {
public:
    BooksLesson(LessonSettings settings, std::shared_ptr<PhoneticModel> model, const Book &book,
                const Content &content, const QSet<CodePoint> &keyboardCodePoints);

    LessonKeys update(const KeyStatsMap &keyStats) const override;
    QString generate(const LessonKeys &keys, Rng &rng) const override;
    QString textType() const override { return "natural"; }
    const Book &book() const { return m_book; }
    const QStringList &paragraphs() const { return m_paragraphs; }
    int paragraphIndex() const { return m_paragraphIndex; }
    // The word the next text starts with, within the list rotated to start
    // at the paragraph.
    int wordIndex() const { return m_wordIndex; }

private:
    Book m_book;
    QStringList m_paragraphs;
    int m_paragraphIndex = 0;
    std::shared_ptr<const std::vector<QString>> m_wordList;
    mutable int m_wordIndex = 0; // The cursor `generate` advances.
};

// The user's own text, `CustomTextLesson` in customtext.ts, in order or
// shuffled word by word.
class CustomTextLesson : public Lesson {
public:
    CustomTextLesson(LessonSettings settings, std::shared_ptr<PhoneticModel> model,
                     const QSet<CodePoint> &keyboardCodePoints);

    LessonKeys update(const KeyStatsMap &keyStats) const override;
    QString generate(const LessonKeys &keys, Rng &rng) const override;
    QString textType() const override { return "natural"; }
    const std::vector<QString> &wordList() const { return *m_wordList; }

private:
    std::shared_ptr<const std::vector<QString>> m_wordList;
    mutable int m_wordIndex = 0;
};

// Numbers of three to six digits, `NumbersLesson` in numbers.ts.
class NumbersLesson : public Lesson {
public:
    NumbersLesson(LessonSettings settings, std::shared_ptr<PhoneticModel> model,
                  const QSet<CodePoint> &keyboardCodePoints);

    const std::vector<Letter> &letters() const override { return digitLetters(); }
    LessonKeys update(const KeyStatsMap &keyStats) const override;
    QString generate(const LessonKeys &keys, Rng &rng) const override;
    QString textType() const override { return "numbers"; }
    QString nextWord(Rng &rng) const;
};

// Snippets of a programming language, `CodeLesson` in code.ts.
class CodeLesson : public Lesson {
public:
    CodeLesson(LessonSettings settings, std::shared_ptr<PhoneticModel> model,
               const QSet<CodePoint> &keyboardCodePoints);

    const std::vector<Letter> &letters() const override { return programmingLetters(); }
    LessonKeys update(const KeyStatsMap &keyStats) const override;
    QString generate(const LessonKeys &keys, Rng &rng) const override;
    code::StyledText generateStyled(const LessonKeys &keys, Rng &rng) const override;
    QString textType() const override { return "code"; }
};

// Builds the lesson the settings choose. `wordList` is the model language's
// frequency list (`loadWordList`), used by the guided and word list lessons.
// `model` is restricted to the keyboard in place, so pass one per lesson. A
// books lesson reads `settings.book` from the compiled-in data, and null
// comes back when that book is unknown.
std::unique_ptr<Lesson> makeLesson(const LessonSettings &settings, std::shared_ptr<PhoneticModel> model,
                                   const QStringList &wordList, const QSet<CodePoint> &keyboardCodePoints);
