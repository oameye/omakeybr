#include "binaryio.h"

#include <cstring>

namespace {

void putBytes(QByteArray &out, quint64 value, int count) {
    for (int shift = (count - 1) * 8; shift >= 0; shift -= 8)
        out.append(static_cast<char>((value >> shift) & 0xff));
}

} // namespace

BinaryWriter &BinaryWriter::putUint8(quint8 value) {
    m_data.append(static_cast<char>(value));
    return *this;
}

BinaryWriter &BinaryWriter::putUint16(quint16 value) {
    putBytes(m_data, value, 2);
    return *this;
}

BinaryWriter &BinaryWriter::putInt32(qint32 value) { return putUint32(static_cast<quint32>(value)); }

BinaryWriter &BinaryWriter::putUint32(quint32 value) {
    putBytes(m_data, value, 4);
    return *this;
}

BinaryWriter &BinaryWriter::putFloat32(float value) {
    quint32 bits = 0;
    std::memcpy(&bits, &value, sizeof bits);
    return putUint32(bits);
}

BinaryWriter &BinaryWriter::putFloat64(double value) {
    quint64 bits = 0;
    std::memcpy(&bits, &value, sizeof bits);
    putBytes(m_data, bits, 8);
    return *this;
}

BinaryWriter &BinaryWriter::putIntVlq(qint32 value) {
    const quint32 bits = static_cast<quint32>(value);
    return putUintVlq((bits << 1) ^ (value < 0 ? 0xffffffffu : 0u));
}

BinaryWriter &BinaryWriter::putUintVlq(quint32 value) {
    // The same thresholds as upstream's #putVlq.
    if (value > 266338304)
        putUint8(static_cast<quint8>(((value >> 28) & 15) | 128));
    if (value > 2080768)
        putUint8(static_cast<quint8>(((value >> 21) & 127) | 128));
    if (value > 16256)
        putUint8(static_cast<quint8>(((value >> 14) & 127) | 128));
    if (value > 127)
        putUint8(static_cast<quint8>(((value >> 7) & 127) | 128));
    return putUint8(static_cast<quint8>(value & 127));
}

BinaryWriter &BinaryWriter::putString(const QString &value) {
    const QByteArray utf8 = value.toUtf8();
    putUintVlq(static_cast<quint32>(utf8.size()));
    m_data.append(utf8);
    return *this;
}

BinaryWriter &BinaryWriter::putBuffer(const QByteArray &data) {
    m_data.append(data);
    return *this;
}

void BinaryReader::ensureAvailable(qsizetype byteLength) const {
    if (byteLength < 0 || m_pos + byteLength > m_data.size())
        throw DataError("Premature end of data");
}

quint8 BinaryReader::getUint8() {
    ensureAvailable(1);
    return static_cast<quint8>(m_data[m_pos++]);
}

quint16 BinaryReader::getUint16() {
    ensureAvailable(2);
    const quint8 a = getUint8();
    const quint8 b = getUint8();
    return static_cast<quint16>((a << 8) | b);
}

quint32 BinaryReader::getUint32() {
    ensureAvailable(4);
    quint32 value = 0;
    for (int i = 0; i < 4; ++i)
        value = (value << 8) | getUint8();
    return value;
}

qint32 BinaryReader::getInt32() { return static_cast<qint32>(getUint32()); }

float BinaryReader::getFloat32() {
    const quint32 bits = getUint32();
    float value = 0;
    std::memcpy(&value, &bits, sizeof value);
    return value;
}

double BinaryReader::getFloat64() {
    ensureAvailable(8);
    quint64 bits = 0;
    for (int i = 0; i < 8; ++i)
        bits = (bits << 8) | getUint8();
    double value = 0;
    std::memcpy(&value, &bits, sizeof value);
    return value;
}

qint32 BinaryReader::getIntVlq() {
    const quint32 value = getUintVlq();
    return static_cast<qint32>((value >> 1) ^ (0u - (value & 1))); // Zig-zag back to two's complement.
}

quint32 BinaryReader::getUintVlq() {
    quint32 value = 0;
    const quint8 b0 = getUint8();
    value = (value << 7) | (b0 & 0x7f);
    if ((b0 & 0x80) == 0)
        return value;
    for (int i = 1; i < 4; ++i) {
        const quint8 b = getUint8();
        value = (value << 7) | (b & 0x7f);
        if ((b & 0x80) == 0)
            return value;
    }
    const quint8 b4 = getUint8();
    value = (value << 7) | (b4 & 0x7f);
    if ((b4 & 0x80) == 0) {
        if ((b0 & 0x7f) > 15)
            throw DataError("Too many leading bits");
        return value;
    }
    throw DataError("Too many trailing bits");
}

QString BinaryReader::getString() {
    const quint32 byteLength = getUintVlq();
    ensureAvailable(byteLength);
    // keybr-binary/lib/utf8.ts decode: lead byte decides the length, the
    // continuation bytes are not checked.
    QString value;
    const qsizetype end = m_pos + byteLength;
    auto next = [&]() { return static_cast<quint8>(m_data[m_pos++]); };
    while (m_pos < end) {
        const quint8 b0 = next();
        char32_t cp = 0;
        if (b0 < 0x80) {
            cp = b0;
        } else if ((b0 & 0xe0) == 0xc0) {
            if (m_pos + 1 > end)
                throw DataError("Truncated UTF-8 stream");
            cp = (static_cast<char32_t>(b0 & 0x1f) << 6) | (next() & 0x3f);
        } else if ((b0 & 0xf0) == 0xe0) {
            if (m_pos + 2 > end)
                throw DataError("Truncated UTF-8 stream");
            const quint8 b1 = next();
            const quint8 b2 = next();
            cp = (static_cast<char32_t>(b0 & 0x0f) << 12) | (static_cast<char32_t>(b1 & 0x3f) << 6) | (b2 & 0x3f);
        } else if ((b0 & 0xf8) == 0xf0) {
            if (m_pos + 3 > end)
                throw DataError("Truncated UTF-8 stream");
            const quint8 b1 = next();
            const quint8 b2 = next();
            const quint8 b3 = next();
            cp = (static_cast<char32_t>(b0 & 0x07) << 18) | (static_cast<char32_t>(b1 & 0x3f) << 12)
                 | (static_cast<char32_t>(b2 & 0x3f) << 6) | (b3 & 0x3f);
            if (cp > 0x10ffff)
                throw DataError("Invalid code point");
        } else {
            throw DataError("Broken UTF-8 stream");
        }
        value += QString::fromUcs4(&cp, 1);
    }
    return value;
}

QByteArray BinaryReader::getBuffer(qsizetype byteLength) {
    ensureAvailable(byteLength);
    const QByteArray out = m_data.mid(m_pos, byteLength);
    m_pos += byteLength;
    return out;
}
