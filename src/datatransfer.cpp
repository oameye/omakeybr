#include "datatransfer.h"

#include <QUrl>

#include "backend.h"
#include "filepicker.h"
#include "resultstore.h"

DataTransfer::DataTransfer(ResultStore *store, FilePicker *picker, Backend *backend, QObject *parent)
    : QObject(parent), m_store(store), m_picker(picker), m_backend(backend) {
    connect(m_picker, &FilePicker::openSelected, this, &DataTransfer::importFrom);
    connect(m_picker, &FilePicker::saveSelected, this, &DataTransfer::exportTo);
    connect(m_picker, &FilePicker::failed, this, [this](const QString &message) {
        setOutcome({{"kind", "failure"}, {"error", message}});
        setBusy(false);
    });
    connect(m_store, &ResultStore::exported, this, [this](const QString &path, const QString &error) {
        if (!m_exporting)
            return;
        m_exporting = false;
        setOutcome({{"kind", "export"}, {"count", m_store->count()}, {"path", path}, {"error", error}});
        setBusy(false);
    });
}

void DataTransfer::setOutcome(const QVariantMap &outcome) {
    m_outcome = outcome;
    emit outcomeChanged();
}

void DataTransfer::setBusy(bool busy) {
    if (m_busy == busy)
        return;
    m_busy = busy;
    emit busyChanged();
}

void DataTransfer::importResults() {
    if (m_busy)
        return;
    setBusy(true);
    m_picker->openResults();
}

void DataTransfer::exportResults() {
    if (m_busy)
        return;
    setBusy(true);
    m_picker->saveResults(QStringLiteral("omakeybr-results.data"));
}

void DataTransfer::importFrom(const QUrl &url) {
    if (!m_busy)
        return;
    setBusy(false);
    if (!url.isLocalFile()) {
        setOutcome({{"kind", "failure"}, {"error", tr("Only files on this computer can be imported.")}});
        return;
    }
    const ResultStore::ImportOutcome result = m_store->importFile(url.toLocalFile());
    setOutcome({{"kind", "import"}, {"added", result.added}, {"skipped", result.skipped}, {"error", result.error}});
    // The lesson and its statistics are built from the stored results.
    if (result.added > 0 && m_backend)
        m_backend->reload();
}

void DataTransfer::exportTo(const QUrl &url) {
    if (!m_busy)
        return;
    if (!url.isLocalFile()) {
        setBusy(false);
        setOutcome({{"kind", "failure"}, {"error", tr("Only files on this computer can be written.")}});
        return;
    }
    // A damaged store holds no results, and exporting would write an empty
    // file over the one the user picked.
    if (!m_store->writable()) {
        setBusy(false);
        setOutcome({{"kind", "export"}, {"count", 0}, {"path", url.toLocalFile()}, {"error", m_store->error()}});
        return;
    }
    m_exporting = true;
    m_store->exportTo(url.toLocalFile());
}

bool DataTransfer::discardCorrupt() {
    const bool moved = m_store->discardCorrupt();
    if (moved && m_backend)
        m_backend->reload();
    return moved;
}
