#pragma once

#include <QObject>
#include <QString>
#include <QThreadPool>

#include <vector>

#include "result.h"

// The results of every finished lesson, kept in one binary file in the
// format keybr.com exports (keybr-result-io), so the file imports there and
// theirs imports here. Counterpart of the local storage in
// keybr-result-loader.
//
// Reads happen once, in the constructor. Writes run on a worker thread so
// the GUI never waits on the disk, and each holds a QEventLoopLocker so the
// application does not quit before it is done.
class ResultStore : public QObject {
    Q_OBJECT
    Q_PROPERTY(QString error READ error NOTIFY errorChanged)
    Q_PROPERTY(int count READ count NOTIFY resultsChanged)

public:
    explicit ResultStore(const QString &path, QObject *parent = nullptr);
    ~ResultStore() override;

    const QString &path() const { return m_path; }
    const std::vector<Result> &results() const { return m_results; }
    int count() const { return static_cast<int>(m_results.size()); }

    // Why the file could not be read, or empty. While set, nothing is
    // written, so a damaged file is never truncated or overwritten.
    const QString &error() const { return m_error; }
    bool writable() const { return m_writable; }
    // Moves a damaged file aside to `<path>.corrupt` and starts empty. The
    // user's decision, never taken on its own.
    bool discardCorrupt();

    // Adds one result and appends its record to the file. Returns false,
    // changing nothing, when the store is not writable or the result has no
    // place in the format (an unknown layout, say).
    bool append(const Result &result);

    struct ImportOutcome {
        int added = 0;
        int skipped = 0; // Results already present, by time stamp.
        QString error;   // Empty on success.
    };
    // Merges the results of a keybr.com export (or the legacy JSON) into the
    // store, skipping those whose time stamp is already there, and rewrites
    // the file. Reading the chosen file is the only synchronous part.
    ImportOutcome importFile(const QString &path);

    // Forgets every result and rewrites the file empty: the profile page's
    // "Reset statistics", asked for by the user. Returns false, changing
    // nothing, when the store is not writable.
    Q_INVOKABLE bool clear();

    // Writes every result to `path`, with the header, so keybr.com can
    // import it. The outcome arrives as exported().
    void exportTo(const QString &path);

    // Blocks until every queued write has finished. For tests and shutdown,
    // never the GUI thread.
    void waitForWrites();

signals:
    void resultsChanged();
    void errorChanged();
    void writeFailed(const QString &message);
    void exported(const QString &path, const QString &error);

private:
    void setError(const QString &message);
    void load();

    QString m_path;
    std::vector<Result> m_results;
    QString m_error;
    bool m_writable = true;
    QThreadPool m_pool; // One thread, so writes land in the order they were queued.
};
