#pragma once

#include <QByteArray>
#include <QString>

#include <vector>

#include "binaryio.h"
#include "result.h"

// The result file format of keybr-result-io (binary.ts, header.ts, file.ts,
// legacyjson.ts). A file written here imports on keybr.com and the reverse.
namespace ResultIo {

constexpr quint32 kHeaderSignature = 0x4b455942;
constexpr quint32 kHeaderVersion = 2;

// `HEADER` in header.ts: signature and version, eight bytes.
QByteArray header();
// `validateHeader` in header.ts. Consumes the header when it is valid.
bool validateHeader(BinaryReader &reader);

// `writeResult` in binary.ts. Returns false and writes nothing when the
// result cannot be stored: an id with no xid, or a value the format has no
// room for (upstream throws there).
bool writeResult(BinaryWriter &writer, const Result &result);
// `readResult` in binary.ts. Throws DataError on an unknown xid or short data.
Result readResult(BinaryReader &reader);

// `fileChunk` in file.ts: records only, no header. Unstorable results are skipped.
QByteArray fileChunk(const std::vector<Result> &results);
// `formatFile` in file.ts: header and records.
QByteArray formatFile(const std::vector<Result> &results);

struct ParseOutcome {
    std::vector<Result> results;
    QString error; // Empty on success.
    bool ok() const { return error.isEmpty(); }
};

// `parseFile` with `readStructuredContent`: empty data is an empty file.
ParseOutcome parseFile(const QByteArray &data);
// Records without a header, as `fileChunk` writes them and appends make them.
ParseOutcome parseRecords(const QByteArray &data);
// A JSON array of results: keybr's legacy records (`resultFromJson` in
// legacyjson.ts) or those of its "Download data" file, `typing-data.json`.
ParseOutcome parseLegacyJson(const QByteArray &data);
// A binary file or, when the content starts with `[`, a JSON array.
ParseOutcome parseAny(const QByteArray &data);

} // namespace ResultIo
