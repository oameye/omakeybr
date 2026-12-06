#include "code.h"

#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>

#include <cmath>

namespace code {

namespace {

ProdPtr parseProd(const QJsonValue &value) {
    auto node = std::make_shared<Prod>();
    if (value.isString()) {
        node->kind = Prod::Kind::Lit;
        node->text = value.toString();
        return node;
    }
    const QJsonObject o = value.toObject();
    auto child = [&](const char *key) { node->children.push_back(parseProd(o.value(key))); };
    if (o.contains("cond")) {
        node->kind = Prod::Kind::Cond;
        node->text = o.value("flag").toString();
        node->inv = o.value("inv").toBool();
        child("cond");
    } else if (o.contains("span")) {
        node->kind = Prod::Kind::Span;
        node->text = o.value("cls").toString();
        child("span");
    } else if (o.contains("opt")) {
        node->kind = Prod::Kind::Opt;
        node->f = o.contains("f") ? o.value("f").toDouble() : 1;
        child("opt");
    } else if (o.contains("seq") || o.contains("alt")) {
        const bool seq = o.contains("seq");
        node->kind = seq ? Prod::Kind::Seq : Prod::Kind::Alt;
        for (const QJsonValue &v : o.value(seq ? "seq" : "alt").toArray())
            node->children.push_back(parseProd(v));
    } else {
        node->kind = Prod::Kind::Ref;
        node->text = o.value("ref").toString();
    }
    return node;
}

Rules parseRules(const QJsonObject &object) {
    Rules rules;
    for (auto it = object.begin(); it != object.end(); ++it)
        rules[it.key()] = parseProd(it.value());
    return rules;
}

// The rule sets of data/code/grammars.json, by the name of upstream's file.
const std::map<QString, Rules> &ruleSets() {
    static const std::map<QString, Rules> sets = [] {
        std::map<QString, Rules> m;
        QFile file(":/data/code/grammars.json");
        if (file.open(QIODevice::ReadOnly)) {
            const QJsonObject all = QJsonDocument::fromJson(file.readAll()).object();
            for (auto it = all.begin(); it != all.end(); ++it)
                m[it.key()] = parseRules(it.value().toObject());
        }
        return m;
    }();
    return sets;
}

// `compose` in ast.ts, with the rule sets named after upstream's files.
Grammar compose(const QString &main, const QStringList &rest) {
    Grammar grammar;
    grammar.rules = ruleSets().at(main);
    for (const QString &name : rest)
        grammar.composes.push_back({ruleSets().at(name), {}});
    return grammar;
}

// `findFlags` in find-flags.ts.
void collectFlags(const Prod &p, QSet<QString> &flags) {
    switch (p.kind) {
    case Prod::Kind::Cond:
        flags.insert(p.text);
        [[fallthrough]];
    case Prod::Kind::Span:
    case Prod::Kind::Opt:
    case Prod::Kind::Seq:
    case Prod::Kind::Alt:
        for (const ProdPtr &child : p.children)
            collectFlags(*child, flags);
        break;
    default:
        break;
    }
}

Syntax makeSyntax(const QString &id, const QString &name, const QString &lang, const QStringList &composed,
                  const QString &start = "start") {
    Syntax syntax{id, name, compose(lang, composed), start, {}};
    for (const auto &[ruleName, rule] : syntax.grammar.rules)
        collectFlags(*rule, syntax.flags);
    return syntax;
}

bool hasFlag(const QSet<QString> &flags, const QString &flag) { return flags.contains(flag) || flags.contains("*"); }

ProdPtr literal(const QString &text) {
    auto node = std::make_shared<Prod>();
    node->text = text;
    return node;
}

ProdPtr prune(const ProdPtr &p, const QSet<QString> &flags) {
    switch (p->kind) {
    case Prod::Kind::Cond:
        return hasFlag(flags, p->text) != p->inv ? p->children.front() : nullptr;
    case Prod::Kind::Span:
    case Prod::Kind::Opt: {
        ProdPtr inner = prune(p->children.front(), flags);
        if (!inner)
            return nullptr;
        auto node = std::make_shared<Prod>(*p);
        node->children = {inner};
        return node;
    }
    case Prod::Kind::Seq:
    case Prod::Kind::Alt: {
        auto node = std::make_shared<Prod>(*p);
        node->children.clear();
        for (const ProdPtr &child : p->children)
            if (ProdPtr pruned = prune(child, flags))
                node->children.push_back(pruned);
        return node->children.empty() ? nullptr : node;
    }
    default:
        return p;
    }
}

Rules pruneRules(const Rules &rules, const QSet<QString> &flags) {
    Rules out;
    for (const auto &[name, rule] : rules) {
        ProdPtr pruned = prune(rule, flags);
        out[name] = pruned ? pruned : literal("");
    }
    return out;
}

// What `visit` in generate.ts needs while it walks.
struct Walker {
    const Grammar &grammar;
    Output &output;
    Rng &rng;
    std::vector<Cls> classes; // The enclosing spans, the innermost last.
    // The alternative each `alt` took last, so it never repeats back to back.
    std::map<const Prod *, ProdPtr> last;

    // JavaScript compares literals by value and everything else by identity.
    static bool same(const ProdPtr &a, const ProdPtr &b) {
        if (!a || !b)
            return false;
        if (a->kind == Prod::Kind::Lit && b->kind == Prod::Kind::Lit)
            return a->text == b->text;
        return a == b;
    }

    ProdPtr choose(const Prod &alt) {
        const auto &a = alt.children;
        if (a.size() <= 1)
            return a.front();
        const ProdPtr prev = last.count(&alt) ? last[&alt] : nullptr;
        while (true) {
            const ProdPtr next = a[static_cast<size_t>(std::floor(rng() * static_cast<double>(a.size())))];
            if (!same(prev, next)) {
                last[&alt] = next;
                return next;
            }
        }
    }

