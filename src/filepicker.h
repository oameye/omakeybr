#pragma once

#include <QObject>
#include <QString>
#include <QUrl>

// Adapted from Omacut (https://github.com/omacom/omacut), src/filepicker.h.
//
// Where files are chosen. The portal implementation is the real one; the
// abstract interface lets tests inject a picker that answers at once.
class FilePicker : public QObject {
    Q_OBJECT

public:
    explicit FilePicker(QObject *parent = nullptr) : QObject(parent) {}
    ~FilePicker() override = default;

    // Asks for a results file to import.
    virtual void openResults() = 0;
    // Asks where to write the results; `suggestedName` is only a file name.
    virtual void saveResults(const QString &suggestedName) = 0;

    // Asks for a layout file to import, and where to write one. They answer
    // on their own signals, so results and layouts never take each other's file.
    virtual void openLayout() = 0;
    virtual void saveLayout(const QString &suggestedName) = 0;

signals:
    void layoutOpenSelected(const QUrl &url);
    void layoutSaveSelected(const QUrl &url);
    void layoutFailed(const QString &message);
    void openSelected(const QUrl &url);
    void saveSelected(const QUrl &url);
    void failed(const QString &message);
};
