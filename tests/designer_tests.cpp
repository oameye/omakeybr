#include <QJsonDocument>
#include <QJsonObject>
#include <QQuickWindow>
#include <QSignalSpy>
#include <QtTest>

#include <memory>

#include "filepicker.h"
#include "keyboardview.h"
#include "layoutbuilder.h"
#include "layoutdesigner.h"
#include "scancodes.h"

namespace {

// Answers at once with the file the test names, as a portal would.
class FakePicker : public FilePicker {
public:
    QUrl chosen;
    bool fail = false;
    int opened = 0;
    int saved = 0;
    QString suggested;

    void openResults() override {}
    void saveResults(const QString &) override {}
    void openLayout() override {
        ++opened;
        if (fail)
            emit layoutFailed(QStringLiteral("no portal"));
        else
            emit layoutOpenSelected(chosen);
    }
    void saveLayout(const QString &suggestedName) override {
        ++saved;
        suggested = suggestedName;
        if (fail)
            emit layoutFailed(QStringLiteral("no portal"));
        else
            emit layoutSaveSelected(chosen);
    }
};

Character cp(CodePoint c) { return LayoutBuilder::codePoint(c); }
Character dead(CodePoint c) { return {Character::Kind::Dead, c, {}}; }

QByteArray readAll(const QString &path) {
    QFile file(path);
    return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
}

} // namespace

class DesignerTests : public QObject {
    Q_OBJECT

private slots:
    void exportsKeybrsJsonFormat() {
        LayoutBuilder layout;
        layout.setAll("KeyQ", {cp('q'), cp('Q'), {}, {}});
        layout.setAll("KeyW", {cp('w'), {}, cp(0x20ac), {}});
        layout.setOne("Backquote", KeyModifier::None, cp(0x0300)); // A combining mark becomes a dead key.
        layout.setOne("Digit1", KeyModifier::None, cp(0x200c));    // A joiner becomes a special character.
        // Keys come out in keybr's key order, not the order they were set.
        const QByteArray expected =
            "{\n"
            "  \"Backquote\": [\n"
            "    \"*`\"\n"
            "  ],\n"
            "  \"Digit1\": [\n"
            "    8204\n"
            "  ],\n"
            "  \"KeyQ\": \"qQ\",\n"
            "  \"KeyW\": [\n"
            "    \"w\",\n"
            "    null,\n"
            "    \"\xe2\x82\xac\"\n"
            "  ]\n"
            "}";
        QCOMPARE(layout.toJson(), expected);
        QCOMPARE(LayoutBuilder().toJson(), QByteArray("{}"));
    }

    void jsonRoundTrips() {
        LayoutBuilder layout;
        layout.setAll("KeyA", {cp('a'), cp('A'), cp(0xe4), cp(0xc4)});
        layout.setAll("KeyE", {cp('e'), cp('E'), cp(0x00e9), {}});
        layout.setOne("Quote", KeyModifier::Shift, dead(0x0308));
        layout.setOne("Minus", KeyModifier::Alt, dead(0x2a));
        layout.setOne("Equal", KeyModifier::Alt, dead(0x0323)); // No printable form: a number.
        layout.setOne("Space", KeyModifier::None, cp(0x20));
        layout.setOne("Slash", KeyModifier::None, {Character::Kind::Ligature, 0, QStringLiteral("ij")});
        layout.setOne("Tab", KeyModifier::None, {Character::Kind::Special, 0x200d, {}});
        layout.setOne("Period", KeyModifier::ShiftAlt, cp(0x1f600)); // Beyond the BMP.

        const QByteArray json = layout.toJson();
        const std::optional<LayoutParseResult> back = LayoutBuilder::fromJson(json);
        QVERIFY(back);
        QVERIFY2(back->warnings.isEmpty(), qPrintable(back->warnings.join('\n')));
        QCOMPARE(back->layout.toJson(), json);
        QCOMPARE(back->layout.dict().size(), layout.dict().size());
        for (const KeyCharacters &k : layout.keys()) {
            const KeyCharacters *other = back->layout.get(k.id);
            QVERIFY2(other != nullptr, qPrintable(k.id));
            QVERIFY2(k.a == other->a && k.b == other->b && k.c == other->c && k.d == other->d, qPrintable(k.id));
        }
    }

