// keybr-keyboard-ui/lib/custom: context.tsx, CustomLayoutDesigner.tsx, LayoutView.tsx,
// LayoutTable.tsx, KeyDetails.tsx, CharacterInfo.tsx and LiveImport.tsx.
#include "layoutdesigner.h"

#include <QFile>
#include <QSaveFile>

#include "filepicker.h"
#include "scancodes.h"

namespace {

QString fromCodePoint(CodePoint codePoint) { return QString::fromUcs4(&codePoint, 1); }

QString hex(CodePoint codePoint) { return QStringLiteral("U+") + QString::number(codePoint, 16).rightJustified(4, '0'); }

// CharacterInfo.tsx as data: `kind` is "none", "space", "nbsp", "char", "dead",
// "ligature" or "special"; `text` is the glyph in its box and `code` the
// "U+" number after it. The view words the kinds that need words.
QVariantMap cellOf(const Character &character) {
    switch (character.kind) {
    case Character::Kind::CodePoint:
        if (character.codePoint == 0x0020)
            return {{"kind", "space"}, {"text", ""}, {"code", hex(character.codePoint)}};
        if (character.codePoint == 0x00a0)
            return {{"kind", "nbsp"}, {"text", ""}, {"code", hex(character.codePoint)}};
        return {{"kind", "char"}, {"text", fromCodePoint(character.codePoint)}, {"code", hex(character.codePoint)}};
    case Character::Kind::Dead: {
        // A combining mark is drawn on a dotted circle so that it shows.
        const QString text = Diacritics::isDiacritic(character.codePoint)
                                 ? fromCodePoint(0x25cc) + fromCodePoint(character.codePoint)
                                 : fromCodePoint(character.codePoint);
        return {{"kind", "dead"}, {"text", text}, {"code", hex(character.codePoint)}};
    }
    case Character::Kind::Ligature:
        return {{"kind", "ligature"}, {"text", character.ligature}, {"code", ""}};
    case Character::Kind::Special:
        return {{"kind", "special"}, {"text", ""}, {"code", hex(character.codePoint)}};
    case Character::Kind::None:
        break;
    }
    return {{"kind", "none"}, {"text", ""}, {"code", ""}};
}

QVariantMap detailsOf(const QString &id, const KeyCharacters *k) {
    const Character none;
    return {{"id", id},
            {"cells", QVariantList{cellOf(k ? k->a : none), cellOf(k ? k->b : none), cellOf(k ? k->c : none),
                                   cellOf(k ? k->d : none)}}};
}

} // namespace

LayoutDesigner::LayoutDesigner(FilePicker *picker, QObject *parent) : QObject(parent), m_picker(picker) {
    reset();
    if (m_picker == nullptr)
        return;
    connect(m_picker, &FilePicker::layoutOpenSelected, this, &LayoutDesigner::onOpenSelected);
    connect(m_picker, &FilePicker::layoutSaveSelected, this, &LayoutDesigner::onSaveSelected);
    connect(m_picker, &FilePicker::layoutFailed, this, [this](const QString &message) {
        if (!m_busy)
            return;
        m_importing = m_exporting = false;
        setBusy(false);
        setNotice({{"kind", "failure"}, {"error", message}});
    });
}

void LayoutDesigner::setNotice(const QVariantMap &notice) {
    if (notice == m_notice)
        return;
    m_notice = notice;
    emit noticeChanged();
}

void LayoutDesigner::setBusy(bool busy) {
    if (busy == m_busy)
        return;
    m_busy = busy;
    emit busyChanged();
}

void LayoutDesigner::replaceLayout(const LayoutBuilder &layout) {
    m_layout = layout;
    // context.tsx's `fix`: the space bar always types a space.
    m_layout.setOne(QStringLiteral("Space"), KeyModifier::None, LayoutBuilder::codePoint(0x0020));
    emit layoutChanged();
}

void LayoutDesigner::show() {
    reset();
    if (m_open)
        return;
    m_open = true;
    emit openChanged();
}

void LayoutDesigner::close() {
    if (!m_open)
        return;
    m_open = false;
    emit openChanged();
}

void LayoutDesigner::clearLayout() {
    setNotice({});
    replaceLayout(LayoutBuilder());
}

