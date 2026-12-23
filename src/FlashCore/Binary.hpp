#pragma once

#include <cmath>

#include "Swf.hpp"

#include <algorithm>
#include <bit>
#include <limits>
#include <stdexcept>

namespace flash
{
inline constexpr std::size_t max_file_size = 256 * 1024 * 1024;
inline constexpr std::size_t max_text_size = 2 * 1024 * 1024;
std::string encode_base64(ByteView bytes);

struct EmbeddedBitmap
{
    unsigned width{}, height{};
    std::string data_uri;
};

EmbeddedBitmap embedded_bitmap(const Movie& movie, std::size_t index);
struct BitmapTile
{
    std::size_t tag;
    unsigned x, y, width, height;
};
struct BitmapEdge
{
    unsigned side, position, start, end;
};
std::optional<Asset> join_bitmap_tiles(const Movie& movie, unsigned width, unsigned height,
    std::span<const BitmapTile> tiles, std::vector<BitmapEdge>& borders);
std::pair<unsigned, unsigned> bitmap_dimensions(const Asset& image);
Asset pcm_audio(unsigned settings, ByteView samples);

class Reader
{
public:
    explicit Reader(ByteView bytes) : bytes_(bytes) {}
    std::size_t position() const noexcept { return position_; }
    std::size_t remaining() const noexcept { return bytes_.size() - position_; }

    ByteView take(std::size_t size)
    {
        if (size > remaining())
            throw std::runtime_error("Données tronquées.");
        const auto result = bytes_.subspan(position_, size);
        position_ += size;
        return result;
    }