    void importReadsEveryFormKeybrAccepts() {
        const QByteArray text = R"({"KeyQ": "qQ", "KeyW": ["w", "W", 233], "KeyE": [0x65], "Bogus": "x"})";
        QVERIFY(!LayoutBuilder::fromJson(text)); // Not JSON: hex is not a number.
        const std::optional<LayoutParseResult> r = LayoutBuilder::fromJson(
            R"({"KeyQ": "qQ", "KeyW": ["w", "W", 233], "KeyE": [{"dead": 769}, "*^", "*x", "ab"], "Bogus": "x", "KeyR": 5})");
        QVERIFY(r);
        QCOMPARE(r->layout.getOne("KeyQ", KeyModifier::Shift).codePoint, CodePoint('Q'));
        QCOMPARE(r->layout.getOne("KeyW", KeyModifier::Alt).codePoint, CodePoint(233));
        QCOMPARE(int(r->layout.getOne("KeyE", KeyModifier::None).kind), int(Character::Kind::Dead));
        QCOMPARE(r->layout.getOne("KeyE", KeyModifier::Shift).codePoint, CodePoint(0x0302));
        QVERIFY(r->layout.getOne("KeyE", KeyModifier::Alt).kind == Character::Kind::None);
        QVERIFY(r->layout.getOne("KeyE", KeyModifier::ShiftAlt).kind == Character::Kind::None);
        QCOMPARE(r->warnings, (QStringList{"Unknown key: Bogus", "[KeyE] Invalid dead character: U+0078",
                                           "[KeyE] Invalid character: ab", "[KeyR] Invalid character list: 5"}));
    }

    void importRefusesWhatIsNoLayout() {
        QVERIFY(!LayoutBuilder::fromJson("not json"));
        QVERIFY(!LayoutBuilder::fromJson("[1, 2]"));
        QVERIFY(!LayoutBuilder::fromJson("{}"));
        QVERIFY(!LayoutBuilder::fromJson(R"({"Nothing": "here"})"));
    }

    void importDecodesUtf16() {
        const QString text = QStringLiteral("{\"KeyQ\": \"ä\"}");
        QByteArray bytes("\xff\xfe", 2);
        bytes += QByteArray(reinterpret_cast<const char *>(text.utf16()), text.size() * 2);
        const std::optional<LayoutParseResult> r = LayoutBuilder::fromJson(bytes);
        QVERIFY(r);
        QCOMPARE(r->layout.getOne("KeyQ", KeyModifier::None).codePoint, CodePoint(0xe4));
        const std::optional<LayoutParseResult> bom = LayoutBuilder::fromJson("\xef\xbb\xbf{\"KeyQ\": \"q\"}");
        QVERIFY(bom);
    }

    void startsWithTheSpaceBar() {
        LayoutDesigner designer;
        QCOMPARE(designer.selectedKey(), QString("Space"));
        QCOMPARE(designer.builder().getOne("Space", KeyModifier::None).codePoint, CodePoint(0x20));
        designer.clearLayout();
        QCOMPARE(designer.builder().getOne("Space", KeyModifier::None).codePoint, CodePoint(0x20));
        // Only keys that hold characters can be selected.
        designer.selectKey("Enter");
        QCOMPARE(designer.selectedKey(), QString("Space"));
        designer.selectKey("KeyQ");
        QCOMPARE(designer.selectedKey(), QString("KeyQ"));
        QCOMPARE(designer.keyDetails("KeyQ").value("cells").toList().at(0).toMap().value("kind").toString(), QString("none"));
        QCOMPARE(designer.keyDetails("Space").value("cells").toList().at(0).toMap().value("kind").toString(), QString("space"));
        QCOMPARE(designer.table().size(), int(LayoutBuilder::allKeys().size()));
    }

