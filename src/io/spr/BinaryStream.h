#pragma once

#include <QByteArray>
#include <QString>
#include <cstdint>
#include <cstring>

namespace gss {

class BinaryReader {
public:
    explicit BinaryReader(const QByteArray& data) : m_data(data) {}

    qsizetype size() const { return m_data.size(); }
    qsizetype position() const { return m_pos; }
    qsizetype remaining() const { return m_data.size() - m_pos; }
    bool hasRemaining(qsizetype bytes) const { return bytes >= 0 && remaining() >= bytes; }

    bool readBytes(void* dst, qsizetype count) {
        if (!hasRemaining(count)) {
            return false;
        }
        if (count > 0) {
            std::memcpy(dst, m_data.constData() + m_pos, static_cast<size_t>(count));
            m_pos += count;
        }
        return true;
    }

    bool readU8(uint8_t& out) {
        if (!hasRemaining(1)) return false;
        out = static_cast<uint8_t>(m_data.at(m_pos++));
        return true;
    }

    bool readU16LE(uint16_t& out) {
        if (!hasRemaining(2)) return false;
        const uint8_t* p = reinterpret_cast<const uint8_t*>(m_data.constData() + m_pos);
        out = static_cast<uint16_t>(p[0]) | (static_cast<uint16_t>(p[1]) << 8);
        m_pos += 2;
        return true;
    }

    bool readI32LE(int32_t& out) {
        uint32_t u = 0;
        if (!readU32LE(u)) return false;
        std::memcpy(&out, &u, sizeof(out));
        return true;
    }

    bool readU32LE(uint32_t& out) {
        if (!hasRemaining(4)) return false;
        const uint8_t* p = reinterpret_cast<const uint8_t*>(m_data.constData() + m_pos);
        out = static_cast<uint32_t>(p[0]) |
              (static_cast<uint32_t>(p[1]) << 8) |
              (static_cast<uint32_t>(p[2]) << 16) |
              (static_cast<uint32_t>(p[3]) << 24);
        m_pos += 4;
        return true;
    }

    bool readF32LE(float& out) {
        uint32_t u = 0;
        if (!readU32LE(u)) return false;
        static_assert(sizeof(float) == sizeof(uint32_t), "float must be 32-bit IEEE 754");
        std::memcpy(&out, &u, sizeof(out));
        return true;
    }

private:
    const QByteArray& m_data;
    qsizetype m_pos = 0;
};

class BinaryWriter {
public:
    const QByteArray& data() const { return m_data; }

    void writeBytes(const void* src, qsizetype count) {
        if (count > 0) {
            m_data.append(reinterpret_cast<const char*>(src), count);
        }
    }

    void writeU8(uint8_t v) {
        m_data.append(static_cast<char>(v));
    }

    void writeU16LE(uint16_t v) {
        m_data.append(static_cast<char>(v & 0xFF));
        m_data.append(static_cast<char>((v >> 8) & 0xFF));
    }

    void writeU32LE(uint32_t v) {
        m_data.append(static_cast<char>(v & 0xFF));
        m_data.append(static_cast<char>((v >> 8) & 0xFF));
        m_data.append(static_cast<char>((v >> 16) & 0xFF));
        m_data.append(static_cast<char>((v >> 24) & 0xFF));
    }

    void writeI32LE(int32_t v) {
        uint32_t u = 0;
        std::memcpy(&u, &v, sizeof(u));
        writeU32LE(u);
    }

    void writeF32LE(float v) {
        uint32_t u = 0;
        std::memcpy(&u, &v, sizeof(u));
        writeU32LE(u);
    }

private:
    QByteArray m_data;
};

} // namespace gss
