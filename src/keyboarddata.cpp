#include "keyboarddata.h"

#include <QFile>
#include <QJsonDocument>

const QJsonObject &KeyboardData::root() {
    static const QJsonObject object = [] {
        QFile file(QStringLiteral(":/data/keyboard.json"));
        if (!file.open(QIODevice::ReadOnly))
            return QJsonObject();
        return QJsonDocument::fromJson(file.readAll()).object();
    }();
    return object;
}
