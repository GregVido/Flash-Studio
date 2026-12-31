#pragma once

#include "ResourceEditing.hpp"

#include <algorithm>

namespace flash::timeline
{
struct Position
{
    double a = 1, b = 0, c = 0, d = 1, x = 0, y = 0;
    bool operator==(const Position&) const = default;
};

struct ColorTransform
{
    std::array<int, 4> multiplier{256, 256, 256, 256};
    std::array<int, 4> addition{};
    bool operator==(const ColorTransform&) const = default;

    double opacity() const { return std::clamp(multiplier[3] / 256.0 + addition[3] / 255.0, 0.0, 1.0); }
};

struct Shadow
{
    double blur_x{}, blur_y{}, dx{}, dy{}, strength{};
    std::array<unsigned, 4> color{};
    unsigned flags{};
    bool operator==(const Shadow&) const = default;
};
Asset shadow_png(const Asset& source, const Shadow& shadow, double scale);

struct Instance
{
    unsigned id{}, placed{}, clip_end{}, ratio{};
    Position transform;
    double opacity = 1.0;
    ColorTransform color;
    // Keep an editable diagonal filter independent of the placement tint.
    // Later move tags may replace either one without changing the other.
    std::optional<ColorTransform> filter_color;
    bool unsupported = false, visible = true;
    std::string name;
    std::string filters;
    std::vector<Shadow> shadows;
    Bytes metadata;
    unsigned blend{};
    std::vector<std::array<unsigned, 3>> clip_actions;
    // Keep the original FILTERLIST across matrix-only move records.
    std::shared_ptr<const Bytes> filter_data;
    bool operator==(const Instance&) const = default;
};

struct Effect
{
    unsigned kind{}, flags{};
    double x{}, y{}, angle{}, distance{}, strength{};
    std::array<unsigned, 4> color{}, highlight{};
    std::span<const std::array<unsigned, 4>> colors{};
    ByteView ratios{};
};
using FormatEffect = std::string(*)(const Effect&);

// Frame indices here are zero-based. An empty instance removes the occupant of a depth.
using PlacementVisitor = std::function<void(unsigned frame, unsigned depth, const Instance& item)>;
void visit_placements(const Movie& movie, std::optional<std::size_t> symbol, const PlacementVisitor& visit,
    FormatEffect format);

// One-based sparse keys. A placement holds until the next key at that depth.
// The four states of a button occupy independent columns, including empty states.
struct Key
{
    unsigned frame, id;
    std::string name;
    bool mask = false, hidden = false;
    Position transform{};
    unsigned clip_end{}, ratio{};
    ColorTransform color{};
    unsigned blend{};
    std::shared_ptr<const Bytes> filters;
};
struct Track
{
    enum class Kind { labels, sound, actions, layer };
    Kind kind;
    unsigned depth;
    std::vector<Key> keys;
};
std::vector<Track> tracks(const Movie& movie, std::optional<std::size_t> symbol);
// Rows are the original SWF depths in the desired front-to-back order.
Movie reorder(const Movie& movie, std::optional<std::size_t> symbol, std::span<const unsigned> rows);
struct Mask { unsigned depth, end; }; // end == 0 removes the mask
Movie set_masks(const Movie& movie, std::optional<std::size_t> symbol, std::span<const Mask> changes);
struct CopySource { unsigned frame, depth; std::size_t edit; };
Asset copy_preview(const Movie& movie, std::optional<std::size_t> symbol, unsigned frame, unsigned depth,
    unsigned character, bool raw = false);
EditableSpriteFrame raw_frame(const Movie& movie, std::optional<std::size_t> symbol, unsigned frame);
void set_effects(SpriteInstanceEdit& edit, const ColorTransform& color, ByteView filters, unsigned blend,
    unsigned version);
void copy_styles(const Movie& movie, std::optional<std::size_t> symbol, std::span<const CopySource> sources,
    std::span<SpriteInstanceEdit> edits);
unsigned edit_count(const Movie& movie, std::optional<std::size_t> symbol);
struct Retime
{
    unsigned depth, from, to; // from == to == 0 removes the entire display depth
};
Movie retime(const Movie& movie, std::optional<std::size_t> symbol, std::span<const Retime> changes,
    std::vector<std::size_t>& positions);
ResourceEdit extend_motion(const Movie& movie, std::optional<std::size_t> symbol, unsigned count,
    std::span<SpriteInstanceEdit> edits);
}
