#include "resultio.h"

#include <QDateTime>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>

#include <cmath>
#include <limits>

#include "resultio_ids.h"

namespace ResultIo {

QByteArray header() {
    BinaryWriter writer;
    writer.putInt32(static_cast<qint32>(kHeaderSignature)).putInt32(static_cast<qint32>(kHeaderVersion));
    return writer.buffer();
}

bool validateHeader(BinaryReader &reader) {
    return reader.remaining() >= 8 && reader.getUint32() == kHeaderSignature && reader.getUint32() == kHeaderVersion;
}

namespace {

bool fitsUint32(double value) { return value >= 0 && value <= 4294967295.0 && value == std::floor(value); }

} // namespace

bool writeResult(BinaryWriter &writer, const Result &result) {
    const auto layout = layoutXid(result.layout);
    const auto textType = textTypeXid(result.textType);
    const double seconds = std::round(result.timeStamp / 1000);
    if (!layout || !textType || !fitsUint32(seconds) || result.time < 0 || result.length < 0 || result.errors < 0)
        return false;
    for (const auto &[codePoint, sample] : result.histogram.samples())
        if (sample.hitCount < 0 || sample.missCount < 0 || sample.timeToType < 0 || codePoint > 0xffffffffu)
            return false;
    writer.putUint8(*layout);
    writer.putUint8(*textType);
    writer.putUint32(static_cast<quint32>(seconds));
    writer.putUintVlq(static_cast<quint32>(result.time));
    writer.putUintVlq(static_cast<quint32>(result.length));
    writer.putUintVlq(static_cast<quint32>(result.errors));
    writer.putUintVlq(static_cast<quint32>(result.histogram.samples().size()));
    for (const auto &[codePoint, sample] : result.histogram.samples()) {
        writer.putUintVlq(static_cast<quint32>(codePoint));
        writer.putUintVlq(static_cast<quint32>(sample.hitCount));
        writer.putUintVlq(static_cast<quint32>(sample.missCount));
        writer.putUintVlq(static_cast<quint32>(sample.timeToType));
    }
    return true;
}

Result readResult(BinaryReader &reader) {
    const QString layout = layoutIdFromXid(reader.getUint8());
    const QString textType = textTypeIdFromXid(reader.getUint8());
    if (layout.isEmpty() || textType.isEmpty())
        throw DataError("Unknown xid");
    Result result;
    result.layout = layout;
    result.textType = textType;
    result.timeStamp = static_cast<double>(reader.getUint32()) * 1000;
    result.time = static_cast<int>(reader.getUintVlq());
    result.length = static_cast<int>(reader.getUintVlq());
    result.errors = static_cast<int>(reader.getUintVlq());
    const quint32 size = reader.getUintVlq();
    std::vector<Sample> samples;
    for (quint32 i = 0; i < size; ++i) {
        Sample sample;
        sample.codePoint = reader.getUintVlq();
        sample.hitCount = static_cast<int>(reader.getUintVlq());
        sample.missCount = static_cast<int>(reader.getUintVlq());
        sample.timeToType = static_cast<int>(reader.getUintVlq());
        samples.push_back(sample);
    }
    result.histogram = Histogram(std::move(samples));
    return result;
}

QByteArray fileChunk(const std::vector<Result> &results) {
    BinaryWriter writer;
    for (const Result &r : results)
        writeResult(writer, r);
    return writer.buffer();
}

QByteArray formatFile(const std::vector<Result> &results) { return header() + fileChunk(results); }

ParseOutcome parseRecords(const QByteArray &data) {
    ParseOutcome outcome;
    BinaryReader reader(data);
    try {
        while (reader.remaining() > 0)
            outcome.results.push_back(readResult(reader));
    } catch (const DataError &e) {
        return {{}, QStringLiteral("Invalid data format: %1").arg(QString::fromUtf8(e.what()))};
    }
    return outcome;
}

ParseOutcome parseFile(const QByteArray &data) {
    if (data.isEmpty())
        return {};
    BinaryReader reader(data);
    if (!validateHeader(reader))
        return {{}, QStringLiteral("Invalid header")};
    return parseRecords(data.mid(reader.position()));
}

namespace {

bool isSafeInteger(const QJsonValue &v) {
    if (!v.isDouble())
        return false;
    const double d = v.toDouble();
    return std::isfinite(d) && d == std::floor(d) && std::abs(d) <= 9007199254740991.0;
}

// `fixLegacyLayoutId` in legacyjson.ts.
QString fixLegacyLayoutId(const QString &id) {
    static const std::pair<const char *, const char *> renames[] = {
        {"be", "be-by"},
        {"cz", "cs-cz"},
        {"de", "de-de"},
        {"fr", "fr-fr"},
        {"it", "it-it"},
        {"pl", "pl-pl"},
        {"ru", "ru-ru"},
        {"se", "sv-se"},
        {"ua", "uk-ua"},
        {"uk", "en-uk"},
        {"us", "en-us"},
        {"us-canary-matrix", "en-canary-matrix"},
        {"us-colemak", "en-colemak"},
        {"us-colemak-dh", "en-colemak-dh-ansi"},
        {"us-colemak-dh-matrix", "en-colemak-dh-matrix"},
        {"us-dvorak", "en-dvorak"},
        {"us-workman", "en-workman"},
    };
    for (const auto &[from, to] : renames)
        if (id == QLatin1String(from))
            return QString::fromLatin1(to);
    return id;
}

// `fixTextTypeId` in legacyjson.ts.
QString fixTextTypeId(const QString &id) {
    if (id == QLatin1String("guided"))
        return QStringLiteral("generated");
    if (id == QLatin1String("custom"))
        return QStringLiteral("natural");
    return id;
}

// `histogramFromJson` in legacyjson.ts.
bool histogramFromJson(const QJsonValue &json, Histogram &out) {
    if (!json.isObject())
        return false;
    std::vector<Sample> samples;
    const QJsonObject object = json.toObject();
    for (auto it = object.begin(); it != object.end(); ++it) {
        bool ok = false;
        const uint codePoint = it.key().toUInt(&ok);
        if (!ok || codePoint == 0 || codePoint > 65535 || !it.value().isObject())
            return false;
        const QJsonObject s = it.value().toObject();
        if (!isSafeInteger(s["h"]) || !isSafeInteger(s["m"]) || !s["t"].isDouble() || !std::isfinite(s["t"].toDouble()))
            return false;
        samples.push_back({static_cast<CodePoint>(codePoint), static_cast<int>(s["h"].toDouble()),
                           static_cast<int>(s["m"].toDouble()), static_cast<int>(std::round(s["t"].toDouble()))});
    }
    out = Histogram(std::move(samples));
    return true;
}

// A record of keybr's "Download data" file (`Result.toJSON` in
// keybr-result/lib/result.ts): full field names, the time stamp as an ISO
// date, and the histogram as a list of samples. Its speed is derived, so it
// is not read.
bool resultFromDownload(const QJsonObject &o, Result &out) {
    if (!o["layout"].isString() || !o["textType"].isString() || !o["timeStamp"].isString()
        || !isSafeInteger(o["length"]) || !isSafeInteger(o["time"]) || !isSafeInteger(o["errors"])
        || !o["histogram"].isArray())
        return false;
    const QDateTime timeStamp = QDateTime::fromString(o["timeStamp"].toString(), Qt::ISODateWithMs);
    if (!timeStamp.isValid())
        return false;
    Result r;
    r.layout = fixLegacyLayoutId(o["layout"].toString());
    r.textType = fixTextTypeId(o["textType"].toString());
    if (!layoutXid(r.layout) || !textTypeXid(r.textType))
        return false;
    r.timeStamp = static_cast<double>(timeStamp.toMSecsSinceEpoch());
    r.length = static_cast<int>(o["length"].toDouble());
    r.time = static_cast<int>(o["time"].toDouble());
    r.errors = static_cast<int>(o["errors"].toDouble());
    std::vector<Sample> samples;
    for (const QJsonValue &value : o["histogram"].toArray()) {
        const QJsonObject sample = value.toObject();
        const double codePoint = sample["codePoint"].toDouble();
        if (!isSafeInteger(sample["codePoint"]) || codePoint <= 0 || codePoint > 65535
            || !isSafeInteger(sample["hitCount"]) || !isSafeInteger(sample["missCount"])
            || !sample["timeToType"].isDouble() || !std::isfinite(sample["timeToType"].toDouble()))
            return false;
        samples.push_back({static_cast<CodePoint>(codePoint), static_cast<int>(sample["hitCount"].toDouble()),
                           static_cast<int>(sample["missCount"].toDouble()),
                           static_cast<int>(std::round(sample["timeToType"].toDouble()))});
    }
    r.histogram = Histogram(std::move(samples));
    out = std::move(r);
    return true;
}

// `resultFromJson` in legacyjson.ts.
bool resultFromJson(const QJsonValue &json, Result &out) {
    if (!json.isObject())
        return false;
    const QJsonObject o = json.toObject();
    if (o.contains("layout"))
        return resultFromDownload(o, out);
    if (!o["l"].isString() || !o["m"].isString() || !isSafeInteger(o["ts"]) || !isSafeInteger(o["n"])
        || !isSafeInteger(o["t"]) || !isSafeInteger(o["e"]))
        return false;
    Result r;
    r.layout = fixLegacyLayoutId(o["l"].toString());
    r.textType = fixTextTypeId(o["m"].toString());
    if (!layoutXid(r.layout) || !textTypeXid(r.textType))
        return false; // `Layout.ALL.get` throws upstream and the record is dropped.
    r.timeStamp = o["ts"].toDouble();
    r.length = static_cast<int>(o["n"].toDouble());
    r.time = static_cast<int>(o["t"].toDouble());
    r.errors = static_cast<int>(o["e"].toDouble());
    if (!histogramFromJson(o["h"], r.histogram))
        return false;
    out = std::move(r);
    return true;
}

} // namespace

ParseOutcome parseLegacyJson(const QByteArray &data) {
    QJsonParseError parseError;
    const QJsonDocument document = QJsonDocument::fromJson(data, &parseError);
    if (parseError.error != QJsonParseError::NoError || !document.isArray())
        return {{}, QStringLiteral("Invalid JSON")};
    ParseOutcome outcome;
    for (const QJsonValue &value : document.array()) {
        Result r;
        if (resultFromJson(value, r)) // Like upstream, bad records are skipped.
            outcome.results.push_back(std::move(r));
    }
    return outcome;
}

ParseOutcome parseAny(const QByteArray &data) {
    return data.trimmed().startsWith('[') ? parseLegacyJson(data) : parseFile(data);
}

} // namespace ResultIo
