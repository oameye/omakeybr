#pragma once

#include <QHash>

#include <functional>
#include <map>
#include <vector>

#include "phoneticmodel.h"

// One typed character, `Step` in keybr-textinput/lib/textinput.ts.
struct Step {
    double timeStamp = 0; // Milliseconds.
    CodePoint codePoint = 0;
    double timeToType = 0; // Milliseconds since the previous character.
    bool typo = false;
};

// Per-letter counts of one lesson, `Histogram` in keybr-textinput.
struct Sample {
    CodePoint codePoint = 0;
    int hitCount = 0;
    int missCount = 0;
    int timeToType = 0;
};

class Histogram {
public:
    Histogram() = default;
    explicit Histogram(std::vector<Sample> samples);
    static Histogram fromSteps(const std::vector<Step> &steps);

    const std::map<CodePoint, Sample> &samples() const { return m_samples; }
    int complexity() const { return static_cast<int>(m_samples.size()); }
    const Sample *get(CodePoint codePoint) const;
    bool validate() const;

private:
    std::map<CodePoint, Sample> m_samples; // Ordered by code point.
};

bool validateSample(const Sample &sample);

// `Stats` and `makeStats` in keybr-textinput/lib/stats.ts.
struct Stats {
    int time = 0;
    double speed = 0;
    int length = 0;
    int errors = 0;
    double accuracy = 0;
    Histogram histogram;
};
Stats makeStats(const std::vector<Step> &steps);

struct TextInputSettings {
    bool stopOnError = true;
    bool forgiveErrors = true;
    bool spaceSkipsWords = false;
};

// How each character of the lesson shows, `Attr` in keybr-textinput/lib/chars.ts.
enum class CharAttr { Normal, Hit, Miss, Garbage, Cursor };

struct Char {
    CodePoint codePoint = 0;
    CharAttr attr = CharAttr::Normal;
    // A `code::Cls` as an int, of a character not typed yet; 0 is none.
    int cls = 0;
};

// What the TextBoard reads: code point << 6 | class << 3 | attribute, so a
// keystroke repaints from one small list rather than a list of maps.
inline int packChar(const Char &c) {
    return static_cast<int>(c.codePoint << 6 | static_cast<unsigned>(c.cls) << 3 | static_cast<unsigned>(c.attr));
}

enum class Feedback { Succeeded, Recovered, Failed };

// Follows the typing against a text: `TextInput` in keybr-textinput, with its
// stop-on-error, forgiven slips, and space-skips-word behaviors.
class TextInput {
public:
    // `classes` holds a `code::Cls` for each code point of `text`, or is empty.
    TextInput(const QString &text, TextInputSettings settings, QList<int> classes = {});

    const QString &text() const { return m_text; }
    int length() const { return static_cast<int>(m_chars.size()); }
    int pos() const { return static_cast<int>(m_steps.size()); }
    bool completed() const { return pos() == length(); }
    const std::vector<Step> &steps() const { return m_steps; }
    // What to draw: typed, garbage, the cursor, then the rest.
    const std::vector<Char> &chars() const { return m_output; }

    // Called for every step as it is added, and never taken back, unlike
    // `steps()` which Ctrl+Backspace shortens (`onStep` in textinput.ts).
    void setStepCallback(std::function<void(const Step &)> callback) { m_onStep = std::move(callback); }

    void reset();
    Feedback appendChar(double timeStamp, CodePoint codePoint, double timeToType);
    Feedback clearChar();
    Feedback clearWord();

private:
    struct TypedStep {
        Step step;
        Char ch;
    };
    CodePoint at(int index) const { return m_chars[static_cast<size_t>(index)]; }
    void addStep(const Step &step, Char ch);
    void skipWord(double timeStamp);
    bool handleReplacedCharacter();
    bool handleSkippedCharacter();
    Feedback finish(Feedback feedback);

    QString m_text;
    TextInputSettings m_settings;
    std::vector<CodePoint> m_chars;
    QList<int> m_classes;
    std::vector<TypedStep> m_typed;
    std::vector<Step> m_steps;
    std::vector<TypedStep> m_garbage;
    bool m_typo = false;
    std::vector<Char> m_output;
    std::function<void(const Step &)> m_onStep;
};

// `filterText.normalize`: a look-alike folded to the character keyboards
// type (curly quotes to straight), from keybr-unicode/lib/normalize.ts.
CodePoint normalizeCodePoint(CodePoint codePoint);
