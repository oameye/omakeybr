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

signals:
    void openSelected(const QUrl &url);
    void saveSelected(const QUrl &url);
    void failed(const QString &message);
};
