#pragma once

#include <QObject>
#include <QString>
#include <QStringList>
#include <QVariantList>
#include <QVariantMap>

#include "keyboardoptions.h"

class ResultStore;
class Settings;
class Translator;

// The options the settings view offers, with display names in the user's
// language, as lists of {id, name} maps. The keyboard lists follow the
// keyboard settings, because a layout fits only some languages, and a
// geometry only some layouts. Changing one keeps the combination valid, as
// KeyboardOptions does, and writes every setting that changed with it.
class SettingsCatalog : public QObject {
    Q_OBJECT
    // Display names, which change with the language of the interface.
    Q_PROPERTY(QVariantList languages READ languages NOTIFY keyboardChanged)
    Q_PROPERTY(QVariantList layouts READ layouts NOTIFY keyboardChanged)
    Q_PROPERTY(QVariantList geometries READ geometries NOTIFY keyboardChanged)
    // Empty for a layout that brings its own zones.
    Q_PROPERTY(QVariantList zones READ zones NOTIFY keyboardChanged)
    // The ids the settings fit to, which can differ from the stored ones: a
    // stored layout of another script is replaced by the language's own.
    Q_PROPERTY(QString languageId READ languageId NOTIFY keyboardChanged)
    Q_PROPERTY(QString layoutId READ layoutId NOTIFY keyboardChanged)
    Q_PROPERTY(QString geometryId READ geometryId NOTIFY keyboardChanged)
    Q_PROPERTY(QString zonesId READ zonesId NOTIFY keyboardChanged)
    // Whether the layout can be emulated; layouts with dead keys cannot.
    Q_PROPERTY(bool layoutEmulates READ layoutEmulates NOTIFY keyboardChanged)
    // The language's example letters that the board can type, as code
    // points, for the preview's pointer to walk through.
    Q_PROPERTY(QList<int> exampleLetters READ exampleLetters NOTIFY keyboardChanged)
    // keybr's example sentence in the language's script, for the text
    // appearance preview.
    Q_PROPERTY(QString exampleText READ exampleText NOTIFY keyboardChanged)

    // keybr's text font: the fonts that cover the keyboard language's script
    // ({id, name, family, families, weight, italic}), the id of the one in use
    // (the stored one when the script allows it, else the first), and that one
    // for `font.family`, `font.weight` and `font.italic`.
    Q_PROPERTY(QVariantList fonts READ fonts NOTIFY textFontChanged)
    Q_PROPERTY(QString fontId READ fontId NOTIFY textFontChanged)
    Q_PROPERTY(QVariantMap textFont READ textFont NOTIFY textFontChanged)

    Q_PROPERTY(QVariantList lessonTypes READ lessonTypes NOTIFY namesChanged)
    Q_PROPERTY(QVariantList caretShapes READ caretShapes NOTIFY namesChanged)
    Q_PROPERTY(QVariantList caretMovements READ caretMovements NOTIFY namesChanged)
    Q_PROPERTY(QVariantList whitespaceStyles READ whitespaceStyles NOTIFY namesChanged)
    Q_PROPERTY(QVariantList playSoundsModes READ playSoundsModes NOTIFY namesChanged)
    Q_PROPERTY(QVariantList soundThemes READ soundThemes NOTIFY namesChanged)
    Q_PROPERTY(QVariantList speedUnits READ speedUnits NOTIFY namesChanged)
    Q_PROPERTY(QVariantList books READ books NOTIFY namesChanged)
    Q_PROPERTY(QVariantList syntaxes READ syntaxes NOTIFY namesChanged)
    Q_PROPERTY(QVariantList customExamples READ customExamples NOTIFY namesChanged)

    // The flags of the chosen syntax's grammar, in a fixed order.
    Q_PROPERTY(QStringList syntaxFlags READ syntaxFlags NOTIFY lessonChanged)
    // How many paragraphs the chosen book has.
    Q_PROPERTY(int paragraphCount READ paragraphCount NOTIFY lessonChanged)
    // keybr's BookPreview: {title, author, chapters, paragraphs, words,
    // unique, characters, average} of the chosen book.
    Q_PROPERTY(QVariantMap bookInfo READ bookInfo NOTIFY lessonChanged)
    // keybr's ParagraphPreview: {index, text, current} for the chosen
    // paragraph and up to two on either side.
    Q_PROPERTY(QVariantList paragraphItems READ paragraphItems NOTIFY lessonChanged)

