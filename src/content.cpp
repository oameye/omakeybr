#include "content.h"

#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>

#include "filtertext.h"

const std::vector<Book> &allBooks() {
    static const std::vector<Book> books = {
        {"en-alice-wonderland", "en", QString::fromUtf8("Alice’s Adventures in Wonderland"), "Lewis Carroll"},
        {"en-jekyll-hyde", "en", "The Strange Case Of Dr. Jekyll And Mr. Hyde", "Robert Louis Stevenson"},
        {"en-call-wild", "en", "The Call of the Wild", "Jack London"},
        {"es-marianela", "es", "Marianela", QString::fromUtf8("Benito Pérez Galdós")},
        {"de-alice-wonderland", "de", QString::fromUtf8("Alice’s Abenteuer im Wunderland"),
         "Lewis Carroll, Antonie Zimmermann"},
        {"fr-alice-wonderland", "fr", QString::fromUtf8("Aventures D’Alice Au Pays Des Merveilles"),
         QString::fromUtf8("Lewis Carroll, Henri Bué")},
    };
    return books;
}

const Book *findBook(const QString &id) {
    for (const Book &book : allBooks())
        if (book.id == id)
            return &book;
    return nullptr;
}

const Book &defaultBook() { return allBooks().front(); }

std::optional<Content> loadBookContent(const Book &book) {
    QFile file(":/data/books/" + book.id + ".json");
    if (!file.open(QIODevice::ReadOnly))
        return std::nullopt;
    Content content;
    for (const QJsonValue &chapter : QJsonDocument::fromJson(file.readAll()).array()) {
        const QJsonArray pair = chapter.toArray();
        Chapter c;
        c.title = pair.at(0).toString();
        for (const QJsonValue &paragraph : pair.at(1).toArray())
            c.paragraphs << paragraph.toString();
        content.push_back(std::move(c));
    }
    return content;
}

QStringList flattenContent(const Content &content) {
    QStringList paragraphs;
    for (const Chapter &chapter : content)
        paragraphs << chapter.paragraphs;
    return paragraphs;
}

QStringList splitParagraph(const QString &paragraph) { return splitWhitespace(paragraph); }

const std::vector<Quote> &allQuotes() {
    static const std::vector<Quote> quotes = [] {
        std::vector<Quote> list;
        QFile file(":/data/quotes.json");
        if (file.open(QIODevice::ReadOnly))
            for (const QJsonValue &v : QJsonDocument::fromJson(file.readAll()).array()) {
                const QJsonArray pair = v.toArray();
                list.push_back({pair.at(0).toString(), pair.at(1).toString()});
            }
        return list;
    }();
    return quotes;
}
