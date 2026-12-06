#pragma once

#include <QByteArray>
#include <QString>

#include <stdexcept>

// `DataError` in keybr-binary/lib/errors.ts.
class DataError : public std::runtime_error {
public:
    explicit DataError(const char *message) : std::runtime_error(message) {}
};

// Big-endian writer with variable-length integers, `Writer` in
// keybr-binary/lib/io.ts.
class BinaryWriter {
public:
    BinaryWriter &putUint8(quint8 value);
    BinaryWriter &putUint16(quint16 value);
    BinaryWriter &putInt32(qint32 value);
    BinaryWriter &putUint32(quint32 value);
    BinaryWriter &putFloat32(float value);
    BinaryWriter &putFloat64(double value);
    BinaryWriter &putIntVlq(qint32 value);   // Zig-zag encoded.
    BinaryWriter &putUintVlq(quint32 value); // Seven bits a byte, high byte first.
    BinaryWriter &putString(const QString &value);
    BinaryWriter &putBuffer(const QByteArray &data);
    const QByteArray &buffer() const { return m_data; }

private:
    QByteArray m_data;
};

// `Reader` in keybr-binary/lib/io.ts. It throws DataError on truncated or
// malformed input, as upstream does.
class BinaryReader {
public:
    explicit BinaryReader(const QByteArray &data) : m_data(data) {}

    quint8 getUint8();
    quint16 getUint16();
    qint32 getInt32();
    quint32 getUint32();
    float getFloat32();
    double getFloat64();
    qint32 getIntVlq();
    quint32 getUintVlq();
    QString getString();
    QByteArray getBuffer(qsizetype byteLength);
    qsizetype position() const { return m_pos; }
    qsizetype remaining() const { return m_data.size() - m_pos; }

private:
    void ensureAvailable(qsizetype byteLength) const;
    QByteArray m_data;
    qsizetype m_pos = 0;
};