void LayoutDesigner::reset() {
    replaceLayout(LayoutBuilder());
    m_liveInput.clear();
    m_liveText = QStringLiteral(" ");
    emit liveInputChanged();
    setNotice({});
    selectKey(QStringLiteral("Space"));
}

void LayoutDesigner::selectKey(const QString &id) {
    if (!LayoutBuilder::isKey(id) || id == m_selected)
        return;
    m_selected = id;
    emit selectedKeyChanged();
}

QVariantMap LayoutDesigner::keyDetails(const QString &id) const { return detailsOf(id, m_layout.get(id)); }

QVariantList LayoutDesigner::table() const {
    QVariantList rows;
    for (const QString &id : LayoutBuilder::allKeys())
        rows.append(keyDetails(id));
    return rows;
}

QString LayoutDesigner::json() const { return QString::fromUtf8(m_layout.toJson()); }

bool LayoutDesigner::liveKey(unsigned scanCode, const QString &text, bool shift, bool alt) {
    const QString code = ScanCodes::codeFromNativeScanCode(scanCode);
    if (!LayoutBuilder::isKey(code) || text.isEmpty())
        return false;
    // Only a key that inserts text counts, as upstream waits for the input
    // event: a control character is Enter, Backspace or Escape.
    const Word word = toWord(text);
    if (word.empty() || QChar::category(static_cast<char32_t>(word[0])) == QChar::Other_Control)
        return false;
    const KeyModifier modifier = keyModifierFrom(shift, alt);
    const Character character = LayoutBuilder::codePoint(word[0]);
    LayoutBuilder next = m_layout;
    next.setOne(code, modifier, character);
    replaceLayout(next);
    m_liveText = fromCodePoint(word[0]);
    m_liveInput = {{"key", code}, {"cell", cellOf(character)}, {"modifier", static_cast<int>(modifier)}};
    emit liveInputChanged();
    selectKey(code);
    return true;
}

void LayoutDesigner::importLayout() {
    if (m_busy || m_picker == nullptr)
        return;
    setNotice({});
    m_importing = true;
    setBusy(true);
    m_picker->openLayout();
}

void LayoutDesigner::exportLayout() {
    if (m_busy || m_picker == nullptr)
        return;
    setNotice({});
    m_exporting = true;
    setBusy(true);
    m_picker->saveLayout(QStringLiteral("layout.json"));
}

bool LayoutDesigner::importFrom(const QString &path) {
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        setNotice({{"kind", "failure"}, {"error", file.errorString()}});
        return false;
    }
    const std::optional<LayoutParseResult> result = LayoutBuilder::fromJson(file.readAll());
    if (!result) {
        setNotice({{"kind", "invalid"}});
        return false;
    }
    replaceLayout(result->layout);
    setNotice(result->warnings.isEmpty() ? QVariantMap() : QVariantMap{{"kind", "warnings"}, {"warnings", result->warnings}});
    return true;
}

QString LayoutDesigner::exportTo(const QString &path) const {
    // Written whole or not at all, so a failed export leaves the old file.
    QSaveFile file(path);
    file.setDirectWriteFallback(false);
    const QByteArray data = m_layout.toJson();
    if (!file.open(QIODevice::WriteOnly))
        return file.errorString();
    if (file.write(data) != data.size() || !file.commit())
        return file.errorString();
    return {};
}

void LayoutDesigner::onOpenSelected(const QUrl &url) {
    if (!m_importing)
        return;
    m_importing = false;
    setBusy(false);
    if (!url.isLocalFile()) {
        setNotice({{"kind", "failure"}, {"error", tr("Only files on this computer can be imported.")}});
        return;
    }
    importFrom(url.toLocalFile());
}

void LayoutDesigner::onSaveSelected(const QUrl &url) {
    if (!m_exporting)
        return;
    m_exporting = false;
    setBusy(false);
    if (!url.isLocalFile()) {
        setNotice({{"kind", "failure"}, {"error", tr("Only files on this computer can be written.")}});
        return;
    }
    if (const QString error = exportTo(url.toLocalFile()); !error.isEmpty())
        setNotice({{"kind", "failure"}, {"error", error}});
}
