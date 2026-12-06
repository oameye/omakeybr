#pragma once

#include <QObject>
#include <QVariantMap>

class Backend;
class FilePicker;
class ResultStore;

// Imports results from, and exports them to, a file the user picks. The
// picker is a parameter so tests answer without a dialog; the outcome is
// structured, not text, so the view translates it in the language it shows.
class DataTransfer : public QObject {
    Q_OBJECT
    // The last action's result: `kind` is "import", "export" or "failure"
    // (empty before the first). Import carries `added`, `skipped` and `error`;
    // export carries `count`, `path` and `error`; failure carries `error`.
    Q_PROPERTY(QVariantMap outcome READ outcome NOTIFY outcomeChanged)
    // An action is waiting for the user's choice or for its write.
    Q_PROPERTY(bool busy READ busy NOTIFY busyChanged)

public:
    // None of the pointers is owned. `backend` may be null.
    DataTransfer(ResultStore *store, FilePicker *picker, Backend *backend, QObject *parent = nullptr);

    QVariantMap outcome() const { return m_outcome; }
    bool busy() const { return m_busy; }

    Q_INVOKABLE void importResults();
    Q_INVOKABLE void exportResults();
    // Moves a damaged results file aside and starts empty. The view asks
    // first. Returns whether the file was moved.
    Q_INVOKABLE bool discardCorrupt();

signals:
    void outcomeChanged();
    void busyChanged();

private:
    void setOutcome(const QVariantMap &outcome);
    void setBusy(bool busy);
    void importFrom(const QUrl &url);
    void exportTo(const QUrl &url);

    ResultStore *m_store;
    FilePicker *m_picker;
    Backend *m_backend;
    QVariantMap m_outcome;
    bool m_busy = false;
    bool m_exporting = false; // A write is under way, so exported() is ours.
};
