#pragma once

#include "Swf.hpp"

#include <array>
#include <utility>

namespace flash
{
using ResourceColor = std::array<std::uint8_t, 4>;

struct ResourceEdit
{
    Movie movie;
    std::size_t tag;
    std::vector<std::size_t> insertions;
};

enum class ShapePreset { rectangle, ellipse, triangle };

ResourceEdit import_bitmap(const Movie& movie, ByteView encoded);
ResourceEdit create_bitmap(const Movie& movie, unsigned width, unsigned height, ResourceColor color);
std::pair<unsigned, unsigned> bitmap_dimensions(const Movie& movie, std::size_t tag);
ResourceEdit create_bitmap_shape(const Movie& movie, std::size_t tag);
ResourceEdit create_shape(const Movie& movie, ShapePreset preset, unsigned width, unsigned height, ResourceColor color);
ResourceEdit create_sprite(const Movie& movie);
ResourceEdit create_text(const Movie& movie, unsigned width, unsigned height, std::string_view text);
ResourceEdit import_sound(const Movie& movie, const std::filesystem::path& audio);
ResourceEdit create_binary(const Movie& movie, ByteView bytes);
bool can_replace_raw_data(unsigned code) noexcept;
ResourceEdit replace_raw_data(const Movie& movie, std::size_t tag, ByteView bytes);

unsigned available_character_id(const Movie& movie);
// Inclusive free ranges also exclude imported IDs and linkage records that
// have no local definition. Editor drafts reserve their IDs before rendering.
std::vector<std::pair<unsigned, unsigned>> available_character_ranges(const Movie& movie);
// Each record starts with the character ID. Nested placements intentionally
// keep their IDs so that the library dependencies remain shared.
struct SymbolCopy
{
    std::vector<std::pair<unsigned, Bytes>> records;
};
std::shared_ptr<const SymbolCopy> copy_symbol(const Movie& movie, unsigned id);
struct SymbolDraft
{
    unsigned id;
    std::string name;
    bool button;
    std::shared_ptr<const SymbolCopy> copy{};
};
Movie declare_symbols(const Movie& movie, std::span<const SymbolDraft> drafts);
ResourceEdit insert_symbol(const Movie& movie, unsigned code, ByteView payload, std::optional<std::size_t> before = {});
std::optional<std::string> export_identifier(const Movie& movie, unsigned character);
ResourceEdit assign_export_identifier(const Movie& movie, unsigned character, std::string_view name);

ResourceEdit append_timeline_frames(const Movie& movie, std::optional<std::size_t> sprite, unsigned count,
    bool blank, std::string_view label = {});
bool can_place_character(unsigned code);
ResourceEdit place_timeline_character(const Movie& movie, std::optional<std::size_t> sprite, unsigned frame,
    unsigned character, std::int32_t x, std::int32_t y, std::string_view name);

// Simple frame commands are encoded natively. Precompiled AVM1 can also be inserted as a complete action block.
Bytes compile_frame_commands(std::string_view source, unsigned swf_version);
ResourceEdit add_avm1_frame_script(const Movie& movie, std::optional<std::size_t> sprite, unsigned frame, ByteView actions);
}
