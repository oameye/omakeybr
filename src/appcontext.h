#pragma once

#include <QString>

#include <memory>
#include <optional>

#include "backend.h"
#include "datatransfer.h"
#include "filepicker.h"
#include "layoutdesigner.h"
#include "profilemodel.h"
#include "resultstore.h"
#include "settings.h"
#include "settingscatalog.h"
#include "theme.h"
#include "translator.h"
#include "typingtestsession.h"

class QQmlEngine;

// Everything the window binds to, built in dependency order and handed to a
// QML engine in one place, so the app and every window test load Main.qml
// with the same objects.
class AppContext {
public:
    struct Options {
        QString configDirectory; // Holds settings.json.
        QString dataDirectory;   // Holds results.bin.
        QString themeDirectory;  // Empty follows the desktop's Omarchy theme.
        QString languageFile;    // Empty follows the desktop's Omarchy language.
        std::optional<double> seed;
        TypingTestSession::Clock clock;
        // Null asks xdg-desktop-portal; a test passes a picker that answers at once.
        FilePicker *picker = nullptr;
    };

    // The user's own XDG locations and desktop.
    static Options desktop();
    // Makes TextBoard, ChartItem and the other painted items known to QML.
    static void registerQmlTypes();

    explicit AppContext(const Options &options);
    ~AppContext();
    AppContext(const AppContext &) = delete;
    AppContext &operator=(const AppContext &) = delete;

    // Sets the context properties and retranslates on a language switch.
    void expose(QQmlEngine &engine);

    Translator translator;
    Theme theme;
    Settings settings;
    ResultStore store;
    Backend backend;
    TypingTestSession typingTest;
    ProfileModel profile;
    SettingsCatalog catalog;

private:
    std::unique_ptr<FilePicker> ownPicker;

public:
    DataTransfer transfer;
    LayoutDesigner designer;
};