    // keybr's lesson preview: the lesson the current settings make, from the
    // key statistics of the stored results of this layout family, as
    // upstream's `LessonPreview` does. The letters in lesson order with
    // their state, the focused one's label, and the text with a fixed seed.
    Q_PROPERTY(QVariantList previewKeys READ previewKeys NOTIFY previewChanged)
    Q_PROPERTY(QString previewFocus READ previewFocus NOTIFY previewChanged)
    Q_PROPERTY(QString previewText READ previewText NOTIFY previewChanged)
    // The preview text as the TextBoard reads it (`packChar`): every character
    // untyped, with its class when a code lesson has one.
    Q_PROPERTY(QList<int> previewChars READ previewChars NOTIFY previewChanged)
    // The word list lesson's words, and the count and mean length of the words
    // of it or of the custom text: {count, unique, average}.
    Q_PROPERTY(QString wordListText READ wordListText NOTIFY previewChanged)
    Q_PROPERTY(QVariantMap wordListStats READ wordListStats NOTIFY previewChanged)
    Q_PROPERTY(QVariantMap customStats READ customStats NOTIFY previewChanged)

public:
    // Follows `translator`, when given, to rename everything on a language switch.
    // `store`, when given, supplies the results the preview's key statistics
    // are made from and rebuilds the preview when they change.
    explicit SettingsCatalog(Settings *settings, Translator *translator = nullptr, ResultStore *store = nullptr,
                             QObject *parent = nullptr);

    QVariantList languages() const;
    QVariantList layouts() const;
    QVariantList geometries() const;
    QVariantList zones() const;
    QString languageId() const;
    QString layoutId() const;
    QString geometryId() const;
    QString zonesId() const;
    bool layoutEmulates() const;
    QList<int> exampleLetters() const;
    QString exampleText() const;
    QVariantList lessonTypes() const;
    QVariantList fonts() const;
    QString fontId() const;
    QVariantMap textFont() const;
    QVariantList caretShapes() const;
    QVariantList caretMovements() const;
    QVariantList whitespaceStyles() const;
    QVariantList playSoundsModes() const;
    QVariantList soundThemes() const;
    QVariantList speedUnits() const;
    QVariantList books() const;
    QVariantList syntaxes() const;
    QVariantList customExamples() const;
    QStringList syntaxFlags() const;
    int paragraphCount() const;
    QVariantMap bookInfo() const;
    QVariantList paragraphItems() const;
    QVariantList previewKeys() const;
    QString previewFocus() const;
    QString previewText() const;
    QList<int> previewChars() const;
    QString wordListText() const;
    QVariantMap wordListStats() const;
    QVariantMap customStats() const;

    // Each writes the keyboard settings that the choice changes. An unknown
    // id, or one that does not fit the rest, changes nothing.
    Q_INVOKABLE void setLanguage(const QString &id);
    Q_INVOKABLE void setLayout(const QString &id);
    Q_INVOKABLE void setGeometry(const QString &id);
    Q_INVOKABLE void setZones(const QString &id);
    // Picks a book and starts it at its first paragraph, as keybr does.
    Q_INVOKABLE void setBook(const QString &id);

    // The display names, for tests and for the lists above.
    static QString languageName(const QString &id);
    static QString layoutName(const QString &name);

signals:
    void keyboardChanged();
    void textFontChanged();
    void namesChanged();
    void lessonChanged();
    void previewChanged();

private:
    KeyboardOptions options() const;
    void apply(const KeyboardOptions &options);
    // The book's paragraphs, kept until another book is chosen.
    const QStringList &paragraphs() const;

    // Builds the preview once per change of the lesson or keyboard settings.
    void buildPreview() const;

    Settings *m_settings;
    ResultStore *m_store;
    mutable bool m_previewValid = false;
    mutable QVariantList m_previewKeys;
    mutable QString m_previewFocus;
    mutable QString m_previewText;
    mutable QList<int> m_previewChars;
    mutable QString m_wordListText;
    mutable QVariantMap m_wordListStats;
    mutable QString m_bookId;
    mutable QStringList m_paragraphs;
    mutable QVariantMap m_bookInfo;
};
