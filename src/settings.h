#pragma once

#include <QHash>
#include <QObject>
#include <QStringList>
#include <QTimer>
#include <QVariantMap>

#include <vector>

#include "lesson.h"
#include "textinput.h"
#include "typingtest.h"

// Typed settings kept as JSON, with the key names, defaults and clamped
// ranges of keybr's props (keybr-settings/lib/props.ts): lesson
// (keybr-lesson/lib/settings.ts), textInput and textDisplay
// (keybr-textinput/lib/settings.ts), keyboard (keybr-keyboard/lib/settings.ts),
// ui (keybr-result/lib/settings.ts), sounds (keybr-textinput-sounds/lib/settings.ts)
// typingTest (page-typing-test/lib/settings.ts) and the prefs.* flags of the practice and profile pages.
//
// Item and enum props are strings: the id of the item, or the lower-cased
// name of the enum member, as upstream stores them. Flags are a list of
// names. A missing, mistyped or unknown stored value reads as the default,
// and a number is clamped to its range on the way in and out.
class Settings : public QObject {
    Q_OBJECT
    Q_PROPERTY(QString error READ error CONSTANT)
    // Every setting by key, for QML bindings: `settings.values["lesson.type"]`
    // re-evaluates when any setting changes, which a call to get() cannot.
    Q_PROPERTY(QVariantMap values READ values NOTIFY valuesChanged)

public:
    // Loads `path` when it exists. A file that does not parse is copied to
    // `<path>.corrupt` and the defaults apply, with error() saying so.
    explicit Settings(const QString &path, QObject *parent = nullptr);
    QVariantMap values() const;
    ~Settings() override; // Saves what is still unsaved.

    const QString &error() const { return m_error; }
    const QString &path() const { return m_path; }

    // Generic access for QML. A flags prop reads as a QStringList.
    Q_INVOKABLE QVariant get(const QString &key) const;
    // Returns false, changing nothing, for an unknown key or a value of the
    // wrong type or outside the choices.
    Q_INVOKABLE bool set(const QString &key, const QVariant &value);
    Q_INVOKABLE QVariant defaultValue(const QString &key) const;
    Q_INVOKABLE QStringList choices(const QString &key) const; // Item, enum and flags props.
    Q_INVOKABLE QStringList keys() const;
    Q_INVOKABLE void reset(); // Every prop back to its default.

    // Writes the file now with QSaveFile. Changes also save by themselves
    // shortly after, so one burst makes one write.
    bool save();

    // Typed access, by the prop's own key.
    bool boolean(const QString &key) const { return get(key).toBool(); }
    double number(const QString &key) const { return get(key).toDouble(); }
    QString text(const QString &key) const { return get(key).toString(); }

    LessonSettings lessonSettings() const;
    TextInputSettings textInputSettings() const;
    TypingTestSettings typingTestSettings() const;

    enum class CaretShapeStyle { Block = 1, Box = 2, Line = 3, Underline = 4 };
    enum class CaretMovementStyle { Jumping = 1, Smooth = 2 };
    enum class WhitespaceStyle { Space = 1, Bar = 2, Bullet = 3 };
    enum class Emulation { None = 0, Forward = 1, Reverse = 2 };
    enum class PlaySounds { None = 1, ErrorsOnly = 2, All = 3, KeysOnly = 4 };
    enum class View { Normal = 1, Compact = 2, Bare = 3 };

    CaretShapeStyle caretShapeStyle() const;
    CaretMovementStyle caretMovementStyle() const;
    WhitespaceStyle whitespaceStyle() const;
    Emulation emulation() const;
    PlaySounds playSounds() const;
    View practiceView() const;
    QString lessonType() const { return text(QStringLiteral("lesson.type")); }
    QString keyboardLayout() const { return text(QStringLiteral("keyboard.layout")); }
    QString keyboardLanguage() const { return text(QStringLiteral("keyboard.language")); }
    QString soundTheme() const { return text(QStringLiteral("textInput.soundTheme")); }
    double soundVolume() const { return number(QStringLiteral("textInput.soundVolume")); }
    // `SpeedUnit`: characters per minute times the factor is the unit's value.
    QString speedUnit() const { return text(QStringLiteral("ui.speedUnit")); }
    double speedUnitFactor() const;

signals:
    void valuesChanged();
    void changed(const QString &key); // The value a reader sees changed.
    void saveFailed(const QString &message);

private:
    struct Prop;
    static const std::vector<Prop> &props();
    static const Prop *find(const QString &key);
    QVariant read(const Prop &prop, const QVariant &stored) const;
    int enumValue(const QString &key) const;

    QString m_path;
    QString m_error;
    QVariantMap m_stored; // What the file holds, by key; unknown keys stay.
    bool m_dirty = false;
    QTimer m_saveTimer;
};