    void liveImportSetsTheKeyAtTheModifierHeld() {
        LayoutDesigner designer;
        const unsigned q = ScanCodes::nativeScanCodeFromCode("KeyQ");
        QVERIFY(designer.liveKey(q, "x", false, false));
        QVERIFY(designer.liveKey(q, "X", true, false));
        QVERIFY(designer.liveKey(q, QString::fromUcs4(U"€"), false, true));
        QVERIFY(designer.liveKey(q, "!", true, true));
        QCOMPARE(designer.selectedKey(), QString("KeyQ"));
        QCOMPARE(designer.liveText(), QString("!"));
        QCOMPARE(designer.builder().toJson().contains("\"KeyQ\": \"xX\xe2\x82\xac!\""), true);
        // Enter and Backspace type no text, and an unknown key is no key.
        QVERIFY(!designer.liveKey(q, "\r", false, false));
        QVERIFY(!designer.liveKey(q, "", false, false));
        QVERIFY(!designer.liveKey(0, "x", false, false));
        // A combining mark typed live becomes a dead key.
        QVERIFY(designer.liveKey(ScanCodes::nativeScanCodeFromCode("KeyW"), QString::fromUcs4(U"́"), false, false));
        QCOMPARE(designer.keyDetails("KeyW").value("cells").toList().at(0).toMap().value("kind").toString(), QString("dead"));
    }

    void exportsAndImportsThroughThePicker() {
        QTemporaryDir dir;
        FakePicker picker;
        LayoutDesigner designer(&picker);
        QVERIFY(designer.liveKey(ScanCodes::nativeScanCodeFromCode("KeyA"), "a", false, false));
        QVERIFY(designer.liveKey(ScanCodes::nativeScanCodeFromCode("KeyA"), "A", true, false));
        const QString path = dir.filePath("layout.json");
        picker.chosen = QUrl::fromLocalFile(path);
        designer.exportLayout();
        QCOMPARE(picker.saved, 1);
        QCOMPARE(picker.suggested, QString("layout.json"));
        QVERIFY(!designer.busy());
        QVERIFY2(designer.notice().isEmpty(), qPrintable(designer.notice().value("error").toString()));
        QCOMPARE(readAll(path), designer.builder().toJson());
        // The save leaves no temporary file next to it.
        QCOMPARE(QDir(dir.path()).entryList(QDir::Files).size(), 1);

        designer.clearLayout();
        QVERIFY(!designer.builder().get("KeyA"));
        picker.chosen = QUrl::fromLocalFile(path);
        designer.importLayout();
        QCOMPARE(picker.opened, 1);
        QCOMPARE(designer.builder().getOne("KeyA", KeyModifier::Shift).codePoint, CodePoint('A'));
        QCOMPARE(designer.builder().getOne("Space", KeyModifier::None).codePoint, CodePoint(0x20));
        QVERIFY(designer.notice().isEmpty());
    }