    void skip(std::size_t size) { take(size); }
    std::uint8_t u8() { return take(1).front(); }
    std::uint16_t u16()
    {
        const auto bytes = take(2);
        return static_cast<std::uint16_t>(bytes[0] | (bytes[1] << 8));
    }
    std::uint32_t u32()
    {
        const auto low = u16();
        return low | (static_cast<std::uint32_t>(u16()) << 16);
    }
    std::int32_t s24()
    {
        const auto bytes = take(3);
        const auto value = bytes[0] | (bytes[1] << 8) | (bytes[2] << 16);
        return (value & 0x800000) ? value - 0x1000000 : value;
    }
    std::uint32_t v32()
    {
        std::uint32_t value = 0;
        for (unsigned shift = 0; shift <= 28; shift += 7)
        {
            const auto byte = u8();
            if (shift == 28 && byte > 15)
                throw std::runtime_error("Entier ABC mal formé.");
            value |= static_cast<std::uint32_t>(byte & 127) << shift;
            if (byte < 128)
                return value;
        }
        throw std::runtime_error("Entier ABC mal formé.");
    }
    std::uint32_t u30()
    {
        const auto value = v32();
        if (value >= (1u << 30))
            throw std::runtime_error("Entier ABC hors limites.");
        return value;
    }
    double f64()
    {
        const auto low = u32();
        return std::bit_cast<double>((static_cast<std::uint64_t>(u32()) << 32) | low);
    }
    std::string string(std::size_t size)
    {
        const auto bytes = take(size);
        return {bytes.begin(), bytes.end()};
    }
    std::string cstring()
    {
        const auto rest = bytes_.subspan(position_);
        const auto end = std::ranges::find(rest, 0);
        if (end == rest.end())
            throw std::runtime_error("Chaîne SWF sans terminateur.");
        auto value = string(static_cast<std::size_t>(end - rest.begin()));
        skip(1);
        return value;
    }

private:
    ByteView bytes_;
    std::size_t position_ = 0;
};

class BitReader
{
public:
    explicit BitReader(Reader& input) : input_(input) {}
    void align() noexcept { left_ = 0; }
    std::uint32_t unsigned_bits(unsigned count)
    {
        std::uint32_t value = 0;
        for (unsigned i = 0; i < count; ++i)
        {
            if (left_ == 0)
            {
                current_ = input_.u8();
                left_ = 8;
            }
            value = (value << 1) | ((current_ >> --left_) & 1);
        }
        return value;
    }
    std::int32_t signed_bits(unsigned count)
    {
        if (!count)
            return 0;
        const auto value = unsigned_bits(count);
        const auto sign = std::uint32_t{1} << (count - 1);
        return std::bit_cast<std::int32_t>((value ^ sign) - sign);
    }
private:
    Reader& input_;
    unsigned current_ = 0, left_ = 0;
};

inline void skip_rect(Reader& reader)
{
    BitReader bits(reader);
    const auto count = bits.unsigned_bits(5);
    for (int i = 0; i < 4; ++i)
        bits.unsigned_bits(count);
}

struct Matrix
{
    double scale_x = 1, scale_y = 1, skew_x = 0, skew_y = 0;
    std::int32_t x = 0, y = 0;
};

inline Matrix read_matrix(Reader& reader)
{
    BitReader bits(reader);
    Matrix matrix;
    if (bits.unsigned_bits(1))
    {
        const auto width = bits.unsigned_bits(5);
        matrix.scale_x = bits.signed_bits(width) / 65536.0;
        matrix.scale_y = bits.signed_bits(width) / 65536.0;
    }
    if (bits.unsigned_bits(1))
    {
        const auto width = bits.unsigned_bits(5);
        matrix.skew_y = bits.signed_bits(width) / 65536.0;
        matrix.skew_x = bits.signed_bits(width) / 65536.0;
    }
    const auto width = bits.unsigned_bits(5);
    matrix.x = bits.signed_bits(width);
    matrix.y = bits.signed_bits(width);
    return matrix;
}

class BitWriter
{
public:
    explicit BitWriter(Bytes& out) : out_(out) {}
    void bits(std::uint32_t value, unsigned count)
    {
        for (unsigned i = count; i != 0; --i)
        {
            if (!offset_)
                out_.push_back(0);
            out_.back() |= static_cast<std::uint8_t>(((value >> (i - 1)) & 1) << (7 - offset_));
            offset_ = (offset_ + 1) % 8;
        }
    }
    void signed_bits(std::int32_t value, unsigned count) { bits(static_cast<std::uint32_t>(value), count); }
    void align() { offset_ = 0; }
private:
    Bytes& out_;
    unsigned offset_{};
};

inline unsigned signed_width(std::int32_t value)
{
    return static_cast<unsigned>(std::bit_width(value < 0 ? ~static_cast<std::uint32_t>(value) :
        static_cast<std::uint32_t>(value))) + 1;
}

inline void write_matrix(Bytes& out, const Matrix& matrix)
{
    BitWriter bits(out);
    const auto fixed = [](double value)
    {
        if (!std::isfinite(value) || value < -16384 || value > 1073741823.0 / 65536)
            throw std::runtime_error("Matrice SWF hors limites.");
        return static_cast<std::int32_t>(std::lround(value * 65536));
    };
    const auto pair = [&](std::int32_t x, std::int32_t y)
    {
        const auto width = std::max(signed_width(x), signed_width(y));
        if (width > 31)
            throw std::runtime_error("Matrice SWF hors limites.");
        bits.bits(width, 5);
        bits.signed_bits(x, width);
        bits.signed_bits(y, width);
    };
    const bool scale = matrix.scale_x != 1 || matrix.scale_y != 1;
    const bool skew = matrix.skew_x != 0 || matrix.skew_y != 0;
    bits.bits(scale, 1);
    if (scale)
        pair(fixed(matrix.scale_x), fixed(matrix.scale_y));
    bits.bits(skew, 1);
    if (skew)
        pair(fixed(matrix.skew_y), fixed(matrix.skew_x));
    pair(matrix.x, matrix.y);
}

inline void put16(Bytes& bytes, std::uint16_t value)
{
    bytes.push_back(static_cast<std::uint8_t>(value));
    bytes.push_back(static_cast<std::uint8_t>(value >> 8));
}

inline void put32(Bytes& bytes, std::uint32_t value)
{
    put16(bytes, static_cast<std::uint16_t>(value));
    put16(bytes, static_cast<std::uint16_t>(value >> 16));
}

inline void put_tag_header(Bytes& bytes, unsigned code, std::size_t size, bool long_header = false)
{
    const auto short_size = long_header ? std::size_t{63} : (std::min)(std::size_t{63}, size);
    put16(bytes, static_cast<std::uint16_t>((code << 6) | short_size));
    if (short_size == 63)
        put32(bytes, static_cast<std::uint32_t>(size));
}

inline void append(Bytes& bytes, ByteView suffix)
{
    if (suffix.size() > max_file_size || bytes.size() > max_file_size - suffix.size())
        throw std::runtime_error("La taille maximale prise en charge est de 256 Mio.");
    bytes.insert(bytes.end(), suffix.begin(), suffix.end());
}
}
