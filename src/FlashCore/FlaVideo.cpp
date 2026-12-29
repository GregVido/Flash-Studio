#include "FlaMedia.hpp"

#include <cmath>
#include <format>

namespace flash::fla
{
namespace
{
std::string video_type(unsigned codec)
{
    switch (codec)
    {
    case 2: return "h263 media";
    case 3: return "screen share media";
    case 4: return "vp6 media";
    case 5: return "vp6 alpha media";
    default: throw std::runtime_error(std::format("Codec vidéo {} non pris en charge.", codec));
    }
}

// Read the frame dependencies without decoding or re-encoding any pixels.
bool key_frame(unsigned codec, ByteView packet, unsigned width, unsigned height)
{
    Reader in(packet);
    if (codec == 2)
    {
        BitReader bits(in);
        if (bits.unsigned_bits(17) != 1) throw std::runtime_error("En-tête vidéo H.263 invalide.");
        bits.unsigned_bits(13); // version and temporal reference
        const auto size = bits.unsigned_bits(3);
        if (size < 2) bits.unsigned_bits(size ? 32 : 16);
        return bits.unsigned_bits(2) == 0;
    }
    if (codec == 3)
    {
        BitReader bits(in);
        const auto dx = 16 * (bits.unsigned_bits(4) + 1);
        const auto w = bits.unsigned_bits(12);
        const auto dy = 16 * (bits.unsigned_bits(4) + 1);
        if (w != width || bits.unsigned_bits(12) != height)
            throw std::runtime_error("Dimensions Screen Video incompatibles.");
        bool complete = true;
        for (unsigned y = 0; y < height; y += dy)
            for (unsigned x = 0; x < width; x += dx)
            {
                const auto high = in.u8();
                const auto length = (high << 8) | in.u8();
                if (!length) complete = false;
                in.skip(length);
            }
        return complete;
    }
    // VP6 has a crop byte, and VP6 with alpha has an additional 24-bit offset.
    in.skip(codec == 5 ? 4 : 1);
    return !(in.u8() & 0x80);
}

void number(Bytes& out, double value)
{
    const auto bits = std::bit_cast<std::uint64_t>(value);
    put32(out, static_cast<std::uint32_t>(bits));
    put32(out, static_cast<std::uint32_t>(bits >> 32));
}
}

Video embedded_video(ByteView definition, std::span<const ByteView> frames, double fps)
{
    Reader in(definition);
    const auto id = in.u16(), count = in.u16(), width = in.u16(), height = in.u16();
    in.skip(1);
    const auto codec = in.u8();
    if (!width || !height || width > 4096 || height > 4096 || !std::isfinite(fps) || fps <= 0)
        throw std::runtime_error("Dimensions ou cadence vidéo invalides.");
    if (!count || count != frames.size())
        throw std::runtime_error(std::format("Flux vidéo incomplet ({} images sur {}).", frames.size(), count));
    Video video{width, height, video_type(codec), count / fps, {}};
    std::vector<ByteView> packets(count);
    std::size_t size = 0;
    for (auto frame : frames)
    {
        Reader data(frame);
        const auto stream = data.u16(), index = data.u16();
        if (stream != id || index >= count || !data.remaining() || !packets[index].empty())
            throw std::runtime_error("Numérotation vidéo invalide ou paquet manquant.");
        packets[index] = data.take(data.remaining());
        size += packets[index].size();
    }

    // Animate's embedded movie cache: little-endian video descriptor, linked
    // packet index, compressed frame data and an empty audio descriptor.
    auto& out = video.cache;
    const auto total = 76 + 17 * packets.size() + 4 + size + 21;
    if (total > max_file_size) throw std::runtime_error("Cache vidéo trop volumineux.");
    out.reserve(total);
    out = {3, codec, 0, 0, 0};
    number(out, fps);
    number(out, 0);
    put32(out, 0);
    put32(out, 0);
    put32(out, width);
    put32(out, height);
    number(out, video.duration);
    put32(out, 0);
    out.push_back(1);
    put32(out, 1);
    out.push_back(0);
    put32(out, 1);
    number(out, 100);
    put32(out, 24);
    put32(out, 0);
    out.push_back(1);
    std::uint32_t offset = 0;
    for (unsigned i = 0; i < count; ++i)
    {
        const auto length = static_cast<std::uint32_t>(packets[i].size());
        put32(out, offset);
        put32(out, length);
        put32(out, 1);
        put32(out, key_frame(codec, packets[i], width, height) ? 5 : 4);
        out.push_back(i + 1 < count);
        offset += length;
    }
    put32(out, offset);
    for (auto packet : packets) append(out, packet);
    put32(out, 1);
    put32(out, 0);
    out.push_back(0);
    put32(out, 0);
    put32(out, 0x00fffeff);
    put32(out, 0);
    return video;
}
}
