#pragma once

#include <QString>
#include <QStringList>

#include <optional>
#include <vector>

// A book of keybr-content (keybr-content/lib/books/book.ts), without the
// cover image, which the app does not show.
struct Book {
    QString id;
    QString languageId;
    QString title;
    QString author;
};

const std::vector<Book> &allBooks();
const Book *findBook(const QString &id);
// The first book, which upstream's `lesson.books.book` defaults to.
const Book &defaultBook();

// A book's text, `Content` in books/types.ts: chapters of paragraphs.
struct Chapter {
    QString title;
    QStringList paragraphs;
};
using Content = std::vector<Chapter>;

// `loadContent` in keybr-content-books/lib/load.ts, from the compiled-in data.
std::optional<Content> loadBookContent(const Book &book);

// `flattenContent` and `splitParagraph` in books/util.ts.
QStringList flattenContent(const Content &content);
QStringList splitParagraph(const QString &paragraph);

// Quotes of keybr-content-quotes: the text, then the author.
struct Quote {
    QString text;
    QString author;
};
const std::vector<Quote> &allQuotes();