    void importReportsWhatWentWrong() {
        QTemporaryDir dir;
        FakePicker picker;
        LayoutDesigner designer(&picker);
        const auto write = [&](const char *name, const QByteArray &data) {
            QFile file(dir.filePath(name));
            const bool opened = file.open(QIODevice::WriteOnly);
            Q_ASSERT(opened);
            Q_UNUSED(opened);
            file.write(data);
            return QUrl::fromLocalFile(file.fileName());
        };
        picker.chosen = write("bad.json", "nope");
        designer.importLayout();
        QCOMPARE(designer.notice().value("kind").toString(), QString("invalid"));
        QVERIFY(!designer.builder().get("KeyQ"));

        picker.chosen = write("warn.json", R"({"KeyQ": "q", "Bogus": "x"})");
        designer.importLayout();
        QCOMPARE(designer.notice().value("kind").toString(), QString("warnings"));
        QCOMPARE(designer.notice().value("warnings").toStringList(), QStringList{"Unknown key: Bogus"});
        QCOMPARE(designer.builder().getOne("KeyQ", KeyModifier::None).codePoint, CodePoint('q'));

        picker.chosen = QUrl::fromLocalFile(dir.filePath("missing.json"));
        designer.importLayout();
        QCOMPARE(designer.notice().value("kind").toString(), QString("failure"));

        picker.fail = true;
        designer.exportLayout();
        QCOMPARE(designer.notice().value("error").toString(), QString("no portal"));
        QVERIFY(!designer.busy());

        // A file that cannot be written is reported and nothing is left behind.
        picker.fail = false;
        picker.chosen = QUrl::fromLocalFile(dir.filePath("bad.json/inside.json"));
        designer.exportLayout();
        QCOMPARE(designer.notice().value("kind").toString(), QString("failure"));
        picker.chosen = QUrl("https://example.org/layout.json");
        designer.exportLayout();
        QCOMPARE(designer.notice().value("kind").toString(), QString("failure"));
    }

    void showStartsFreshAndCloseForgets() {
        LayoutDesigner designer;
        QSignalSpy opened(&designer, &LayoutDesigner::openChanged);
        designer.show();
        QVERIFY(designer.isOpen());
        QVERIFY(designer.liveKey(ScanCodes::nativeScanCodeFromCode("KeyQ"), "q", false, false));
        designer.close();
        QVERIFY(!designer.isOpen());
        designer.show();
        QVERIFY(!designer.builder().get("KeyQ"));
        QCOMPARE(designer.selectedKey(), QString("Space"));
        QCOMPARE(opened.count(), 3);
    }

    void keyboardShowsTheLayoutAndReportsClicks() {
        LayoutDesigner designer;
        QVERIFY(designer.liveKey(ScanCodes::nativeScanCodeFromCode("KeyQ"), "z", false, false));
        QQuickWindow window;
        window.resize(500, 300);
        KeyboardView view;
        view.setParentItem(window.contentItem());
        view.setWidth(500);
        view.setHeight(view.implicitHeight());
        view.setInteractive(true);
        view.setDesigner(&designer);
        QCOMPARE(view.keyboard().layout().id, QString("custom"));
        QCOMPARE(view.keyboard().geometry().id, QString("ansi101"));
        // The custom characters are on the board; the US ones are not.
        QVERIFY(view.keyboard().getCombo('z') != nullptr);
        QVERIFY(view.keyboard().getCombo('q') == nullptr);

        QSignalSpy clicked(&view, &KeyboardView::keyClicked);
        const KeyShape *shape = view.keyboard().getShape("KeyW");
        QVERIFY(shape != nullptr);
        const double scale = 500 / view.frameSize().width();
        const QPointF at((15 + shape->x * 40 + 15) * scale, (15 + shape->y * 40 + 15) * scale);
        window.show();
        QTest::mouseClick(&window, Qt::LeftButton, {}, at.toPoint());
        QCOMPARE(clicked.count(), 1);
        QCOMPARE(clicked.at(0).at(0).toString(), QString("KeyW"));
        // A click outside every key says nothing.
        QTest::mouseClick(&window, Qt::LeftButton, {}, QPoint(1, 1));
        QCOMPARE(clicked.count(), 1);
        // A keyboard that is not interactive ignores clicks.
        view.setInteractive(false);
        QTest::mouseClick(&window, Qt::LeftButton, {}, at.toPoint());
        QCOMPARE(clicked.count(), 1);
        // The board follows the layout.
        designer.clearLayout();
        QVERIFY(view.keyboard().getCombo('z') == nullptr);
    }
};

QTEST_MAIN(DesignerTests)
#include "designer_tests.moc"
