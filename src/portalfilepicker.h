#pragma once

#include <QVariantMap>

#include "filepicker.h"

class QDBusPendingCallWatcher;

// Adapted from Omacut (https://github.com/omacom/omacut), src/portalfilepicker.h.
//
// Open and save dialogs through xdg-desktop-portal (org.freedesktop.portal.FileChooser),
// never QFileDialog, which can fall back to Qt's own non-native dialog.
class PortalFilePicker : public FilePicker {
    Q_OBJECT

public:
    explicit PortalFilePicker(QObject *parent = nullptr);
    ~PortalFilePicker() override;

    void openResults() override;
    void saveResults(const QString &suggestedName) override;
    void openLayout() override;
    void saveLayout(const QString &suggestedName) override;

private slots:
    void handleResponse(uint response, const QVariantMap &results);

private:
    enum class Action { None, Open, Save, OpenLayout, SaveLayout };
    // Reports a failure on the signal that belongs to the action.
    void fail(Action action, const QString &message);

    void requestFile(const QString &method, const QString &title, QVariantMap options, Action action);
    bool connectToRequestPath(const QString &path);
    void clearPending();
    // Best-effort Close of the pending portal request, if there is one.
    void closePendingRequest();

    QString m_pendingPath;
    Action m_pendingAction = Action::None;
    // Bumped per request, so a late reply for a replaced request is ignored.
    int m_pendingGeneration = 0;
    QDBusPendingCallWatcher *m_pendingWatcher = nullptr;
};
