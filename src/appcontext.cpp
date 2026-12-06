#include "appcontext.h"

#include <QCoreApplication>
#include <QQmlContext>
#include <QQmlEngine>
#include <QStandardPaths>

#include "calendaritem.h"
#include "chartitem.h"
#include "keyboardview.h"
#include "layoutsmodel.h"
#include "portalfilepicker.h"
#include "textboard.h"
#include "typingsurface.h"
#include "textfont.h"

AppContext::Options AppContext::desktop() {
    Options options;
    options.configDirectory = QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation) + "/omakeybr";
    options.dataDirectory = QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation) + "/omakeybr";
    return options;
}

void AppContext::registerQmlTypes() {
    TextBoard::registerQmlType();
    TypingSurface::registerQmlType();
    ChartItem::registerQmlType();
    CalendarItem::registerQmlType();
    KeyboardView::registerQmlType();
    LayoutsModel::registerQmlType();
    qmlRegisterUncreatableType<LayoutDesigner>("Omakeybr", 1, 0, "LayoutDesigner", "Provided by the app");
}

AppContext::AppContext(const Options &options)
    : translator(options.languageFile),
      theme(options.themeDirectory),
      settings(options.configDirectory + "/settings.json"),
      store(options.dataDirectory + "/results.bin"),
      backend(&settings, &store, nullptr, options.seed),
      typingTest(&settings, nullptr, options.seed, options.clock),
      profile(&backend, &store),
      catalog(&settings, &translator, &store),
      ownPicker(options.picker ? nullptr : std::make_unique<PortalFilePicker>()),
      transfer(&store, options.picker ? options.picker : ownPicker.get(), &backend),
      designer(options.picker ? options.picker : ownPicker.get()) {
    // keybr's bundled fonts, before any window asks for one.
    TextFonts::load();
    // Installed before anything is translated.
    QCoreApplication::installTranslator(&translator);
}

AppContext::~AppContext() { QCoreApplication::removeTranslator(&translator); }

void AppContext::expose(QQmlEngine &engine) {
    // Every qsTr() binding is re-evaluated when the Omarchy language changes.
    QObject::connect(&translator, &Translator::changed, &engine, &QQmlEngine::retranslate);
    QQmlContext *context = engine.rootContext();
    context->setContextProperty("translator", &translator);
    context->setContextProperty("theme", &theme);
    context->setContextProperty("settings", &settings);
    context->setContextProperty("store", &store);
    context->setContextProperty("backend", &backend);
    context->setContextProperty("typingTest", &typingTest);
    context->setContextProperty("profile", &profile);
    context->setContextProperty("catalog", &catalog);
    context->setContextProperty("transfer", &transfer);
    context->setContextProperty("layoutDesigner", &designer);
}
