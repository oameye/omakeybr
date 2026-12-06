#pragma once

#include <QSet>
#include <QString>
#include <QStringList>

#include <map>
#include <memory>
#include <vector>

#include "rng.h"

// A port of keybr-code: context-free grammars of programming languages that
// generate snippets, with `:if(flag)` conditions the lesson's flags switch.
namespace code {

// `Prod` in keybr-code/lib/ast.ts, one node of a rule's right-hand side.
struct Prod {
    enum class Kind { Lit, Ref, Seq, Alt, Opt, Span, Cond };
    Kind kind = Kind::Lit;
    QString text;                               // The literal, the rule name, the class or the flag.
    double f = 1;                               // Opt: the probability.
    bool inv = false;                           // Cond: the flag must be off.
    std::vector<std::shared_ptr<const Prod>> children; // Seq and Alt; Opt, Span and Cond hold one.
};
using ProdPtr = std::shared_ptr<const Prod>;
using Rules = std::map<QString, ProdPtr>;

// `Grammar`: rules, and the grammars composed in to look names up in.
struct Grammar {
    Rules rules;
    std::vector<Grammar> composes;
};

// `findRule` in ast.ts; null when no grammar has the rule.
ProdPtr findRule(const Grammar &grammar, const QString &name);

// `pruneCond` in prune.ts: the grammar without the branches the flags switch off.
Grammar pruneCond(const Grammar &grammar, const QSet<QString> &flags);

// The class of a piece of text, the `cls` of a `{ span, cls }` node. keybr's
// text input colors keyword, string, number and comment; any other class only
// keeps its spaces (see `Output::append`) and is drawn as plain text.
enum class Cls { None, Other, Keyword, String, Number, Comment };

// The class a `cls` name stands for.
Cls classOf(const QString &name);

// `Output` in output.ts: text up to a limit, with whitespace held back until
// something follows it, so the text never ends in a space.
class Output {
public:
    struct Stop {}; // Thrown when the limit is reached.
    explicit Output(int limit = 1000) : m_limit(limit) {}
    const QString &text() const { return m_text; }
    // The class of each code point of `text()`, as upstream's styled spans hold it.
    const std::vector<Cls> &classes() const { return m_classes; }
    int length() const { return m_length + static_cast<int>(m_separator.length()); }
    void separate(const QString &text);
    // Text in a class (anything but `Cls::None`) keeps its spaces.
    void append(const QString &text, Cls cls);

private:
    int m_limit;
    QString m_text;
    std::vector<Cls> m_classes;
    int m_parts = 0;
    int m_length = 0;
    QString m_separator;
};

// `generate` in generate.ts: walks a pruned grammar from `start`, drawing
// from `rng`, and appends to `output` until the grammar ends or the output
// is full (which throws `Output::Stop`).
void generate(const Grammar &grammar, const QString &start, Output &output, Rng &rng);

// Text with the class of each of its code points.
struct StyledText {
    QString text;
    std::vector<Cls> classes;
};

// `Syntax` in syntax.ts.
struct Syntax {
    QString id;
    QString name;
    Grammar grammar;
    QString start;
    QSet<QString> flags; // The flags the grammar's own rules test.

    // Snippets of about 200 characters, as `Syntax.generate` makes them.
    QString generate(const QStringList &flags, Rng &rng) const;
    StyledText generateStyled(const QStringList &flags, Rng &rng) const;
};

// `Syntax.ALL`, in upstream's order, and `Syntax.FLAGS`.
const std::vector<Syntax> &allSyntaxes();
const Syntax *findSyntax(const QString &id);
QStringList allFlags();

} // namespace code
