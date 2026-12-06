#pragma once

#include <QObject>
#include <QString>
#include <QUrl>
#include <QVariantList>
#include <QVariantMap>

#include "layoutbuilder.h"

class FilePicker;

// The state behind keybr's custom layout designer (keybr-keyboard-ui/lib/custom):
// the layout being built, the selected key, live import and the import and
// export of layout files. Like upstream it keeps nothing on disk, so a new
// session, or closing the designer, starts from an empty layout.
class LayoutDesigner : public QObject {
    Q_OBJECT
    // The designer replaces the toggle button on the layouts page.
    Q_PROPERTY(bool open READ isOpen NOTIFY openChanged)
    // A KeyboardEvent.code name; "Space" at first, as upstream.
    Q_PROPERTY(QString selectedKey READ selectedKey NOTIFY selectedKeyChanged)
    // What the last live import typed: {key, cell, modifier} with `cell` as in
    // `keyDetails`, or empty before the first.
    Q_PROPERTY(QVariantMap liveInput READ liveInput NOTIFY liveInputChanged)
    // The last live import's character, a space at first.
    Q_PROPERTY(QString liveText READ liveText NOTIFY liveInputChanged)
    // The outcome of the last import or export that went wrong: `kind` is
    // "invalid" for a file that holds no layout, "warnings" for a layout read
    // with `warnings`, "failure" with an `error` text, empty otherwise.
    Q_PROPERTY(QVariantMap notice READ notice NOTIFY noticeChanged)
    // A file is being chosen or written.
    Q_PROPERTY(bool busy READ busy NOTIFY busyChanged)

public:
    // `picker` is not owned and may be null, for a designer without files.
    explicit LayoutDesigner(FilePicker *picker = nullptr, QObject *parent = nullptr);

    bool isOpen() const { return m_open; }
    QString selectedKey() const { return m_selected; }
    QVariantMap liveInput() const { return m_liveInput; }
    QString liveText() const { return m_liveText; }
    QVariantMap notice() const { return m_notice; }
    bool busy() const { return m_busy; }
    const LayoutBuilder &builder() const { return m_layout; }

    // Opens the designer on an empty layout.
    Q_INVOKABLE void show();
    Q_INVOKABLE void close();
    // The Reset button: an empty layout, with the space bar set as upstream's
    // `fix` does. The selected key and live input stay.
    Q_INVOKABLE void clearLayout();
    // A fresh session: the empty layout, the space bar selected, nothing typed.
    void reset();
    // Ignores a key that holds no characters, such as Enter or Shift.
    Q_INVOKABLE void selectKey(const QString &id);
    // The key's `id` and its four `cells`.
    Q_INVOKABLE QVariantMap keyDetails(const QString &id) const;
    // Every key as `keyDetails`, in upstream's order.
    Q_INVOKABLE QVariantList table() const;
    // The layout as `JSON.stringify(layout.toJSON(), null, 2)`.
    Q_INVOKABLE QString json() const;
    // LiveImport's key handler: `scanCode` is the native one, `text` what the
    // key typed. Returns whether it set a character.
    Q_INVOKABLE bool liveKey(unsigned scanCode, const QString &text, bool shift, bool alt);
    Q_INVOKABLE void importLayout();
    Q_INVOKABLE void exportLayout();
    // Reads a layout file as the import does; returns whether it held one.
    bool importFrom(const QString &path);
    // Writes the layout as the export does; returns an error text, empty if done.
    QString exportTo(const QString &path) const;

signals:
    void openChanged();
    void layoutChanged();
    void selectedKeyChanged();
    void liveInputChanged();
    void noticeChanged();
    void busyChanged();

private:
    void setNotice(const QVariantMap &notice);
    void setBusy(bool busy);
    void replaceLayout(const LayoutBuilder &layout);
    void onOpenSelected(const QUrl &url);
    void onSaveSelected(const QUrl &url);

    FilePicker *m_picker;
    LayoutBuilder m_layout;
    bool m_open = false;
    QString m_selected = QStringLiteral("Space");
    QVariantMap m_liveInput;
    QString m_liveText = QStringLiteral(" ");
    QVariantMap m_notice;
    bool m_busy = false;
    bool m_importing = false;
    bool m_exporting = false;
};
