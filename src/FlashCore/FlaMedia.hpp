#pragma once

#include "ShapeEditing.hpp"

namespace flash::fla
{
struct PersistentField
{
    std::string key, type, value;
};

bool valid_xmp(ByteView bytes);
std::vector<PersistentField> placement_fields(ByteView bytes);

struct Video
{
    unsigned width{}, height{};
    std::string type;
    double duration{};
    Bytes cache;
};

Video embedded_video(ByteView definition, std::span<const ByteView> frames, double fps);

struct Field
{
    std::size_t flags_offset;
    std::size_t text_offset;
    std::size_t end_offset;
    std::string initial, variable;
    std::array<int, 4> bounds{};
    unsigned font_height = 240;
    unsigned font_id{};
    std::string font_class;
    std::array<unsigned, 4> color{0, 0, 0, 255};
    unsigned alignment{}, left_margin{}, right_margin{}, maximum{}, flags{}, layout{};
    int indent{}, leading{};
};

Field text_field(const Movie& movie, std::size_t tag);
struct TextStyle
{
    std::string face;
    unsigned height{}, rgb{}, alignment{};
    double spacing{};
    bool kerning = true, bold{}, italic{}, underline{};
    bool operator==(const TextStyle&) const = default;
};

struct TextRun
{
    TextStyle style;
    std::string characters;
};

std::vector<TextRun> text_runs(const Field& field, const std::string& face);
ShapeDrawing outlined_text(const Movie& movie, std::size_t tag);
Bytes bitmap_cache(ByteView png);
Asset wave_audio(const std::filesystem::path& audio);
}
