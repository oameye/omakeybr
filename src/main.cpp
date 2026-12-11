// omakeybr: an offline, Omarchy-themed port of the keybr.com typing tutor.

#include <QFont>
#include <QGuiApplication>
#include <QIcon>
#include <QKeySequence>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QTimer>
#include <QUrl>

#include "appcontext.h"
#include "textfont.h"

int main(int argc, char *argv[]) {
    QGuiApplication app(argc, argv);
    app.setApplicationName("omakeybr");
    app.setApplicationVersion("0.1.0");
    // Qt Quick's default distance field text looks soft next to the rest of
    // the desktop; native rendering hints glyphs to the pixel grid like a
    // browser does.
    QQuickWindow::setTextRenderType(QQuickWindow::NativeTextRendering);

    // Matches the window to omakeybr.desktop, so the compositor (Wayland app_id)
    // and the launcher pick up the installed icon. The compiled-in copy covers
    // a run from build/, and needs qt6-svg's icon engine.
    app.setDesktopFileName("omakeybr");
    app.setWindowIcon(QIcon::fromTheme("omakeybr", QIcon(":/omakeybr.svg")));

    QQuickStyle::setStyle("Material");
    AppContext::registerQmlTypes();

    // To look at the typing test's report without a human typing it:
    // OMAKEYBR_LOOK_TYPING_TEST_DEMO types a whole test on a made-up clock.
    double demoTime = 0;
    const bool demo = qEnvironmentVariableIsSet("OMAKEYBR_LOOK_TYPING_TEST_DEMO");
    AppContext::Options options = AppContext::desktop();
    if (demo)
        options.clock = [&demoTime] { return demoTime; };
    // keybr's settings and results, kept where the XDG spec puts them, and
    // the desktop's theme and language.
    AppContext context(options);
    // keybr's interface font, Open Sans, at the platform's size.
    QFont font = app.font();
    font.setFamily(TextFonts::interfaceFamily());
    app.setFont(font);
    TypingTestSession &typingTest = context.typingTest;
    for (int i = 0; demo && typingTest.state() != "finished" && i < 5000; ++i) {
        // A speed that wanders, and a slip now and then that is corrected.
        demoTime += 110 + (i * 37) % 90 + (i % 17 == 0 ? 160 : 0);
        if (i % 23 == 22)
            typingTest.keyPressed(Qt::Key_X, "x", 0);
        const auto next = static_cast<char32_t>(typingTest.nextCodePoint());
        typingTest.keyPressed(0, QString::fromUcs4(&next, 1), 0);
    }

    // OMAKEYBR_LOOK_DESIGNER starts the layouts page with its designer open.
    if (qEnvironmentVariableIsSet("OMAKEYBR_LOOK_DESIGNER"))
        context.designer.show();

    QQmlApplicationEngine engine;
    context.expose(engine);
    engine.load(QUrl("qrc:/Main.qml"));
    if (engine.rootObjects().isEmpty())
        return 1;

    // `omarchy agent look app` runs the app offscreen with these set, to see
    // the window without a display: size it to OMARCHY_LOOK_SIZE when given,
    // press the keys in OMARCHY_LOOK_KEYS through the window's Shortcuts,
    // save it once it has settled, and quit.
    if (const QString shot = qEnvironmentVariable("OMARCHY_LOOK_SCREENSHOT"); !shot.isEmpty()) {
        const QStringList size = qEnvironmentVariable("OMARCHY_LOOK_SIZE").split('x');
        if (auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().constFirst()); window && size.size() == 2)
            window->resize(size[0].toInt(), size[1].toInt());
        const QStringList keys = qEnvironmentVariable("OMARCHY_LOOK_KEYS").split(' ', Qt::SkipEmptyParts);
        for (int i = 0; i < keys.size(); ++i) {
            QTimer::singleShot(800 + i * 300, &app, [&engine, key = QKeySequence(keys[i])] {
                for (QObject *shortcut : engine.rootObjects().constFirst()->findChildren<QObject *>()) {
                    if (qstrcmp(shortcut->metaObject()->className(), "QQuickShortcut") == 0
                        && shortcut->property("enabled").toBool()
                        && QKeySequence(shortcut->property("sequence").toString()) == key) {
                        QMetaObject::invokeMethod(shortcut, "activated");
                        break;
                    }
                }
            });
        }
        const int delay = qEnvironmentVariableIsSet("OMARCHY_LOOK_DELAY_MS") ? qEnvironmentVariableIntValue("OMARCHY_LOOK_DELAY_MS") : 1500;
        QTimer::singleShot(800 + keys.size() * 300 + delay, &app, [&engine, shot] {
            if (auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().constFirst()))
                window->grabWindow().save(shot);
            QCoreApplication::quit();
        });
    }

    return app.exec();
}