    void visit(const Prod &p) {
        switch (p.kind) {
        case Prod::Kind::Cond:
            return; // Unreachable: the grammar is pruned.
        case Prod::Kind::Span:
            classes.push_back(classOf(p.text));
            visit(*p.children.front());
            classes.pop_back();
            return;
        case Prod::Kind::Opt:
            if (p.f == 1 || p.f > rng())
                visit(*p.children.front());
            return;
        case Prod::Kind::Seq:
            for (const ProdPtr &child : p.children)
                visit(*child);
            return;
        case Prod::Kind::Alt:
            visit(*choose(p));
            return;
        case Prod::Kind::Ref:
            if (const ProdPtr rule = findRule(grammar, p.text))
                visit(*rule);
            return;
        case Prod::Kind::Lit:
            output.append(p.text, classes.empty() ? Cls::None : classes.back());
            return;
        }
    }
};

} // namespace

ProdPtr findRule(const Grammar &grammar, const QString &name) {
    if (const auto it = grammar.rules.find(name); it != grammar.rules.end())
        return it->second;
    for (const Grammar &composed : grammar.composes)
        if (ProdPtr rule = findRule(composed, name))
            return rule;
    return nullptr;
}

Grammar pruneCond(const Grammar &grammar, const QSet<QString> &flags) {
    Grammar out;
    out.rules = pruneRules(grammar.rules, flags);
    for (const Grammar &composed : grammar.composes)
        out.composes.push_back(pruneCond(composed, flags));
    return out;
}

void Output::separate(const QString &text) {
    if (m_parts > 0) {
        const int length = static_cast<int>(text.length());
        if (length > 0 && m_length + length > m_limit)
            throw Stop{};
        m_separator = text;
    }
}

Cls classOf(const QString &name) {
    if (name == "keyword")
        return Cls::Keyword;
    if (name == "string")
        return Cls::String;
    if (name == "number")
        return Cls::Number;
    if (name == "comment")
        return Cls::Comment;
    return Cls::Other;
}

void Output::append(const QString &text, Cls cls) {
    if ((text == " " || text == "\n" || text == "\t") && cls == Cls::None) {
        separate(text);
        return;
    }
    const int length = static_cast<int>(text.length());
    if (length > 0) {
        if (m_length + static_cast<int>(m_separator.length()) + length > m_limit)
            throw Stop{};
        if (!m_separator.isEmpty()) {
            m_text += m_separator;
            m_classes.insert(m_classes.end(), static_cast<size_t>(m_separator.toUcs4().size()), Cls::None);
            ++m_parts;
            m_length += static_cast<int>(m_separator.length());
            m_separator.clear();
        }
        m_text += text;
        m_classes.insert(m_classes.end(), static_cast<size_t>(text.toUcs4().size()), cls);
        ++m_parts;
        m_length += length;
    }
}

void generate(const Grammar &grammar, const QString &start, Output &output, Rng &rng) {
    Walker walker{grammar, output, rng, {}, {}};
    if (const ProdPtr rule = findRule(grammar, start))
        walker.visit(*rule);
}

StyledText Syntax::generateStyled(const QStringList &enabled, Rng &rng) const {
    QSet<QString> flagSet(enabled.begin(), enabled.end());
    const Grammar pruned = pruneCond(grammar, flagSet);
    Output output(200);
    while (true) {
        try {
            if (output.length() > 0)
                output.separate(" ");
            code::generate(pruned, start, output, rng);
        } catch (const Output::Stop &) {
            break;
        }
    }
    return {output.text(), output.classes()};
}

QString Syntax::generate(const QStringList &enabled, Rng &rng) const { return generateStyled(enabled, rng).text; }

const std::vector<Syntax> &allSyntaxes() {
    static const QStringList common = {"_keywords", "_ident", "_literals", "_comments"};
    static const std::vector<Syntax> syntaxes = {
        makeSyntax("cpp", "C/C++", "lang_cpp", common),
        makeSyntax("cpp_fproto", "C/C++ Function Prototypes", "lang_cpp", common, "start_fproto"),
        makeSyntax("cpp_stmt", "C/C++ Statements", "lang_cpp", common, "start_stmt"),
        makeSyntax("csharp", "C#", "lang_csharp", common),
        makeSyntax("css", "CSS", "lang_html_css", {"_keywords"}, "css"),
        makeSyntax("go", "Go", "lang_go", common),
        makeSyntax("html", "HTML", "lang_html_css", {"_keywords"}, "html"),
        makeSyntax("java", "Java", "lang_java", common),
        makeSyntax("javascript_exp", "Java Script Expressions", "lang_javascript", common),
        makeSyntax("php", "PHP", "lang_php", common),
        makeSyntax("php_laravel", "PHP Laravel", "lang_php", common, "start_laravel"),
        makeSyntax("python", "Python", "lang_python", common),
        makeSyntax("regex", "Regex", "lang_regex", {}),
        makeSyntax("rust", "Rust", "lang_rust", common),
        makeSyntax("shell", "Shell", "lang_shell", {}),
        makeSyntax("typescript", "TypeScript", "lang_typescript", common),
    };
    return syntaxes;
}

const Syntax *findSyntax(const QString &id) {
    for (const Syntax &syntax : allSyntaxes())
        if (syntax.id == id)
            return &syntax;
    return nullptr;
}

QStringList allFlags() { return {"capitals", "comments", "defs", "numbers", "strings", "types"}; }

} // namespace code
