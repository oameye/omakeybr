#include "resultstore.h"

#include <QDir>
#include <QEventLoopLocker>
#include <QFile>
#include <QFileInfo>
#include <QRunnable>
#include <QSaveFile>

#include <algorithm>
#include <cmath>
#include <functional>
#include <memory>
#include <unordered_set>

#include "resultio.h"

namespace {

// A write job that keeps the event loop alive until it finishes.
class WriteJob : public QRunnable {
public:
    using Work = std::function<QString()>; // Returns an error message, empty on success.
    using Done = std::function<void(const QString &)>;

    WriteJob(Work work, Done done)
        : m_locker(std::make_unique<QEventLoopLocker>()), m_work(std::move(work)), m_done(std::move(done)) {}

    void run() override {
        const QString error = m_work();
        m_done(error);
        m_locker.reset();
    }

private:
    std::unique_ptr<QEventLoopLocker> m_locker;
    Work m_work;
    Done m_done;
};

QString makeParentDirectory(const QString &path) {
    const QDir parent = QFileInfo(path).dir();
    if (!parent.exists() && !QDir().mkpath(parent.absolutePath()))
        return QStringLiteral("Cannot create %1").arg(parent.absolutePath());
    return {};
}

// Replaces the file at once or not at all: a crash leaves the old file.
QString saveWhole(const QString &path, const QByteArray &data) {
    if (const QString error = makeParentDirectory(path); !error.isEmpty())
        return error;
    QSaveFile file(path);
    file.setDirectWriteFallback(false);
    if (!file.open(QIODevice::WriteOnly))
        return QStringLiteral("Cannot write %1: %2").arg(path, file.errorString());
    if (file.write(data) != data.size() || !file.commit())
        return QStringLiteral("Cannot write %1: %2").arg(path, file.errorString());
    return {};
}

// Adds records to the end, with the header first when the file is new.
QString appendRecords(const QString &path, const QByteArray &records) {
    if (const QString error = makeParentDirectory(path); !error.isEmpty())
        return error;
    QFile file(path);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Append))
        return QStringLiteral("Cannot write %1: %2").arg(path, file.errorString());
    const QByteArray data = file.size() == 0 ? ResultIo::header() + records : records;
    // One write, so a crash cannot leave half a record behind a good one.
    if (file.write(data) != data.size() || !file.flush())
        return QStringLiteral("Cannot write %1: %2").arg(path, file.errorString());
    file.close();
    return {};
}

qint64 seconds(const Result &r) { return static_cast<qint64>(std::llround(r.timeStamp / 1000)); }

bool storable(const Result &result) {
    BinaryWriter scratch;
    return ResultIo::writeResult(scratch, result);
}

} // namespace

ResultStore::ResultStore(const QString &path, QObject *parent) : QObject(parent), m_path(path) {
    m_pool.setMaxThreadCount(1);
    load();
}

ResultStore::~ResultStore() { m_pool.waitForDone(); }

void ResultStore::setError(const QString &message) {
    if (m_error == message)
        return;
    m_error = message;
    emit errorChanged();
}

void ResultStore::load() {
    m_results.clear();
    m_writable = true;
    QFile file(m_path);
    if (!file.exists())
        return;
    if (!file.open(QIODevice::ReadOnly)) {
        m_writable = false;
        m_error = QStringLiteral("Cannot read %1: %2").arg(m_path, file.errorString());
        return;
    }
    ResultIo::ParseOutcome outcome = ResultIo::parseFile(file.readAll());
    if (!outcome.ok()) {
        m_writable = false;
        m_error = QStringLiteral("%1 is damaged: %2").arg(m_path, outcome.error);
        return;
    }
    m_results = std::move(outcome.results);
}

bool ResultStore::discardCorrupt() {
    if (m_writable)
        return false;
    const QString aside = m_path + QStringLiteral(".corrupt");
    QFile::remove(aside);
    if (!QFile::rename(m_path, aside))
        return false;
    load();
    setError({});
    emit resultsChanged();
    return true;
}

bool ResultStore::append(const Result &result) {
    if (!m_writable || !storable(result))
        return false;
    m_results.push_back(result);
    const QByteArray records = ResultIo::fileChunk({result});
    const QString path = m_path;
    m_pool.start(new WriteJob([path, records] { return appendRecords(path, records); },
                              [this](const QString &error) {
                                  if (!error.isEmpty())
                                      QMetaObject::invokeMethod(this, [this, error] { emit writeFailed(error); },
                                                                Qt::QueuedConnection);
                              }));
    emit resultsChanged();
    return true;
}

ResultStore::ImportOutcome ResultStore::importFile(const QString &path) {
    ImportOutcome outcome;
    if (!m_writable) {
        outcome.error = m_error;
        return outcome;
    }
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        outcome.error = QStringLiteral("Cannot read %1: %2").arg(path, file.errorString());
        return outcome;
    }
    ResultIo::ParseOutcome parsed = ResultIo::parseAny(file.readAll());
    if (!parsed.ok()) {
        outcome.error = parsed.error;
        return outcome;
    }
    std::unordered_set<qint64> known;
    for (const Result &r : m_results)
        known.insert(seconds(r));
    for (Result &r : parsed.results) {
        if (!storable(r) || !known.insert(seconds(r)).second) {
            ++outcome.skipped;
            continue;
        }
        m_results.push_back(std::move(r));
        ++outcome.added;
    }
    if (outcome.added == 0)
        return outcome;
    std::stable_sort(m_results.begin(), m_results.end(),
                     [](const Result &a, const Result &b) { return a.timeStamp < b.timeStamp; });
    const QByteArray data = ResultIo::formatFile(m_results);
    const QString target = m_path;
    m_pool.start(new WriteJob([target, data] { return saveWhole(target, data); },
                              [this](const QString &error) {
                                  if (!error.isEmpty())
                                      QMetaObject::invokeMethod(this, [this, error] { emit writeFailed(error); },
                                                                Qt::QueuedConnection);
                              }));
    emit resultsChanged();
    return outcome;
}

bool ResultStore::clear() {
    if (!m_writable)
        return false;
    m_results.clear();
    const QByteArray data = ResultIo::formatFile(m_results);
    const QString target = m_path;
    m_pool.start(new WriteJob([target, data] { return saveWhole(target, data); },
                              [this](const QString &error) {
                                  if (!error.isEmpty())
                                      QMetaObject::invokeMethod(this, [this, error] { emit writeFailed(error); },
                                                                Qt::QueuedConnection);
                              }));
    emit resultsChanged();
    return true;
}

void ResultStore::exportTo(const QString &path) {
    const QByteArray data = ResultIo::formatFile(m_results);
    m_pool.start(new WriteJob([path, data] { return saveWhole(path, data); },
                              [this, path](const QString &error) {
                                  QMetaObject::invokeMethod(this, [this, path, error] { emit exported(path, error); },
                                                            Qt::QueuedConnection);
                              }));
}

void ResultStore::waitForWrites() { m_pool.waitForDone(); }
