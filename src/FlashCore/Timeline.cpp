#include "Binary.hpp"
#include "TimelineData.hpp"
#include "Avm1Code.hpp"
#include "ClassEditing.hpp"
#include "ResourceEditing.hpp"
#include "ShapeEditing.hpp"
#include "WebExport.hpp"

#include <array>
#include <cmath>
#include <format>
#include <map>
#include <numeric>
#include <set>
#include <utility>

namespace flash
{
struct PlacementStyle
{
    Bytes color, filters, background;
    bool authored = false;
    std::optional<std::uint8_t> blend, cache, visible;
    unsigned flags() const
    {
        return (filters.empty() ? 0u : 1u) | (blend ? 2u : 0u) | (cache ? 4u : 0u) |
            (visible ? 32u : 0u) | (background.empty() ? 0u : 64u);
    }
    void append_effects(Bytes& out) const
    {
        append(out, filters);
        if (blend) out.push_back(*blend);
        if (cache) out.push_back(*cache);
        if (visible) out.push_back(*visible);
        append(out, background);
    }
};

namespace
{
using timeline::Position;
using timeline::Instance;
using timeline::ColorTransform;

Position operator*(const Position& l, const Position& r)
{
    return {l.a * r.a + l.c * r.b, l.b * r.a + l.d * r.b,
        l.a * r.c + l.c * r.d, l.b * r.c + l.d * r.d,
        l.a * r.x + l.c * r.y + l.x, l.b * r.x + l.d * r.y + l.y};
}

Position position(Matrix m) { return {m.scale_x, m.skew_y, m.skew_x, m.scale_y, static_cast<double>(m.x), static_cast<double>(m.y)}; }

std::string transform(const Position& p)
{
    return std::format("matrix({:g} {:g} {:g} {:g} {:g} {:g})", p.a, p.b, p.c, p.d, p.x, p.y);
}

struct Bounds
{
    double x1{}, y1{}, x2{}, y2{};
    bool valid = false;

    bool operator==(const Bounds&) const = default;
    bool contains(double x, double y) const { return valid && x >= x1 && x <= x2 && y >= y1 && y <= y2; }

    void add(double x, double y)
    {
        if (!std::isfinite(x) || !std::isfinite(y))
            throw std::runtime_error("Transformation de scène hors limites.");
        if (!valid)
            *this = {x, y, x, y, true};
        x1 = std::min(x1, x);
        y1 = std::min(y1, y);
        x2 = std::max(x2, x);
        y2 = std::max(y2, y);
    }

    void add(const Bounds& shape, const Position& p)
    {
        for (const auto x : {shape.x1, shape.x2})
            for (const auto y : {shape.y1, shape.y2})
                add(p.a * x + p.c * y + p.x, p.b * x + p.d * y + p.y);
    }
};

struct Display
{
    std::map<unsigned, Instance> layers;
    std::optional<std::array<unsigned, 3>> background;
};

ColorTransform read_color_transform(Reader& input, bool alpha)
{
    BitReader bits(input);
    const auto has_addition = bits.unsigned_bits(1), has_multiplier = bits.unsigned_bits(1);
    const auto width = bits.unsigned_bits(4);
    ColorTransform color;
    const auto channels = alpha ? 4 : 3;
    if (has_multiplier)
        for (int channel = 0; channel < channels; ++channel)
            color.multiplier[channel] = bits.signed_bits(width);
    if (has_addition)
        for (int channel = 0; channel < channels; ++channel)
            color.addition[channel] = bits.signed_bits(width);
    return color;
}

std::string read_filters(Reader& input, bool* omitted, timeline::FormatEffect format = nullptr,
    std::optional<ColorTransform>* tint = nullptr, std::vector<timeline::Shadow>* preview = nullptr)
{
    if (preview) preview->clear();
    if (tint) tint->reset();
    bool only_blur = true;
    std::string filters;
    const auto emit = [&](std::string filter)
    {
        if (!filters.empty())
            filters += ',';
        filters += std::move(filter);
    };
    const auto fixed = [&] { return std::bit_cast<std::int32_t>(input.u32()) / 65536.0; };
    const auto scalar = [&] { return static_cast<double>(std::bit_cast<float>(input.u32())); };
    const auto count = input.u8();
    for (unsigned i = 0; i < count; ++i)
    {
        const auto kind = input.u8();
        // Animate exposes independent channels as a Color transform, not
        // a generic matrix. Only move a tint across a blur when the alpha
        // is unchanged and no intermediate RGB value can clip.
        if (format && tint && kind == 6 && only_blur)
        {
            ColorTransform effect;
            bool valid = true;
            for (unsigned row = 0; row < 4; ++row)
            {
                for (unsigned col = 0; col < 4; ++col)
                {
                    const auto k = scalar();
                    if (col != row) valid &= k == 0;
                    else if (!std::isfinite(k) || std::abs(k) > 1) valid = false;
                    else effect.multiplier[row] = static_cast<int>(std::lround(256 * k));
                }
                const auto offset = scalar();
                if (!std::isfinite(offset) || std::abs(offset) > 255) valid = false;
                else effect.addition[row] = static_cast<int>(std::lround(offset));
                if (i)
                {
                    const auto end = effect.addition[row] + effect.multiplier[row] * 255 / 256.0;
                    valid &= effect.addition[row] >= 0 && end >= 0 && end <= 255;
                }
            }
            if (i && (effect.multiplier[3] != 256 || effect.addition[3])) valid = false;
            if (valid) *tint = effect;
            else if (omitted) *omitted = true;
            only_blur = false;
            continue;
        }
        only_blur &= kind == 1;
        if (preview && kind != 0 && kind != 2) *omitted = true;
        if (omitted && (!format || kind <= 4 || kind == 7) && (!preview || kind == 0 || kind == 2))
            switch (kind)
            {
            case 0: case 1: case 2: case 3:
            {
                if (kind == 3 && !format) { *omitted = true; break; }
                std::array<unsigned, 4> color{}, highlight{};
                if (kind != 1)
                    for (auto& channel : color)
                        channel = input.u8();
                if (kind == 3)
                    for (auto& channel : highlight)
                        channel = input.u8();
                const auto x = fixed(), y = fixed();
                const auto angle = kind == 0 || kind == 3 ? fixed() : 0;
                const auto distance = kind == 0 || kind == 3 ? fixed() : 0;
                const auto strength = kind == 1 ? 1.0 : input.u16() / 256.0;
                const auto flags = input.u8();
                if (x < 0 || y < 0 || x > 255 || y > 255 || std::abs(distance) > 255)
                {
                    *omitted = true;
                    continue;
                }
                if (preview)
                    preview->push_back({x, y, distance * std::cos(angle), distance * std::sin(angle), strength, color, flags});
                else if (format)
                    filters += format({kind, flags, x, y, angle, distance, strength, color, highlight});
                else if (kind == 1)
                    emit(std::format("[1,{:g},{:g},{}]", x, y, flags >> 3));
                else
                    emit(std::format("[{},{:g},{:g},{:g},{:g},\"#{:02x}{:02x}{:02x}\",{:g},{},{}]",
                        kind, x, y, distance * std::cos(angle), distance * std::sin(angle), color[0], color[1], color[2],
                        color[3] * strength / 255.0, flags & 0xe0, flags & 31));
                continue;
            }
            case 6:
            {
                std::string matrix = "[6";
                bool finite = true;
                for (unsigned term = 0; term < 20; ++term)
                {
                    const auto value = scalar();
                    finite &= std::isfinite(value);
                    matrix += std::format(",{:g}", term % 5 == 4 ? value / 255.0 : value);
                }
                if (finite)
                    emit(matrix + ']');
                else
                    *omitted = true;
                continue;
            }
            case 4: case 7:
            {
                const auto stop_count = input.u8();
                std::vector<std::array<unsigned, 4>> colors(stop_count);
                for (auto& color : colors)
                    for (auto& channel : color)
                        channel = input.u8();
                const auto ratios = input.take(stop_count);
                const auto x = fixed(), y = fixed(), angle = fixed(), distance = fixed();
                const auto strength = input.u16() / 256.0;
                const auto flags = input.u8();
                if (!stop_count || x < 0 || y < 0 || x > 255 || y > 255 || std::abs(distance) > 255)
                    *omitted = true;
                else if (format)
                    filters += format({kind, flags, x, y, angle, distance, strength, {}, {}, colors, ratios});
                else
                {
                    std::string stops;
                    for (std::size_t j = 0; j < colors.size(); ++j)
                    {
                        const auto& color = colors[j];
                        if (j) stops += ',';
                        stops += std::format("[{},{},{},{},{}]", ratios[j], color[0], color[1], color[2], color[3]);
                    }
                    emit(std::format("[{},{:g},{:g},{:g},{:g},[{}],{:g},{},{}]", kind, x, y,
                        distance * std::cos(angle), distance * std::sin(angle), stops, strength, flags & 0xf0, flags & 15));
                }
                continue;
            }
            case 5:
            {
                const auto columns = input.u8(), rows = input.u8();
                const auto divisor = scalar(), bias = scalar();
                std::vector<double> kernel(columns * rows);
                bool finite = std::isfinite(divisor) && std::isfinite(bias);
                for (auto& coefficient : kernel)
                {
                    coefficient = scalar();
                    finite &= std::isfinite(coefficient);
                }
                input.skip(3);
                const auto alpha = input.u8();
                const auto flags = input.u8();
                if (!finite || !divisor || !columns || !rows || columns > 15 || rows > 15 || (!(flags & 2) && alpha))
                {
                    *omitted = true;
                    continue;
                }
                auto filter = std::format("[5,{},{},{:g},{:g},{},[", columns, rows, divisor, bias / 255.0, flags);
                for (auto coefficient = kernel.rbegin(); coefficient != kernel.rend(); ++coefficient)
                {
                    if (coefficient != kernel.rbegin())
                        filter += ',';
                    filter += std::format("{:g}", *coefficient);
                }
                emit(filter + "]]");
                continue;
            }
            default: *omitted = true; break;
            }
        if (format && omitted) *omitted = true;
        switch (kind)
        {
        case 0: input.skip(23); break;
        case 1: input.skip(9); break;
        case 2: input.skip(15); break;
        case 3: input.skip(27); break;
        case 4: case 7:
        {
            const auto colors = input.u8();
            input.skip(5 * colors + 19);
            break;
        }
        case 5:
        {
            const auto columns = input.u8(), rows = input.u8();
            input.skip(4 * columns * rows + 13);
            break;
        }
        case 6: input.skip(80); break;
        default: throw std::runtime_error("Filtre SWF inconnu.");
        }
    }
    return filters;
}

std::string_view blend_name(unsigned mode)
{
    constexpr std::string_view names[]{"", "", "isolate", "multiply", "screen", "lighten", "darken",
        "difference", "plus-lighter", "", "", "alpha", "erase", "overlay", "hard-light"};
    return mode < std::size(names) ? names[mode] : std::string_view{};
}

void place_object(Display& display, unsigned code, ByteView payload, unsigned frame, bool* omitted = nullptr,
    ByteView* actions = nullptr, timeline::FormatEffect format = nullptr, bool preview = false, bool capture = false)
{
    Reader input(payload);
    if (code == 4)
    {
        Instance item;
        item.id = input.u16();
        const auto depth = input.u16();
        item.placed = frame;
        item.transform = position(read_matrix(input));
        if (input.remaining())
            item.color = read_color_transform(input, false);
        display.layers[depth] = item;
        return;
    }

    const auto flags = input.u8();
    const auto extra = code == 70 || code == 94 ? input.u8() : 0;
    const auto depth = input.u16();
    const auto previous = display.layers.find(depth);
    const auto move = (flags & 1) != 0;
    Instance item = move && previous != display.layers.end() ? previous->second : Instance{};
    // A bitmap embedded by character ID starts with the ID, even when HasImage is set.
    if (extra & 8)
        input.cstring();
    if (flags & 2)
    {
        const auto id = input.u16();
        if (id != item.id)
        {
            item.ratio = 0;
            item.metadata.clear();
        }
        item.id = id;
        item.placed = frame;
    }
    if (flags & 4)
        item.transform = position(read_matrix(input));
    if (flags & 8)
    {
        item.color = read_color_transform(input, true);
        item.opacity = item.color.opacity();
    }
    if (flags & 16)
        item.ratio = input.u16();
    if (flags & 32)
        item.name = input.cstring();
    if (flags & 64)
        item.clip_end = input.u16();
    if (!item.id && !actions)
        return;
    if ((extra & 32) || omitted || code == 94 || preview || capture)
    {
        if (extra & 1)
        {
            const auto start = input.position();
            item.filters = read_filters(input, preview ? &item.unsupported : omitted, format, &item.filter_color,
                preview ? &item.shadows : nullptr);
            if (capture) item.filter_data = std::make_shared<Bytes>(payload.begin() + start, payload.begin() + input.position());
        }
        if (extra & 2)
        {
            item.blend = input.u8();
            if (omitted && !format && item.blend > 1 && blend_name(item.blend).empty())
                *omitted = true;
        }
        if (extra & 4)
            input.skip(1);
    }
    if (extra & 32)
        item.visible = input.u8() != 0;
    if (omitted && (extra & 64))
        *omitted = true;
    if (code == 94)
    {
        if (extra & 64)
            input.skip(4);
        if (flags & 128)
        {
            const auto start = input.position();
            input.skip(6); // Reserved UI16 and aggregate 32-bit clip event flags.
            while (input.u32())
                input.skip(input.u32());
            if (actions)
                *actions = payload.subspan(start, input.position() - start);
        }
        if (input.remaining())
        {
            const auto rawMetadata = input.take(input.remaining());
            item.metadata.assign(rawMetadata.begin(), rawMetadata.end());
        }
    }
    else if (actions && (flags & 128))
    {
        if (extra & 64)
            input.skip(4);
        *actions = input.take(input.remaining());
    }
    if (format && omitted) item.unsupported |= *omitted;
    else if (extra & (preview ? 66 : 67)) item.unsupported = true;
    display.layers[depth] = item;
}

void apply_display_tag(Display& display, const Movie& movie, std::size_t tag, unsigned frame, bool preview = false, bool capture = false)
{
    const auto code = movie.tags()[tag].code;
    switch (code)
    {
    case 4: case 26: case 70: case 94:
        place_object(display, code, movie.data(tag), frame, nullptr, nullptr, nullptr, preview, capture);
        break;
    case 5: case 28:
    {
        Reader input(movie.data(tag));
        if (code == 5)
            input.skip(2);
        display.layers.erase(input.u16());
        break;
    }
    case 9:
    {
        Reader input(movie.data(tag));
        display.background = {input.u8(), input.u8(), input.u8()};
        break;
    }
    default: break;
    }
}

Display display_at(const Movie& movie, std::optional<std::size_t> sprite, unsigned frame)
{
    Display display;
    unsigned current = 1;
    for (std::size_t i = sprite ? *sprite + 1 : 0; i < movie.tags().size(); i = movie.tags()[i].next_sibling)
    {
        const auto code = movie.tags()[i].code;
        if (code == 0 || (code == 1 && current++ == frame))
            break;
        apply_display_tag(display, movie, i, current, true);
    }
    return display;
}

struct ButtonRecord
{
    unsigned flags, depth;
    Instance item;
    ByteView tail; // Color transform, filter list and blend mode, preserved byte for byte.
    std::size_t depth_offset;
};

template<class Accept>
std::size_t button_records(const Movie& movie, std::size_t index, Accept accept, timeline::FormatEffect format = nullptr, bool preview = false)
{
    const bool version_two = movie.tags()[index].code == 34;
    Reader input(movie.data(index));
    input.skip(version_two ? 5 : 2);
    while (const auto flags = input.u8())
    {
        Instance item;
        item.id = input.u16();
        const auto depth_offset = input.position();
        const auto depth = input.u16();
        item.transform = position(read_matrix(input));
        item.placed = 1;
        const auto start = input.position();
        if (version_two)
        {
            item.color = read_color_transform(input, true);
            item.opacity = item.color.opacity();
            if (flags & 16)
            {
                const auto first = input.position();
                item.filters = read_filters(input, format || preview ? &item.unsupported : nullptr,
                    format, &item.filter_color, preview ? &item.shadows : nullptr);
                if (!format && !preview)
                {
                    const auto payload = movie.data(index);
                    item.filter_data = std::make_shared<Bytes>(payload.begin() + first, payload.begin() + input.position());
                }
            }
            if (flags & 32) item.blend = input.u8();
        }
        accept(ButtonRecord{flags, depth, std::move(item), movie.data(index).subspan(start, input.position() - start), depth_offset});
    }
    return input.position();
}

template<class Accept>
void read_button(const Movie& movie, std::size_t index, Accept accept, timeline::FormatEffect format = nullptr, bool preview = false)
{
    button_records(movie, index, [&](ButtonRecord record)
    {
        accept(record.flags, record.depth, std::move(record.item));
    }, format, preview);
}

struct Shape
{
    Bounds bounds;
    std::string definition;
    std::string paths;
};

struct HitGeometry
{
    struct Edge { double x1, y1, x2, y2, radius; };
    Bounds bounds;
    std::map<std::pair<unsigned, unsigned>, std::vector<Edge>> fills;
    std::vector<Edge> strokes;
    bool winding = false;
    bool rectangle = false;

    bool contains(double x, double y) const noexcept
    {
        if (!bounds.contains(x, y))
            return false;
        if (rectangle)
            return true;
        for (const auto& [style, edges] : fills)
        {
            int crossings = 0;
            for (const auto& e : edges)
                if ((e.y1 > y) != (e.y2 > y) && x < e.x1 + (y - e.y1) * (e.x2 - e.x1) / (e.y2 - e.y1))
                    crossings += e.y2 > e.y1 ? 1 : -1;
            if (winding ? crossings != 0 : crossings % 2 != 0)
                return true;
        }
        for (const auto& e : strokes)
        {
            const auto dx = e.x2 - e.x1, dy = e.y2 - e.y1;
            const auto length = dx * dx + dy * dy;
            const auto t = length ? std::clamp(((x - e.x1) * dx + (y - e.y1) * dy) / length, 0.0, 1.0) : 0.0;
            const auto px = x - e.x1 - dx * t, py = y - e.y1 - dy * t;
            if (px * px + py * py <= e.radius * e.radius)
                return true;
        }
        return false;
    }
};

struct HitPart
{
    std::shared_ptr<const HitGeometry> geometry;
    Position inverse;

    bool contains(double x, double y) const noexcept
    {
        return geometry->contains(inverse.a * x + inverse.c * y + inverse.x, inverse.b * x + inverse.d * y + inverse.y);
    }
};

struct HitButton
{
    std::uint64_t id;
    std::vector<HitPart> parts, masks;
};

constexpr auto root_instance = 14695981039346656037ull;
std::uint64_t child_instance(std::uint64_t parent, unsigned depth, unsigned character)
{
    const auto id = ((parent ^ depth) * 1099511628211ull ^ character) * 1099511628211ull;
    return id ? id : 1;
}
}

struct TimelinePreview::HitMap
{
    Bounds viewport;
    std::vector<HitButton> buttons;
};

std::uint64_t TimelinePreview::Interaction::button_at(double x, double y) const noexcept
{
    if (!hits || !(x >= 0 && x <= 1 && y >= 0 && y <= 1))
        return 0;
    const auto& bounds = hits->viewport;
    x = bounds.x1 + x * std::max(20.0, bounds.x2 - bounds.x1);
    y = bounds.y1 + y * std::max(20.0, bounds.y2 - bounds.y1);
    for (auto item = hits->buttons.rbegin(); item != hits->buttons.rend(); ++item)
    {
        const auto contains = [x, y](const HitPart& part) { return part.contains(x, y); };
        if (std::ranges::all_of(item->masks, contains) && std::ranges::any_of(item->parts, contains))
            return item->id;
    }
    return 0;
}

namespace
{
class Scene
{
public:
    explicit Scene(const Movie& movie, bool raw = false) : movie_(movie), raw_(raw) {}
    FramePreview render(unsigned frame, std::optional<std::size_t> sprite, Bounds* viewport = nullptr,
        std::vector<SpriteInstance>* editor_instances = nullptr, std::optional<unsigned> character = {},
        const TimelinePreview::Pose* pose = nullptr, TimelinePreview::HitMap* hits = nullptr,
        const Instance* placement = nullptr);
    bool nested_animation() const { return nested_animation_; }
    Bounds measure(unsigned frame, std::size_t sprite)
    {
        draw(frame, sprite);
        return bounds_;
    }
private:
    Display draw(unsigned frame, std::optional<std::size_t> sprite, std::optional<unsigned> character = {},
        const Instance* placement = nullptr);
    struct ShapeKey
    {
        std::size_t index;
        unsigned ratio;
        bool hit_area = false;
        auto operator<=>(const ShapeKey&) const = default;
    };
    const Shape* shape(ShapeKey key, bool definitions = true);
    const Display& sprite_frame(std::optional<std::size_t> index, unsigned frame);
    const std::array<Display, 4>& button_frames(std::size_t index);
    std::optional<HitPart> hit_part(ShapeKey key, const Position& world);
    void hit_layers(const Display& display, const Position& world, unsigned depth, std::vector<HitPart>& parts);
    void layers(const Display& display, unsigned frame, const Position& parent, unsigned depth,
        std::optional<std::size_t> timeline, std::uint64_t age, std::uint64_t path, bool held = false, bool hit_area = false);
    void add(std::string& output, std::string_view piece);
    void shadow(const timeline::Shadow& effect, const Position& world, std::size_t start);

    const Movie& movie_;
    std::map<ShapeKey, std::optional<Shape>> shapes_;
    std::map<ShapeKey, std::shared_ptr<const HitGeometry>> hit_shapes_;
    std::map<std::pair<std::size_t, unsigned>, Display> sprites_;
    std::map<std::size_t, std::array<Display, 4>> buttons_;
    std::set<ShapeKey> defined_;
    std::size_t shape_bytes_ = 0, hit_edges_ = 0, cached_layers_ = 0;
    Bounds bounds_;
    std::size_t effect_pixels_ = 0;
    bool editing_ = false;
    bool raw_ = false;
    const TimelinePreview::Pose* pose_ = nullptr;
    TimelinePreview::HitMap* hits_ = nullptr;
    std::vector<HitPart> hit_masks_;
    bool nested_animation_ = false;
    std::string definitions_, objects_;
    unsigned omissions_ = 0, visited_ = 0, hit_visited_ = 0, mask_ = 0;
};

void Scene::add(std::string& output, std::string_view piece)
{
    constexpr std::size_t max_svg_size = 16 * 1024 * 1024;
    if (piece.size() > max_svg_size - definitions_.size() - objects_.size())
        throw std::runtime_error("L’image SVG de cette scène dépasse 16 Mio.");
    output += piece;
}

const Shape* Scene::shape(ShapeKey key, bool definitions)
{
    const auto [index, ratio, hit_area] = key;
    auto [found, created] = shapes_.try_emplace(key);
    if (created)
    {
        try
        {
            const auto code = movie_.tags()[index].code;
            if (movie_.tags()[index].category == Category::images)
            {
                const auto bitmap = embedded_bitmap(movie_, index);
                const auto width = bitmap.width * 20.0, height = bitmap.height * 20.0;
                const auto id = std::format("image-tag-{}", index);
                const auto definition = std::format("<image id=\"{}\" width=\"{:g}\" height=\"{:g}\" "
                    "xlink:href=\"{}\"/>\n", id, width, height, bitmap.data_uri);
                found->second = Shape{{0, 0, width, height, true}, definition,
                    std::format("<use xlink:href=\"#{}\"/>\n", id)};
            }
            else
            {
                std::optional<Asset> asset;
                Bounds bounds;
                if (code == 46 || code == 84 || (hit_area && is_editable_shape(code)))
                {
                    auto drawing = is_editable_shape(code) ? read_shape_drawing(code, movie_.data(index)) :
                        read_morph_drawing(code, movie_.data(index), ratio);
                    if (hit_area)
                    {
                        // Hit testing uses geometry, even for fully transparent artwork.
                        ShapePaint paint;
                        paint.color = {255, 139, 61, 255};
                        for (auto& fill : drawing.fills) fill = paint;
                        for (auto& stroke : drawing.strokes) stroke.paint = paint;
                    }
                    drawing.character = (drawing.character << 16) | ratio;
                    const auto& b = drawing.bounds;
                    bounds = {double(b[0]), double(b[2]), double(b[1]), double(b[3]), true};
                    asset = export_shape_drawing(drawing, &movie_);
                }
                else
                    asset = code == 11 || code == 33 ? std::optional{text_svg(movie_, index)} :
                        code == 37 ? std::optional{edit_text_svg(movie_, index)} : extract(movie_, index);
                if (!asset || asset->extension != L".svg")
                    return nullptr;
                if (!bounds.valid)
                {
                    Reader input(movie_.data(index));
                    input.skip(2);
                    BitReader bits(input);
                    const auto width = bits.unsigned_bits(5);
                    const double x1 = bits.signed_bits(width), x2 = bits.signed_bits(width);
                    const double y1 = bits.signed_bits(width), y2 = bits.signed_bits(width);
                    bounds = {x1, y1, x2, y2, true};
                }
                std::string_view svg(reinterpret_cast<const char*>(asset->bytes.data()), asset->bytes.size());
                svg = svg.substr(svg.find('>') + 1);
                svg = svg.substr(0, svg.rfind("</svg>"));
                std::string definition;
                if (const auto end = svg.find("</defs>"); end != std::string_view::npos)
                {
                    const auto start = svg.find("<defs>") + 6;
                    definition = svg.substr(start, end - start);
                    svg.remove_prefix(end + 7);
                }
                found->second = Shape{bounds, std::move(definition), std::string(svg)};
            }
            if (hit_area && found->second && !is_editable_shape(code) && code != 46 && code != 84)
            {
                // Bitmap and text hit tests use their local bounds.
                const auto& b = found->second->bounds;
                found->second->definition.clear();
                found->second->paths = std::format("<rect x=\"{:g}\" y=\"{:g}\" width=\"{:g}\" height=\"{:g}\" fill=\"#FF8B3D\"/>",
                    b.x1, b.y1, b.x2 - b.x1, b.y2 - b.y1);
            }
            if (const auto& item = found->second)
                shape_bytes_ += item->definition.size() + item->paths.size();
        }
        catch (const std::runtime_error&)
        {
            // An unsupported definition does not prevent the other layers from rendering.
            found->second.reset();
        }
    }
    if (const auto& item = found->second; definitions && item && !item->definition.empty() && defined_.insert(key).second)
        add(definitions_, item->definition);
    return found->second ? &*found->second : nullptr;
}

const Display& Scene::sprite_frame(std::optional<std::size_t> index, unsigned frame)
{
    auto [child, created] = sprites_.try_emplace({index.value_or(SIZE_MAX), frame});
    if (created)
    {
        child->second = display_at(movie_, index, frame);
        cached_layers_ += child->second.layers.size();
    }
    return child->second;
}

const std::array<Display, 4>& Scene::button_frames(std::size_t index)
{
    auto [states, created] = buttons_.try_emplace(index);
    if (created)
    {
        try
        {
            read_button(movie_, index, [&](unsigned flags, unsigned depth, const Instance& part)
            {
                for (unsigned state = 0; state < states->second.size(); ++state)
                    if (flags & (1u << state)) states->second[state].layers.insert_or_assign(depth, part);
            }, nullptr, true);
        }
        catch (const std::runtime_error&)
        {
            states->second = {};
            ++omissions_;
        }
        for (const auto& state : states->second)
            cached_layers_ += state.layers.size();
    }
    return states->second;
}

std::optional<HitPart> Scene::hit_part(ShapeKey key, const Position& world)
{
    const auto det = world.a * world.d - world.b * world.c;
    if (std::abs(det) < 1e-12)
        return {};
    auto [entry, created] = hit_shapes_.try_emplace(key);
    if (created)
    {
        const auto index = key.index;
        const auto ratio = key.ratio;
        const auto code = movie_.tags()[index].code;
        if (const auto outline = shape(key, false))
        {
            auto area = std::make_shared<HitGeometry>();
            area->bounds = outline->bounds;
            area->rectangle = !is_editable_shape(code) && code != 46 && code != 84;
            if (!area->rectangle)
            {
                try
                {
                    const auto drawing = is_editable_shape(code) ? read_shape_drawing(code, movie_.data(index)) :
                        read_morph_drawing(code, movie_.data(index), ratio);
                    area->winding = (drawing.flags & 4) != 0;
                    for (const auto& edge : drawing.edges)
                    {
                        if (!edge.fill0 && !edge.fill1 && !edge.stroke)
                            continue;
                        double x = edge.from.x, y = edge.from.y;
                        if (hit_edges_ >= 240'000)
                        {
                            area->rectangle = true;
                            area->fills.clear();
                            area->strokes.clear();
                            break;
                        }
                        const auto pieces = edge.control ? 8u : 1u;
                        for (unsigned i = 1; i <= pieces; ++i)
                        {
                            const auto t = double(i) / pieces, n = 1 - t;
                            const auto end_x = edge.control ? n*n*edge.from.x + 2*n*t*edge.control->x + t*t*edge.to.x : edge.to.x;
                            const auto end_y = edge.control ? n*n*edge.from.y + 2*n*t*edge.control->y + t*t*edge.to.y : edge.to.y;
                            if (edge.fill1)
                                area->fills[{edge.layer, edge.fill1}].push_back({x, y, end_x, end_y, 0});
                            if (edge.fill0)
                                area->fills[{edge.layer, edge.fill0}].push_back({end_x, end_y, x, y, 0});
                            if (edge.stroke && edge.stroke < drawing.strokes.size())
                                area->strokes.push_back({x, y, end_x, end_y, std::max(10.0, drawing.strokes[edge.stroke].width / 2.0)});
                            hit_edges_ += 1;
                            x = end_x;
                            y = end_y;
                        }
                    }
                }
                catch (const std::runtime_error&) { area->rectangle = true; }
            }
            entry->second = std::move(area);
        }
    }
    if (!entry->second)
        return {};
    Position inverse{world.d / det, -world.b / det, -world.c / det, world.a / det};
    inverse.x = -(inverse.a * world.x + inverse.c * world.y);
    inverse.y = -(inverse.b * world.x + inverse.d * world.y);
    return HitPart{entry->second, inverse};
}

void Scene::hit_layers(const Display& display, const Position& parent, unsigned depth, std::vector<HitPart>& parts)
{
    if (depth > 24)
        return;
    for (const auto& [at, item] : display.layers)
    {
        if (++hit_visited_ > 12'000)
            return;
        const auto tag = movie_.character(item.id);
        if (!tag || !item.visible || item.clip_end > at)
            continue;
        const auto world = parent * item.transform;
        const auto code = movie_.tags()[*tag].code;
        if (code == 39)
            hit_layers(sprite_frame(*tag, 1), world, depth + 1, parts);
        else if (is_button_tag(code))
            hit_layers(button_frames(*tag)[0], world, depth + 1, parts);
        else if (auto part = hit_part({*tag, item.ratio}, world))
            parts.push_back(std::move(*part));
    }
}

void Scene::shadow(const timeline::Shadow& effect, const Position& world, std::size_t start)
{
    const auto det = world.a * world.d - world.b * world.c;
    if (!bounds_.valid || std::abs(det) < 1e-10 || start == objects_.size()) return;
    Position inverse{world.d / det, -world.b / det, -world.c / det, world.a / det};
    inverse.x = -(inverse.a * world.x + inverse.c * world.y);
    inverse.y = -(inverse.b * world.x + inverse.d * world.y);
    Bounds area;
    area.add(bounds_, inverse);
    const auto passes = std::clamp(effect.flags & 31u, 1u, 15u);
    const auto px = std::ceil(effect.blur_x * passes / 2 + std::abs(effect.dx)) + 1;
    const auto py = std::ceil(effect.blur_y * passes / 2 + std::abs(effect.dy)) + 1;
    const auto x = std::floor(area.x1 / 20) - px, y = std::floor(area.y1 / 20) - py;
    const auto w = std::ceil(area.x2 / 20) + px - x, h = std::ceil(area.y2 / 20) + py - y;
    const auto scale = w * h < 65536 ? 2. : 1.;
    const auto pixels = w * h * scale * scale;
    if (w <= 0 || h <= 0 || w * scale > 4096 || h * scale > 4096 ||
        pixels > 1'500'000 || effect_pixels_ + pixels * passes > 12'000'000)
    {
        ++omissions_;
        return;
    }
    effect_pixels_ += static_cast<std::size_t>(pixels * passes);
    const auto svg = std::format(R"(<svg xmlns="http://www.w3.org/2000/svg" xmlns:xlink="http://www.w3.org/1999/xlink" width="{:g}" height="{:g}" viewBox="{:g} {:g} {:g} {:g}"><defs>{}</defs>{}</svg>)",
        w, h, x * 20, y * 20, w * 20, h * 20, definitions_, std::string_view(objects_).substr(start));
    auto bitmap = timeline::shadow_png({L".svg", Bytes(svg.begin(), svg.end())}, effect, scale);
    auto image = std::format(R"(<image x="{:g}" y="{:g}" width="{:g}" height="{:g}" xlink:href="data:image/png;base64,{}"/>)",
        x * 20, y * 20, w * 20, h * 20, encode_base64(bitmap.bytes));
    if (definitions_.size() + objects_.size() + image.size() > 16 * 1024 * 1024)
    {
        ++omissions_;
        return;
    }
    if (!(effect.flags & 32) || (effect.flags & 64)) objects_.resize(start);
    objects_.insert((effect.flags & 128) ? objects_.size() : start, image);
    if (!(effect.flags & 128))
        bounds_.add({x * 20, y * 20, (x + w) * 20, (y + h) * 20, true}, world);
}

void Scene::layers(const Display& display, unsigned frame, const Position& parent, unsigned depth,
    std::optional<std::size_t> timeline, std::uint64_t age, std::uint64_t path, bool held, bool hit_area)
{
    if (depth > 24)
    {
        ++omissions_;
        return;
    }
    struct Clip { unsigned end, id; std::optional<HitPart> mask; };
    std::vector<Clip> clips;
    for (const auto& [at, item] : display.layers)
    {
        if (!item.visible)
            continue;
        if (++visited_ > 12'000)
            throw std::runtime_error("Trop d’instances dans cette image.");
        std::erase_if(clips, [at](const Clip& clip) { return clip.end < at; });
        const auto index = movie_.character(item.id);
        if (!index || (!hit_area && item.opacity == 0 && !(raw_ && depth == 0)))
            continue;
        const auto code = movie_.tags()[*index].code;
        const auto morph = code == 46 || code == 84;
        const auto key = ShapeKey{*index, morph ? item.ratio : 0u, hit_area};
        const auto vector = is_editable_shape(code) || code == 11 || code == 33 || code == 37 ||
            morph ||
            movie_.tags()[*index].category == Category::images;
        const auto outline = vector ? shape(key) : nullptr;
        const auto world = parent * item.transform;
        // The editor composites its top-level masks after applying pending
        // moves and placements. Nested timelines still use their SWF masks.
        if (item.clip_end > at && !(editing_ && depth == 0))
        {
            if (outline)
            {
                const auto id = ++mask_;
                // Direct2D ignores groups nested inside clipPath.
                add(definitions_, std::format("<clipPath id=\"mask-{}\" transform=\"{}\">", id, transform(item.transform)));
                add(definitions_, outline->paths);
                add(definitions_, "</clipPath>\n");
                clips.push_back({item.clip_end, id, hits_ ? hit_part(key, world) : std::nullopt});
            }
            else
                ++omissions_;
            continue;
        }
        const auto button = is_button_tag(code);
        if (!outline && code != 39 && !button)
        {
            ++omissions_;
            continue;
        }
        // The WebView applies the editable top-level stack to this unfiltered artwork.
        const bool raw = raw_ && depth == 0;
        if (item.unsupported && !raw)
            ++omissions_;
        for (const auto& clip : clips)
            add(objects_, std::format("<g clip-path=\"url(#mask-{})\">", clip.id));
        if (editing_ && depth == 0)
            add(objects_, std::format("<g data-depth=\"{}\">", at));
        add(objects_, std::format("<g transform=\"{}\" opacity=\"{:g}\">\n", transform(item.transform), (hit_area || raw) ? 1.0 : item.opacity));
        const auto start = objects_.size();
        const auto previous = bounds_;
        const bool filtered = !raw && !hit_area && !item.shadows.empty();
        if (filtered) bounds_ = {};
        if (outline)
        {
            bounds_.add(outline->bounds, world);
            add(objects_, outline->paths);
        }
        else
        {
            const auto prior_masks = hit_masks_.size();
            if (hits_)
                for (const auto& clip : clips)
                    if (clip.mask) hit_masks_.push_back(*clip.mask);
            const auto instance = child_instance(path, at, item.id);
            auto local_age = std::uint64_t(frame - item.placed);
            if (held)
                local_age = age;
            else if (pose_ && local_age != age && item.placed == 1)
            {
                // An instance that survives the surrounding timeline's loop keeps its own playhead.
                const auto& last = sprite_frame(timeline, std::max(1u, flash::frame_count(movie_, timeline)));
                if (const auto existing = last.layers.find(at); existing != last.layers.end() &&
                    existing->second.id == item.id && existing->second.placed == 1)
                    local_age = age;
            }
            if (button)
            {
                const auto& states = button_frames(*index);
                unsigned state = 0;
                if (pose_ && !depth && held && pose_->button_state && pose_->button_state <= states.size())
                    state = pose_->button_state - 1;
                else if (pose_ && pose_->button == instance)
                {
                    state = pose_->pressed ? 2 : 1;
                    if (states[state].layers.empty())
                        state = state == 2 && !states[1].layers.empty() ? 1 : 0;
                    if (state)
                        local_age = std::min(local_age, pose_->tick - std::min(pose_->tick, pose_->button_since));
                }
                if (hits_)
                {
                    HitButton hit{instance, {}, hit_masks_};
                    const auto& area = states[3].layers.empty() ? states[0] : states[3];
                    hit_layers(area, world, depth + 1, hit.parts);
                    if (!hit.parts.empty())
                        hits_->buttons.push_back(std::move(hit));
                }
                const bool overlay = state == 3 && hits_;
                if (overlay)
                {
                    layers(states[0], 1, world, depth + 1, {}, local_age, instance, true);
                    add(objects_, "<g opacity=\"0.52\">");
                }
                layers(states[state], 1, world, depth + 1, {}, local_age, instance, true, hit_area || state == 3);
                if (overlay) add(objects_, "</g>");
            }
            else
            {
                const auto count = std::max(1u, flash::frame_count(movie_, *index));
                nested_animation_ |= !hit_area && count > 1;
                const auto local = hit_area ? 1u : static_cast<unsigned>(local_age % count) + 1;
                layers(sprite_frame(*index, local), local, world, depth + 1, *index, local_age, instance, false, hit_area);
            }
            hit_masks_.resize(prior_masks);
        }
        if (filtered)
        {
            for (const auto& effect : item.shadows)
                try { shadow(effect, world, start); }
                catch (const std::runtime_error&) { ++omissions_; }
            if (previous.valid) bounds_.add(previous, {});
        }
        add(objects_, editing_ && depth == 0 ? "</g></g>\n" : "</g>\n");
        for (std::size_t i = 0; i < clips.size(); ++i)
            add(objects_, "</g>");
    }
}

Display Scene::draw(unsigned frame, std::optional<std::size_t> sprite, std::optional<unsigned> character,
    const Instance* placement)
{
    const bool state = editing_ && sprite && is_button_tag(movie_.tags().at(*sprite).code);
    if (!frame || frame > (character ? 1u : timeline::edit_count(movie_, sprite)))
        throw std::runtime_error("Numéro d’image hors limites.");
    if (shape_bytes_ > 24 * 1024 * 1024 || shapes_.size() > 512)
    {
        shapes_.clear();
        shape_bytes_ = 0;
    }
    if (hit_edges_ >= 240'000 || hit_shapes_.size() > 256)
    {
        hit_shapes_.clear();
        hit_edges_ = 0;
    }
    if (cached_layers_ > 32'000 || sprites_.size() + buttons_.size() > 256)
    {
        sprites_.clear();
        buttons_.clear();
        cached_layers_ = 0;
    }
    defined_.clear();
    definitions_.clear();
    objects_.clear();
    bounds_ = {};
    omissions_ = visited_ = hit_visited_ = mask_ = 0;
    effect_pixels_ = 0;
    nested_animation_ = false;
    hit_masks_.clear();
    Display display;
    if (character)
    {
        auto item = placement ? *placement : Instance{};
        // The editor applies the destination matrix to the isolated symbol.
        item.transform = {};
        item.clip_end = 0;
        item.id = *character;
        item.placed = 1;
        display.layers.emplace(1, std::move(item));
    }
    else if (state) display = button_frames(*sprite)[frame - 1];
    else display = sprite_frame(sprite, frame);
    layers(display, frame, {}, 0, sprite, state ? 0 : pose_ ? pose_->tick : frame - 1, root_instance,
        character.has_value() || state, state && frame == 4);
    if (!sprite && !character)
    {
        const auto& h = movie_.header();
        bounds_ = {static_cast<double>(h.left), static_cast<double>(h.top),
            static_cast<double>(h.right), static_cast<double>(h.bottom), true};
    }
    return display;
}

FramePreview Scene::render(unsigned frame, std::optional<std::size_t> sprite, Bounds* viewport,
    std::vector<SpriteInstance>* editor_instances, std::optional<unsigned> character, const TimelinePreview::Pose* pose,
    TimelinePreview::HitMap* hits, const Instance* placement)
{
    editing_ = editor_instances != nullptr;
    pose_ = pose;
    hits_ = hits;
    const auto display = draw(frame, sprite, character, placement);
    if (editor_instances)
    {
        editor_instances->reserve(display.layers.size());
        for (const auto& [depth, item] : display.layers)
        {
            const auto& p = item.transform;
            editor_instances->push_back({depth, item.id, item.name, static_cast<std::int32_t>(p.x),
                static_cast<std::int32_t>(p.y), item.clip_end > depth, item.visible, {p.a, p.b, p.c, p.d}, item.clip_end,
                frame >= item.placed ? frame - item.placed : 0u});
        }
        if (!bounds_.valid)
        {
            bounds_.add(-200, -200);
            bounds_.add(200, 200);
        }
    }
    bool viewport_changed = false;
    if ((sprite || character) && viewport)
    {
        const auto previous = *viewport;
        if (bounds_.valid)
        {
            viewport->add(bounds_.x1, bounds_.y1);
            viewport->add(bounds_.x2, bounds_.y2);
        }
        viewport_changed = *viewport != previous;
        bounds_ = *viewport;
    }
    const auto width = std::max(20.0, bounds_.x2 - bounds_.x1), height = std::max(20.0, bounds_.y2 - bounds_.y1);
    if (hits)
        hits->viewport = bounds_;
    const auto scale = std::min({1.0, 4096.0 * 20 / width, 4096.0 * 20 / height});
    auto svg = std::format("<svg xmlns=\"http://www.w3.org/2000/svg\" xmlns:xlink=\"http://www.w3.org/1999/xlink\" "
        "width=\"{:g}\" height=\"{:g}\" "
        "viewBox=\"{:g} {:g} {:g} {:g}\">\n", width * scale / 20, height * scale / 20,
        bounds_.x1, bounds_.y1, width, height);
    if (!definitions_.empty())
        svg += "<defs>\n" + definitions_ + "</defs>\n";
    if (!sprite && display.background)
    {
        const auto color = *display.background;
        svg += std::format("<rect x=\"{:g}\" y=\"{:g}\" width=\"{:g}\" height=\"{:g}\" fill=\"#{:02X}{:02X}{:02X}\"/>\n",
            bounds_.x1, bounds_.y1, width, height, color[0], color[1], color[2]);
    }
    svg += objects_;
    svg += "</svg>\n";
    return {{L".svg", Bytes(svg.begin(), svg.end())}, omissions_, viewport_changed};
}
}

ByteView script::placement_actions(unsigned code, ByteView payload)
{
    if ((code != 26 && code != 70 && code != 94) || payload.empty() || !(payload.front() & 128))
        return {};
    Display display;
    ByteView actions;
    bool ignored = false;
    place_object(display, code, payload, 0, &ignored, &actions);
    return actions;
}

struct TimelinePreview::State
{
    State(std::shared_ptr<const Movie> movie, std::optional<std::size_t> target)
        : movie(std::move(movie)), scene(*this->movie), sprite(target)
    {
        if (target && is_button_tag(this->movie->tags().at(*target).code))
        {
            button = this->movie->tags()[*target].character_id;
            sprite.reset();
        }
    }

    std::shared_ptr<const Movie> movie;
    Scene scene;
    std::optional<std::size_t> sprite;
    std::optional<unsigned> button;
    Bounds viewport;
    bool primed = false;
};

TimelinePreview::TimelinePreview(std::shared_ptr<const Movie> movie, std::optional<std::size_t> target)
    : state_(std::make_unique<State>(std::move(movie), target)) {}

TimelinePreview::~TimelinePreview() = default;

TimelinePreview::Frame TimelinePreview::render(Pose pose)
{
    auto& state = *state_;
    if (!std::exchange(state.primed, true))
    {
        if (state.button)
        {
            Pose sample;
            for (unsigned i = 1; i <= 3; ++i)
            {
                sample.button_state = i;
                state.scene.render(1, {}, &state.viewport, nullptr, state.button, &sample);
            }
        }
        else if (state.sprite)
        {
            const auto count = frame_count(*state.movie, state.sprite);
            if (count > 1 && count <= 256)
            {
                const std::set samples{1u, (count + 1) / 2, count};
                for (const auto sample : samples)
                    if (sample != pose.frame)
                        try { state.scene.render(sample, state.sprite, &state.viewport); }
                        catch (const std::runtime_error&) {}
            }
        }
    }
    auto hits = std::make_shared<HitMap>();
    // A hit region may be considerably larger than the visible artwork.
    // Inspecting it must not permanently shrink the live preview.
    auto hit_viewport = state.viewport;
    auto picture = state.scene.render(pose.frame, state.sprite, pose.button_state == 4 ? &hit_viewport : &state.viewport,
        nullptr, state.button, &pose, hits.get());
    const auto& bounds = hits->viewport;
    const auto aspect = std::max(20.0, bounds.x2 - bounds.x1) / std::max(20.0, bounds.y2 - bounds.y1);
    return {std::move(picture), {std::move(hits), state.scene.nested_animation(), aspect}};
}

void timeline::visit_placements(const Movie& movie, std::optional<std::size_t> symbol, const PlacementVisitor& visit,
    FormatEffect format)
{
    if (symbol && is_button_tag(movie.tags().at(*symbol).code))
    {
        std::array<Display, 4> states;
        std::set<unsigned> depths;
        read_button(movie, *symbol, [&](unsigned flags, unsigned depth, const Instance& item)
        {
            depths.insert(depth);
            for (unsigned i = 0; i < states.size(); ++i)
                if (flags & (1u << i))
                    states[i].layers[depth] = item;
        }, format);
        for (auto depth : depths)
            for (unsigned i = 0; i < states.size(); ++i)
                visit(i, depth, states[i].layers[depth]);
        return;
    }

    Display display;
    unsigned frame = 0;
    const auto end = symbol ? movie.tags()[*symbol].next_sibling : movie.tags().size();
    for (std::size_t i = symbol ? *symbol + 1 : 0; i < end; i = movie.tags()[i].next_sibling)
    {
        const auto code = movie.tags()[i].code;
        if (!code) break;
        if (code == 1) { ++frame; continue; }
        if (code != 4 && code != 26 && code != 70 && code != 94 && code != 5 && code != 28) continue;
        Reader input(movie.data(i));
        input.skip(code == 28 ? 0 : code == 26 ? 1 : 2);
        const auto depth = input.u16();
        if (code == 5 || code == 28)
        {
            display.layers.erase(depth);
            visit(frame, depth, {});
        }
        else
        {
            bool omitted = false;
            place_object(display, code, movie.data(i), frame, &omitted, nullptr, format, false, !format);
            if (const auto it = display.layers.find(depth); it != display.layers.end())
                visit(frame, depth, it->second);
        }
    }
}

bool is_button_tag(unsigned code) noexcept { return code == 7 || code == 34; }

unsigned timeline::edit_count(const Movie& movie, std::optional<std::size_t> symbol)
{
    return symbol && is_button_tag(movie.tags().at(*symbol).code) ? 4u : std::max(1u, frame_count(movie, symbol));
}

std::vector<timeline::Track> timeline::tracks(const Movie& movie, std::optional<std::size_t> symbol)
{
    std::map<unsigned, std::vector<Key>, std::greater<>> layers;
    const bool button = symbol && is_button_tag(movie.tags().at(*symbol).code);
    const auto count = button ? 4u : std::max(1u, frame_count(movie, symbol));
    visit_placements(movie, symbol, [&](unsigned frame, unsigned depth, const Instance& item)
    {
        if (frame >= count) return;
        auto& keys = layers[depth];
        // Place, update and remove can all occur before the same ShowFrame.
        if (!keys.empty() && keys.back().frame == frame + 1) keys.pop_back();
        if (button || item.id || (!keys.empty() && keys.back().id))
            keys.push_back({frame + 1, item.id, item.name.substr(0, 256), item.clip_end > depth, !item.visible,
                item.transform, item.clip_end, item.ratio, item.color, item.blend, item.filter_data});
    }, nullptr);

    std::vector<Track> result;
    if (!button)
    {
        Track labels{Track::Kind::labels, 0, {}}, sounds{Track::Kind::sound, 0, {}}, actions{Track::Kind::actions, 0, {}};
        const auto& tags = movie.tags();
        const auto end = symbol ? tags[*symbol].next_sibling : tags.size();
        unsigned frame = 1;
        for (auto i = symbol ? *symbol + 1 : 0; i < end && frame <= count; i = tags[i].next_sibling)
        {
            const auto& tag = tags[i];
            if (!tag.code) break;
            if (tag.code == 1) { ++frame; continue; }
            auto* track = tag.code == 43 ? &labels : tag.code == 12 ? &actions :
                tag.code == 15 || tag.code == 19 || tag.code == 89 ? &sounds : nullptr;
            if (!track) continue;
            if (track->keys.empty() || track->keys.back().frame != frame)
                track->keys.push_back({frame, 0, {}});
            auto& text = track->keys.back().name;
            if (text.size() >= 256) continue;
            if (!text.empty()) text += ", ";
            text += tag.name.empty() ? std::string(tag_name(tag.code)) : tag.name.substr(0, 256);
            if (tag.code == 15 && tag.size >= 2)
                text += std::format(" #{}", Reader(movie.data(i)).u16());
        }
        for (auto track : {&labels, &sounds, &actions})
            if (!track->keys.empty()) result.push_back(std::move(*track));
    }
    for (auto& [depth, keys] : layers)
        if (!keys.empty()) result.push_back({Track::Kind::layer, depth, std::move(keys)});
    return result;
}

unsigned frame_count(const Movie& movie, std::optional<std::size_t> sprite)
{
    if (!sprite)
        return movie.header().frame_count;
    if (movie.tags().at(*sprite).code != 39)
        throw std::runtime_error("Le tag sélectionné n’est pas un sprite.");
    return Reader(movie.data(*sprite).subspan(2)).u16();
}

namespace
{
std::size_t frame_marker(const Movie& movie, std::optional<std::size_t> sprite, unsigned frame)
{
    (void)frame_count(movie, sprite);
    const auto limit = sprite ? movie.tags()[*sprite].next_sibling : movie.tags().size();
    if (frame)
        for (auto i = sprite ? *sprite + 1 : 0; i < limit; i = movie.tags()[i].next_sibling)
        {
            if (movie.tags()[i].code == 0)
                break;
            if (movie.tags()[i].code == 1 && --frame == 0)
                return i;
        }
    throw std::runtime_error("Image introuvable dans la timeline.");
}

void check_name(const Movie& movie, std::string_view name)
{
    if (name.size() > 4096 || name.find('\0') != std::string_view::npos ||
        (movie.header().version < 6 && std::ranges::any_of(name, [](unsigned char ch) { return ch >= 128; })))
        throw std::runtime_error("Nom d’instance invalide pour cette version du SWF.");
}

bool reaches_sprite(const Movie& movie, std::size_t start, std::size_t target)
{
    std::vector<std::size_t> queue{start};
    std::set<std::size_t> visited;
    while (!queue.empty())
    {
        const auto current = queue.back();
        queue.pop_back();
        if (current == target)
            return true;
        const auto code = movie.tags()[current].code;
        if (!visited.insert(current).second || (code != 39 && code != 7 && code != 34))
            continue;
        const auto follow = [&](unsigned id)
        {
            if (const auto next = movie.character(id))
                queue.push_back(*next);
        };
        if (code != 39)
        {
            read_button(movie, current, [&](unsigned, unsigned, const Instance& part) { follow(part.id); });
            continue;
        }
        for (auto i = current + 1; i < movie.tags()[current].next_sibling; i = movie.tags()[i].next_sibling)
        {
            const auto placement = movie.tags()[i].code;
            Reader input(movie.data(i));
            if (placement == 4)
                follow(input.u16());
            else if (placement == 26 || placement == 70 || placement == 94)
            {
                const auto flags = input.u8();
                const auto extra = placement == 26 ? 0u : input.u8();
                if (!(flags & 2))
                    continue;
                input.skip(2);
                if (extra & 8) input.cstring();
                follow(input.u16());
            }
        }
    }
    return false;
}

// Only dictionary declarations and the metadata tied to them move. Frame
// actions, video frames and streaming audio stay at their authored positions.
struct TimelineLibrary
{
    TimelineLibrary(const Movie& input, std::size_t anchor) : movie(input), before(anchor)
    {
        const auto& tags = movie.tags();
        for (auto index = before; index < tags.size(); index = tags[index].next_sibling)
        {
            switch (tags[index].code)
            {
            case 8: if (!jpeg_tables) jpeg_tables = index; break;
            case 13: case 17: case 23: case 40: case 62: case 73: case 74: case 78: case 88:
                if (tags[index].size >= 2)
                    related.emplace(Reader(movie.data(index)).u16(), index);
                break;
            default: break;
            }
        }
    }

    const Movie& movie;
    std::size_t before;
    std::vector<std::size_t> order;
    std::set<std::size_t> visiting, moved;
    std::multimap<unsigned, std::size_t> related;
    std::optional<std::size_t> jpeg_tables;

    void reference(unsigned id)
    {
        if (const auto tag = movie.character(id))
            visit(*tag);
    }

    void visit(std::size_t index)
    {
        if (index < before || moved.contains(index))
            return;
        if (movie.tags()[index].parent || index == before || visiting.size() >= 128 || !visiting.insert(index).second)
            throw std::runtime_error("Impossible d’ordonner les dépendances de la timeline.");
        const auto code = movie.tags()[index].code;
        Reader input(movie.data(index));
        if (is_editable_shape(code) || code == 46 || code == 84)
        {
            const auto drawing = is_editable_shape(code) ? read_shape_drawing(code, movie.data(index)) :
                read_morph_drawing(code, movie.data(index), 0);
            for (const auto& fill : drawing.fills) if (fill.bitmap) reference(fill.bitmap);
            for (const auto& stroke : drawing.strokes) if (stroke.paint.bitmap) reference(stroke.paint.bitmap);
        }
        else if (code == 11 || code == 33 || code == 37)
        {
            input.skip(2);
            skip_rect(input);
            if (code == 37)
            {
                if (input.u8() & 1)
                {
                    input.skip(1);
                    reference(input.u16());
                }
            }
            else
            {
                read_matrix(input);
                const auto glyph = input.u8(), advance = input.u8();
                while (const auto flags = input.u8())
                {
                    if (!(flags & 128))
                        throw std::runtime_error("Enregistrement de texte SWF invalide.");
                    if (flags & 8) reference(input.u16());
                    if (flags & 4) input.skip(code == 33 ? 4 : 3);
                    if (flags & 1) input.skip(2);
                    if (flags & 2) input.skip(2);
                    if (flags & 8) input.skip(2);
                    input.skip((input.u8() * (glyph + advance) + 7) / 8);
                }
            }
        }
        else if (code == 39)
        {
            const auto& tags = movie.tags();
            for (auto child = index + 1; child < tags[index].next_sibling; child = tags[child].next_sibling)
            {
                Reader data(movie.data(child));
                const auto control = tags[child].code;
                if (control == 4 || control == 5 || control == 15 || control == 61)
                    reference(data.u16());
                else if (control == 26 || control == 70 || control == 94)
                {
                    const auto flags = data.u8();
                    const auto extra = control == 26 ? 0u : data.u8();
                    data.skip(2);
                    if (extra & 8) data.cstring();
                    if (flags & 2) reference(data.u16());
                }
            }
        }
        else if (code == 7 || code == 34)
            read_button(movie, index, [&](unsigned, unsigned, const Instance& part) { reference(part.id); });
        else if (code == 6 && jpeg_tables)
            visit(*jpeg_tables);

        const auto id = movie.tags()[index].character_id.value_or(0);
        const auto [first, last] = related.equal_range(id);
        for (auto found = first; found != last; ++found)
        {
            if (movie.tags()[found->second].code != 17)
                continue;
            Reader sounds(movie.data(found->second));
            sounds.skip(2);
            for (unsigned transition = 0; transition < 4; ++transition)
            {
                const auto sound = sounds.u16();
                if (!sound) continue;
                reference(sound);
                const auto flags = sounds.u8();
                if (flags & 1) sounds.skip(4);
                if (flags & 2) sounds.skip(4);
                if (flags & 4) sounds.skip(2);
                if (flags & 8) sounds.skip(sounds.u8() * 8);
            }
        }
        order.push_back(index);
        for (auto found = first; found != last; ++found)
            if (moved.insert(found->second).second) order.push_back(found->second);
        visiting.erase(index);
        moved.insert(index);
    }

    Movie rewrite(std::vector<std::size_t>& positions) const
    {
        const auto& tags = movie.tags();
        const auto source = movie.uncompressed();
        Bytes records;
        records.reserve(source.size() - tags.front().header_offset);
        std::size_t current = 0;
        const auto write = [&](std::size_t index)
        {
            const auto& tag = tags[index];
            append(records, source.subspan(tag.header_offset, tag.offset + tag.size - tag.header_offset));
            for (auto i = index; i < tag.next_sibling; ++i)
                positions[i] = current++;
        };
        for (std::size_t i = 0; i < tags.size(); i = tags[i].next_sibling)
        {
            if (i == before)
                for (const auto tag : order) write(tag);
            if (!moved.contains(i)) write(i);
        }
        const auto& last = tags.back();
        append(records, source.subspan(last.offset + last.size));
        return movie.replace_root_records(records);
    }
};

void validate_actions(ByteView code, unsigned depth = 0)
{
    if (depth >= 32)
        throw std::runtime_error("Trop de blocs AVM1 imbriqués.");
    const auto actions = script::avm1_actions(code);
    if (!depth && (actions.empty() || actions.front().code == 0 || actions.back().code != 0 || actions.back().next != code.size()))
        throw std::runtime_error("Le script importé doit être un bloc AVM1 complet terminé par End.");
    for (const auto& action : actions)
    {
        if (!action.nested.empty())
            validate_actions(action.nested, depth + 1);
        if (action.handler)
        {
            if (action.handler->caught) validate_actions(*action.handler->caught, depth + 1);
            if (action.handler->cleanup) validate_actions(*action.handler->cleanup, depth + 1);
        }
    }
}
}

static ResourceEdit append_frames(const Movie& movie, std::optional<std::size_t> sprite, unsigned count,
    bool blank, std::string_view label, const std::map<unsigned, unsigned>& hold)
{
    (void)frame_count(movie, sprite);
    check_name(movie, label);
    if (!label.empty() && movie.header().version < 3)
        throw std::runtime_error("Les étiquettes d’image nécessitent un SWF de version 3 ou supérieure.");
    const auto& tags = movie.tags();
    const auto limit = sprite ? tags[*sprite].next_sibling : tags.size();
    unsigned existing = 0;
    Display display;
    auto before = sprite ? *sprite + 1 : 0;
    for (; before < limit && tags[before].code != 0; before = tags[before].next_sibling)
    {
        existing += tags[before].code == 1;
        if (!label.empty() && tags[before].code == 43 && tags[before].name == label)
            throw std::runtime_error("Cette étiquette d’image existe déjà.");
        if (blank)
            apply_display_tag(display, movie, before, existing + 1);
    }
    if (before >= limit || !count || existing + static_cast<std::uint64_t>(count) > UINT16_MAX)
        throw std::runtime_error("Nombre d’images ou fin de timeline invalide.");
    Bytes records;
    std::size_t inserted = count;
    std::multimap<unsigned, unsigned> stops;
    for (const auto& [depth, instance] : display.layers)
    {
        const auto until = hold.find(depth);
        stops.emplace(until == hold.end() ? 0u : until->second, depth);
    }
    if (!label.empty())
    {
        put_tag_header(records, 43, label.size() + 1);
        records.insert(records.end(), label.begin(), label.end());
        records.push_back(0);
        ++inserted;
    }
    auto first = before;
    auto stop = stops.begin();
    for (unsigned i = 0; i < count; ++i)
    {
        while (stop != stops.end() && stop->first == i)
        {
            const auto depth = stop++->second;
            const bool legacy = movie.header().version < 3;
            put_tag_header(records, legacy ? 5u : 28u, legacy ? 4u : 2u);
            if (legacy) put16(records, static_cast<std::uint16_t>(display.layers.at(depth).id));
            put16(records, static_cast<std::uint16_t>(depth));
            ++inserted;
        }
        if (!i) first = before + inserted - count;
        put_tag_header(records, 1, 0);
    }
    return {movie.insert_timeline_records(before, records, existing + count), first,
        std::vector<std::size_t>(inserted, before)};
}

ResourceEdit append_timeline_frames(const Movie& movie, std::optional<std::size_t> sprite, unsigned count,
    bool blank, std::string_view label)
{
    return append_frames(movie, sprite, count, blank, label, {});
}

ResourceEdit timeline::extend_motion(const Movie& movie, std::optional<std::size_t> symbol, unsigned count,
    std::span<SpriteInstanceEdit> edits)
{
    // The editor previews new frames on a blank canvas. On disk, continue an
    // existing placement instead of losing masks, filters and playback age.
    const auto last = frame_count(movie, symbol);
    std::map<unsigned, std::map<unsigned, SpriteInstanceEdit*>> lanes;
    for (auto& edit : edits)
        if (edit.motion && edit.frame >= last) lanes[edit.depth][edit.frame] = &edit;
    std::map<unsigned, unsigned> hold;
    const auto base = lanes.empty() ? Display{} : display_at(movie, symbol, last);
    for (auto& [depth, keys] : lanes)
    {
        const auto placed = base.layers.find(depth);
        if (placed == base.layers.end() || !keys.contains(last) || keys.at(last)->character) continue;
        unsigned end = last;
        for (auto [frame, edit] : keys)
        {
            if (frame == last) continue;
            if (frame != end + 1 || edit->character != placed->second.id || edit->remove) break;
            edit->character.reset();
            end = frame;
        }
        hold[depth] = end - last;
    }
    return append_frames(movie, symbol, count, true, {}, hold);
}

bool can_place_character(unsigned code)
{
    return is_visual_tag(code) || code == 7 || code == 34 || code == 37 || code == 46 || code == 84 || code == 60;
}

ResourceEdit place_timeline_character(const Movie& movie, std::optional<std::size_t> sprite, unsigned frame,
    unsigned character, std::int32_t x, std::int32_t y, std::string_view name)
{
    const auto before = frame_marker(movie, sprite, frame);
    const auto index = movie.character(character);
    const auto& tags = movie.tags();
    check_name(movie, name);
    if (!name.empty() && movie.header().version < 3)
        throw std::runtime_error("Les noms d’instance nécessitent un SWF de version 3 ou supérieure.");
    if (!index || !can_place_character(tags[*index].code) || tags[*index].parent)
        throw std::runtime_error("Sélectionnez un symbole graphique de la bibliothèque.");
    if (sprite && reaches_sprite(movie, *index, *sprite))
        throw std::runtime_error("Ce placement créerait une référence circulaire entre clips.");
    if (*index >= sprite.value_or(before))
        throw std::runtime_error("Ce symbole est défini après la timeline cible. Choisissez une timeline plus tardive.");
    if (is_bitmap_tag(tags[*index].code))
    {
        const auto graphic = create_bitmap_shape(movie, *index);
        const auto insertion = graphic.insertions.front();
        const auto moved_sprite = sprite ? std::optional(*sprite + (*sprite >= insertion)) : std::nullopt;
        auto placed = place_timeline_character(graphic.movie, moved_sprite, frame,
            *graphic.movie.tags()[graphic.tag].character_id, x, y, name);
        placed.insertions.front() -= placed.insertions.front() >= insertion;
        placed.insertions.insert(placed.insertions.begin(), insertion);
        return placed;
    }

    Display display;
    unsigned depth = 0, current_frame = 1;
    auto highest = [&](const auto& layer) { depth = std::max({depth, layer.first, layer.second.clip_end}); };
    const auto limit = sprite ? tags[*sprite].next_sibling : tags.size();
    for (auto i = sprite ? *sprite + 1 : 0; i < limit && tags[i].code != 0; i = tags[i].next_sibling)
    {
        if (tags[i].code == 1)
        {
            if (current_frame == frame && !name.empty() &&
                std::ranges::any_of(display.layers, [&](const auto& layer) { return layer.second.name == name; }))
                throw std::runtime_error("Un autre objet utilise déjà ce nom dans cette image.");
            ++current_frame;
        }
        else
        {
            apply_display_tag(display, movie, i, current_frame);
            if (tags[i].code == 4 || tags[i].code == 26 || tags[i].code == 70 || tags[i].code == 94)
            {
                Reader data(movie.data(i));
                data.skip(tags[i].code == 26 ? 1 : 2);
                const auto layer = data.u16();
                depth = std::max(depth, static_cast<unsigned>(layer));
                if (const auto found = display.layers.find(layer); found != display.layers.end())
                    highest(*found);
            }
        }
    }
    if (depth >= UINT16_MAX)
        throw std::runtime_error("Aucune profondeur disponible pour ce placement.");
    Bytes payload;
    const bool legacy = movie.header().version < 3;
    if (legacy)
    {
        put16(payload, static_cast<std::uint16_t>(character));
        put16(payload, static_cast<std::uint16_t>(depth + 1));
    }
    else
    {
        payload.push_back(name.empty() ? 6 : 38);
        put16(payload, static_cast<std::uint16_t>(depth + 1));
        put16(payload, static_cast<std::uint16_t>(character));
    }
    write_matrix(payload, {1, 1, 0, 0, x, y});
    if (!name.empty())
    {
        payload.insert(payload.end(), name.begin(), name.end());
        payload.push_back(0);
    }
    Bytes records;
    put_tag_header(records, legacy ? 4u : 26u, payload.size());
    append(records, payload);
    return {movie.insert_timeline_records(before, records), before, {before}};
}

ResourceEdit add_avm1_frame_script(const Movie& movie, std::optional<std::size_t> sprite, unsigned frame, ByteView actions)
{
    if (movie.header().version < 3 || supports_as3_class_creation(movie))
        throw std::runtime_error("Les scripts d’image AVM1 nécessitent un film ActionScript 1 ou 2.");
    const auto before = frame_marker(movie, sprite, frame);
    validate_actions(actions);
    Bytes records;
    put_tag_header(records, 12, actions.size());
    append(records, actions);
    return {movie.insert_timeline_records(before, records), before, {before}};
}

double playback_fps(const Movie& movie) noexcept
{
    const auto fps = movie.header().frames_per_second;
    return fps > 0 ? fps : 24.0;
}

FramePreview render_frame(const Movie& movie, unsigned frame, std::optional<std::size_t> sprite)
{
    if (sprite && is_button_tag(movie.tags().at(*sprite).code))
    {
        if (frame < 1 || frame > 4)
            throw std::runtime_error("Numéro d’image hors limites.");
        TimelinePreview::Pose pose;
        pose.button_state = frame;
        return Scene(movie).render(1, {}, nullptr, nullptr, movie.tags()[*sprite].character_id, &pose);
    }
    return Scene(movie).render(frame, sprite);
}

// Retime authored controls as opaque groups. Moving a PlaceObject delta past
// its predecessor would change which instance inherits its fields.
// Resolve the appearance against the original timeline before a move or
// deletion. Only visual fields travel with the clipboard, never clip actions.
Asset timeline::copy_preview(const Movie& movie, std::optional<std::size_t> symbol, unsigned frame,
    unsigned depth, unsigned character, bool raw)
{
    if (!frame || frame > edit_count(movie, symbol)) throw std::runtime_error("Image source invalide.");
    Instance source;
    if (symbol && is_button_tag(movie.tags().at(*symbol).code))
    {
        read_button(movie, *symbol, [&](unsigned flags, unsigned at, Instance item)
        {
            if (at == depth && (flags & (1u << (frame - 1)))) source = std::move(item);
        }, nullptr, true);
    }
    else
    {
        auto display = display_at(movie, symbol, frame);
        if (auto it = display.layers.find(depth); it != display.layers.end()) source = std::move(it->second);
    }
    // A symbol swap deliberately keeps the appearance of a different character.
    if (!source.id || !movie.character(character)) throw std::runtime_error("Instance source introuvable.");
    if (source.id != character) source.ratio = 0;
    return Scene(movie, raw).render(1, {}, nullptr, nullptr, character, nullptr, nullptr, &source).image;
}

void timeline::set_effects(SpriteInstanceEdit& edit, const ColorTransform& color, ByteView filters,
    unsigned blend, unsigned version)
{
    if (edit.remove || blend > 14 || filters.size() > 1024 * 1024)
        throw std::runtime_error("Effets de l’instance invalides.");
    if (!filters.empty())
    {
        Reader input(filters);
        read_filters(input, nullptr);
        if (input.remaining()) throw std::runtime_error("Données de filtre excédentaires.");
    }
    if (version < 8 && (blend > 1 || filters.size() > 1))
        throw std::runtime_error("Les filtres et les modes de fusion nécessitent un SWF de version 8 ou supérieure.");
    auto style = edit.style ? std::make_shared<PlacementStyle>(*edit.style) : std::make_shared<PlacementStyle>();
    style->authored = true;
    style->color.clear();
    const bool mul = color.multiplier != ColorTransform{}.multiplier;
    const bool add = color.addition != ColorTransform{}.addition;
    unsigned width = 0;
    if (mul) for (auto v : color.multiplier) width = std::max(width, signed_width(v));
    if (add) for (auto v : color.addition) width = std::max(width, signed_width(v));
    if (width > 15) throw std::runtime_error("Transformation de couleur hors limites.");
    BitWriter bits(style->color);
    bits.bits(add, 1);
    bits.bits(mul, 1);
    bits.bits(width, 4);
    if (mul) for (auto v : color.multiplier) bits.signed_bits(v, width);
    if (add) for (auto v : color.addition) bits.signed_bits(v, width);
    // Missing fields on a move inherit the previous value. Write an explicit
    // empty list and normal blend when clearing effects on a held placement.
    if (version >= 8)
    {
        if (filters.empty()) style->filters = {0};
        else style->filters.assign(filters.begin(), filters.end());
        style->blend = static_cast<std::uint8_t>(blend ? blend : 1);
    }
    edit.style = std::move(style);
}

void timeline::copy_styles(const Movie& movie, std::optional<std::size_t> symbol,
    std::span<const CopySource> sources, std::span<SpriteInstanceEdit> edits)
{
    if (sources.empty()) return;
    std::map<std::pair<unsigned, unsigned>, std::vector<std::size_t>> pending;
    std::set<unsigned> depths;
    const auto count = edit_count(movie, symbol);
    for (auto [frame, depth, index] : sources)
    {
        if (index >= edits.size() || !frame || frame > count || !depth || !edits[index].character)
            throw std::runtime_error("Source de collage invalide.");
        pending[{frame, depth}].push_back(index);
        depths.insert(depth);
    }
    const auto read = [](PlacementStyle& style, Reader& input, ByteView payload, bool color, unsigned extra)
    {
        if (color)
        {
            const auto first = input.position();
            read_color_transform(input, true);
            style.color.assign(payload.begin() + first, payload.begin() + input.position());
        }
        if (extra & 1)
        {
            const auto first = input.position();
            read_filters(input, nullptr);
            style.filters.assign(payload.begin() + first, payload.begin() + input.position());
        }
        if (extra & 2) style.blend = input.u8();
        if (extra & 4) style.cache = input.u8();
        if (extra & 32) style.visible = input.u8();
        if (extra & 64)
        {
            const auto background = input.take(4);
            style.background.assign(background.begin(), background.end());
        }
    };
    const auto& tags = movie.tags();
    if (symbol && is_button_tag(tags[*symbol].code))
    {
        if (tags[*symbol].code == 7) return;
        button_records(movie, *symbol, [&](const ButtonRecord& record)
        {
            for (unsigned frame = 1; frame <= 4; ++frame)
            {
                if (!(record.flags & (1u << (frame - 1)))) continue;
                const auto found = pending.find({frame, record.depth});
                if (found == pending.end()) continue;
                Reader input(record.tail);
                auto style = std::make_shared<PlacementStyle>();
                read(*style, input, record.tail, true, record.flags >> 4);
                for (auto index : found->second) edits[index].style = style;
            }
        });
        return;
    }
    std::map<unsigned, std::shared_ptr<PlacementStyle>> current;
    const auto end = symbol ? tags[*symbol].next_sibling : tags.size();
    unsigned frame = 1;
    auto wanted = pending.begin();
    for (auto i = symbol ? *symbol + 1 : 0; i < end && wanted != pending.end(); i = tags[i].next_sibling)
    {
        const auto code = tags[i].code;
        if (code == 1)
        {
            while (wanted != pending.end() && wanted->first.first == frame)
            {
                const auto style = current.find(wanted->first.second);
                if (style != current.end())
                    for (auto index : wanted->second) edits[index].style = style->second;
                ++wanted;
            }
            ++frame;
            continue;
        }
        if (code != 4 && code != 26 && code != 70 && code != 94 && code != 5 && code != 28) continue;
        const auto payload = movie.data(i);
        Reader input(payload);
        const auto flags = code == 26 || code == 70 || code == 94 ? input.u8() : 0;
        const auto extra = code == 70 || code == 94 ? input.u8() : 0;
        if (code == 4 || code == 5) input.skip(2);
        const auto depth = input.u16();
        if (!depths.contains(depth)) continue;
        if (!(flags & 1)) current.erase(depth);
        if (code == 5 || code == 28) continue;
        if (extra & 8) input.cstring();
        if (flags & 2) input.skip(2);
        if (code == 4 || (flags & 4)) read_matrix(input);
        if (!(flags & 8) && !(extra & 103) && !(code == 4 && input.remaining())) continue;
        auto& style = current[depth];
        if (!style) style = std::make_shared<PlacementStyle>();
        else if (style.use_count() > 1) style = std::make_shared<PlacementStyle>(*style);
        if (code == 4)
        {
            // PlaceObject carries RGB only. Add identity alpha for PlaceObject2.
            const auto cx = read_color_transform(input, false);
            BitWriter bits(style->color);
            bits.bits(3, 2);
            bits.bits(15, 4);
            for (auto channel : cx.multiplier) bits.signed_bits(channel, 15);
            for (auto channel : cx.addition) bits.signed_bits(channel, 15);
            continue;
        }
        read(*style, input, payload, flags & 8, 0);
        if (flags & 16) input.skip(2);
        if (flags & 32) input.cstring();
        if (flags & 64) input.skip(2);
        read(*style, input, payload, false, extra);
    }
}


Movie timeline::set_masks(const Movie& movie, std::optional<std::size_t> symbol, std::span<const Mask> changes)
{
    const auto& tags = movie.tags();
    if (movie.header().version < 3 || (symbol && tags.at(*symbol).code != 39))
        throw std::runtime_error("Cette timeline ne prend pas en charge les masques.");
    std::map<unsigned, unsigned> limits;
    for (auto [depth, end] : changes)
        if (!depth || depth > UINT16_MAX || (end && end <= depth) || end > UINT16_MAX || !limits.emplace(depth, end).second)
            throw std::runtime_error("Plage de masque invalide.");
    const auto base = symbol ? tags[*symbol].offset : tags.front().header_offset;
    const auto original = symbol ? movie.data(*symbol) : movie.uncompressed().subspan(base);
    const auto stop = symbol ? tags[*symbol].next_sibling : tags.size();
    Bytes output;
    std::size_t cursor = 0;
    for (auto i = symbol ? *symbol + 1 : 0; i < stop; i = tags[i].next_sibling)
    {
        const auto code = tags[i].code;
        if (code != 4 && code != 26 && code != 70 && code != 94) continue;
        const auto data = movie.data(i);
        Reader input(data);
        const auto legacy = code == 4;
        const auto flags = legacy ? 6 : input.u8();
        const auto extra = code == 70 || code == 94 ? input.u8() : 0;
        const auto id = legacy ? input.u16() : std::uint16_t{};
        const auto depth = input.u16();
        const auto found = limits.find(depth);
        if (found == limits.end()) continue;
        const auto end = found->second;
        // Pure matrix updates inherit the previous ClipDepth.
        if (!(flags & 64) && (!end || !(flags & 2))) continue;
        Bytes record;
        if (legacy)
        {
            const auto start = input.position();
            read_matrix(input);
            record.push_back(input.remaining() ? 78 : 70);
            put16(record, depth);
            put16(record, id);
            append(record, data.subspan(start, input.position() - start));
            if (input.remaining())
            {
                const auto tint = read_color_transform(input, false);
                BitWriter bits(record);
                bits.bits(3, 2);
                bits.bits(15, 4);
                for (auto c : tint.multiplier) bits.signed_bits(c, 15);
                for (auto c : tint.addition) bits.signed_bits(c, 15);
            }
        }
        else
        {
            if (extra & 8) input.cstring();
            if (flags & 2) input.skip(2);
            if (flags & 4) read_matrix(input);
            if (flags & 8) read_color_transform(input, true);
            if (flags & 16) input.skip(2);
            if (flags & 32) input.cstring();
            append(record, data.first(input.position()));
            record[0] = static_cast<std::uint8_t>(end ? flags | 64 : flags & ~64);
            if (flags & 64) input.skip(2);
        }
        if (end) put16(record, static_cast<std::uint16_t>(end));
        append(record, data.subspan(input.position())); // filters, clip actions and metadata
        append(output, original.subspan(cursor, tags[i].header_offset - base - cursor));
        put_tag_header(output, legacy ? 26 : code, record.size());
        append(output, record);
        cursor = tags[i].offset + tags[i].size - base;
    }
    append(output, original.subspan(cursor));
    return symbol ? movie.replace_tag(*symbol, output) : movie.replace_root_records(output);
}

Movie timeline::reorder(const Movie& movie, std::optional<std::size_t> symbol, std::span<const unsigned> rows)
{
    const auto& tags = movie.tags();
    std::vector<unsigned> depths(rows.begin(), rows.end());
    std::ranges::sort(depths, std::greater{});
    std::map<unsigned, unsigned> remap;
    for (std::size_t i = 0; i < rows.size(); ++i)
        if (!rows[i] || rows[i] > UINT16_MAX || !remap.emplace(rows[i], depths[i]).second)
            throw std::runtime_error("Ordre des calques invalide.");

    // ClipDepth applies to a range, not a particular object. Keep each mask
    // and its endpoints stable and only reorder within the same mask group.
    std::set<unsigned> boundaries;
    visit_placements(movie, symbol, [&](unsigned, unsigned depth, const Instance& item)
    {
        if (item.clip_end > depth)
        {
            boundaries.insert(depth);
            boundaries.insert(depth + 1);
            boundaries.insert(item.clip_end + 1);
        }
    }, nullptr);
    for (auto [old, target] : remap)
        if (boundaries.upper_bound(old) != boundaries.upper_bound(target))
            throw std::runtime_error("Un calque ne peut pas traverser la limite d’un masque.");

    const auto bytes = symbol ? movie.data(*symbol) : movie.uncompressed().subspan(tags.front().header_offset);
    Bytes out(bytes.begin(), bytes.end());
    const auto patch = [&](std::size_t offset)
    {
        const auto depth = Reader(bytes.subspan(offset)).u16();
        const auto found = remap.find(depth);
        if (found == remap.end()) return;
        out[offset] = static_cast<std::uint8_t>(found->second);
        out[offset + 1] = static_cast<std::uint8_t>(found->second >> 8);
    };
    if (symbol && is_button_tag(tags.at(*symbol).code))
        button_records(movie, *symbol, [&](const ButtonRecord& record) { patch(record.depth_offset); });
    else
    {
        (void)frame_count(movie, symbol);
        const auto base = symbol ? tags[*symbol].offset : tags.front().header_offset;
        const auto limit = symbol ? tags[*symbol].next_sibling : tags.size();
        for (auto i = symbol ? *symbol + 1 : 0; i < limit; i = tags[i].next_sibling)
        {
            const auto code = tags[i].code;
            if (code != 4 && code != 26 && code != 70 && code != 94 && code != 5 && code != 28) continue;
            const auto offset = code == 28 ? 0u : code == 26 ? 1u : 2u;
            if (tags[i].size < offset + 2) throw std::runtime_error("Profondeur de calque absente.");
            patch(tags[i].offset - base + offset);
        }
    }
    return symbol ? movie.replace_tag(*symbol, out) : movie.replace_root_records(out);
}


Movie timeline::retime(const Movie& movie, std::optional<std::size_t> symbol, std::span<const Retime> changes,
    std::vector<std::size_t>& positions)
{
    const auto& tags = movie.tags();
    const auto count = frame_count(movie, symbol);
    using Cell = std::pair<unsigned, unsigned>;
    std::map<Cell, unsigned> moves;
    std::set<unsigned> deleted;
    auto required = count;
    std::map<unsigned, unsigned> hold;
    for (const auto& change : changes)
    {
        if (!change.depth || change.depth > UINT16_MAX || change.from > count || change.to > UINT16_MAX ||
            ((change.from == 0) != (change.to == 0)))
            throw std::runtime_error("Modification de timeline invalide.");
        if (!change.from) deleted.insert(change.depth);
        else if (!moves.emplace(Cell{change.depth, change.from}, change.to).second)
            throw std::runtime_error("Modification de timeline invalide.");
        if (change.to > count)
        {
            hold[change.depth] = std::max(hold[change.depth], change.to - count);
            required = std::max(required, change.to);
        }
    }
    if (required > count)
    {
        const auto extended = append_frames(movie, symbol, required - count, true, {}, hold);
        std::vector<std::size_t> after;
        auto result = retime(extended.movie, symbol, changes, after);
        positions.resize(tags.size());
        for (std::size_t i = 0; i < positions.size(); ++i)
        {
            const auto offset = std::ranges::upper_bound(extended.insertions, i) - extended.insertions.begin();
            positions[i] = after.at(i + offset);
        }
        return result;
    }
    const auto first = symbol ? *symbol + 1 : 0;
    const auto end = symbol ? tags[*symbol].next_sibling : tags.size();
    std::map<unsigned, Cell> last;
    std::map<unsigned, std::vector<std::size_t>> incoming;
    std::set<std::size_t> skipped, removed;
    std::vector<std::size_t> markers{0};
    std::set<Cell> found;
    for (auto index = first; index < end; index = tags[index].next_sibling)
    {
        const auto code = tags[index].code;
        if (code == 0) break;
        if (code == 1) { markers.push_back(index); continue; }
        if (code != 4 && code != 26 && code != 70 && code != 94 && code != 5 && code != 28) continue;
        Reader input(movie.data(index));
        input.skip(code == 28 ? 0 : code == 26 ? 1 : 2);
        const auto depth = input.u16();
        if (deleted.contains(depth)) { removed.insert(index); continue; }
        const auto frame = static_cast<unsigned>(markers.size());
        const auto at = Cell{depth, frame};
        const auto move = moves.find(at);
        const auto destination = move == moves.end() ? frame : move->second;
        auto& previous = last[depth];
        if (previous.first != frame && destination <= previous.second)
            throw std::runtime_error("Une image clé ne peut pas traverser une autre clé du même calque.");
        previous = {frame, destination};
        if (move == moves.end()) continue;
        found.insert(at);
        skipped.insert(index);
        incoming[destination].push_back(index);
    }
    if (found.size() != moves.size() || (!incoming.empty() && incoming.rbegin()->first >= markers.size()))
        throw std::runtime_error("Image introuvable dans la timeline.");

    const auto bytes = movie.uncompressed();
    Bytes result;
    if (symbol) append(result, movie.data(*symbol).first(4));
    positions.resize(tags.size());
    std::iota(positions.begin(), positions.end(), std::size_t{0});
    auto next = first;
    const auto write = [&](std::size_t i)
    {
        const auto& tag = tags[i];
        append(result, bytes.subspan(tag.header_offset, tag.offset + tag.size - tag.header_offset));
        for (auto child = i; child < tag.next_sibling; ++child) positions[child] = next++;
    };
    unsigned frame = 1;
    for (auto i = first; i < end; i = tags[i].next_sibling)
    {
        if (removed.contains(i)) { positions[i] = next; continue; }
        if (skipped.contains(i)) continue;
        if (tags[i].code == 1)
        {
            if (const auto group = incoming.find(frame); group != incoming.end())
                for (auto k : group->second)
                {
                    const auto code = tags[k].code;
                    const auto data = movie.data(k);
                    if (code == 4 || (code != 5 && code != 28 && (data.front() & 2)))
                    {
                        Reader input(data);
                        if (code != 4)
                        {
                            input.skip(1);
                            const auto extra = code == 26 ? 0 : input.u8();
                            input.skip(2);
                            if (extra & 8) input.cstring();
                        }
                        if (auto resource = movie.character(input.u16()); resource && *resource >= i && *resource < k)
                            throw std::runtime_error("La ressource est définie après cette image.");
                    }
                    write(k);
                }
            ++frame;
        }
        write(i);
    }
    for (auto i = end; i < tags.size(); ++i) positions[i] = next++;
    const auto tail = tags[end - 1].offset + tags[end - 1].size;
    const auto limit = symbol ? tags[*symbol].offset + tags[*symbol].size : bytes.size();
    if (tail < limit) append(result, bytes.subspan(tail, limit - tail));
    return symbol ? movie.replace_tag(*symbol, result) : movie.replace_root_records(result);
}

namespace
{
Movie edit_button(const Movie& movie, std::size_t index, std::span<const SpriteInstanceEdit> edits)
{
    const auto data = movie.data(index);
    const bool upgrade = movie.tags()[index].code == 7 &&
        std::ranges::any_of(edits, [](const auto& e) { return e.style && e.style->authored; });
    const bool modern = upgrade || movie.tags()[index].code == 34;
    if (upgrade)
    {
        if (movie.header().version < 3) throw std::runtime_error("Ce bouton nécessite un SWF de version 3 ou supérieure.");
        const auto id = Reader(data).u16();
        for (std::size_t i = 0; i < movie.tags().size(); ++i)
            if (movie.tags()[i].code == 23 && movie.tags()[i].size >= 2 && Reader(movie.data(i)).u16() == id)
                throw std::runtime_error("Ce bouton utilise une transformation de couleur externe.");
    }
    std::map<std::pair<unsigned, unsigned>, const SpriteInstanceEdit*> pending;
    for (const auto& edit : edits)
    {
        if (edit.name) throw std::runtime_error("Les boutons ne stockent pas de nom d’instance.");
        pending.emplace(std::pair{edit.depth, edit.frame}, &edit);
    }
    Bytes out;
    append(out, data.first(movie.tags()[index].code == 34 ? 5 : 2));
    if (upgrade) out.resize(5);
    const auto write = [&](unsigned flags, unsigned depth, unsigned id, Position p, ByteView tail, const SpriteInstanceEdit* edit)
    {
        if (edit && edit->position) { p.x = (*edit->position)[0]; p.y = (*edit->position)[1]; }
        if (edit && edit->matrix)
        {
            const auto& m = *edit->matrix;
            p.a = m[0]; p.b = m[1]; p.c = m[2]; p.d = m[3];
        }
        if (modern && edit && edit->style)
            flags = (flags & 15) | ((edit->style->flags() & 3) << 4);
        out.push_back(static_cast<std::uint8_t>(flags));
        put16(out, static_cast<std::uint16_t>(id));
        put16(out, static_cast<std::uint16_t>(depth));
        write_matrix(out, {p.a, p.d, p.c, p.b, static_cast<std::int32_t>(p.x), static_cast<std::int32_t>(p.y)});
        if (modern && edit && edit->style)
        {
            if (edit->style->color.empty()) out.push_back(0);
            else append(out, edit->style->color);
            // Button records only have filter and blend fields. PlaceObject3
            // also stores visibility, cache flags and background bytes.
            append(out, edit->style->filters);
            if (edit->style->blend) out.push_back(*edit->style->blend);
        }
        else if (modern && tail.empty()) out.push_back(0);
        else append(out, tail);
    };
    const auto after = button_records(movie, index, [&](const ButtonRecord& record)
    {
        auto keep = record.flags;
        for (unsigned frame = 1; frame <= 4; ++frame)
        {
            const auto bit = 1u << (frame - 1);
            if (!(record.flags & bit)) continue;
            const auto found = pending.find({record.depth, frame});
            if (found == pending.end()) continue;
            const auto& edit = *found->second;
            keep &= ~bit;
            if (!edit.remove)
            {
                if (edit.character && !edit.replace) throw std::runtime_error("Cette profondeur est déjà utilisée.");
                // Replacement poses carry their own transform and style. In
                // particular, F8 already moved the old effects into the child.
                if (edit.character)
                    write(bit, record.depth, *edit.character, {}, {}, &edit);
                else
                    write((record.flags & 0xf0) | bit, record.depth, record.item.id,
                        record.item.transform, record.tail, &edit);
            }
            pending.erase(found);
        }
        if (keep & 15) write(keep, record.depth, record.item.id, record.item.transform, record.tail, nullptr);
    });
    for (const auto& [cell, edit] : pending)
    {
        if (!edit->character) throw std::runtime_error("Instance absente de cette image.");
        write(1u << (edit->frame - 1), edit->depth, *edit->character, {}, {}, edit);
    }
    out.push_back(0);
    const bool actions = upgrade ? after < data.size() && data[after] != 0 : modern && (data[3] || data[4]);
    if (actions)
    {
        const auto offset = out.size() - 3;
        if (offset > UINT16_MAX) throw std::runtime_error("Les actions du bouton dépassent la limite SWF.");
        out[3] = static_cast<std::uint8_t>(offset);
        out[4] = static_cast<std::uint8_t>(offset >> 8);
        // DefineButton runs its action block on release inside the button.
        if (upgrade) { put16(out, 0); put16(out, 8); }
    }
    if (!upgrade || actions) append(out, data.subspan(after));
    return movie.replace_tag(index, out, modern ? 34 : 7);
}
}

static EditableSpriteFrame editable_frame(const Movie& movie, std::optional<std::size_t> sprite, unsigned frame, bool raw)
{
    EditableSpriteFrame result;
    result.preview = Scene(movie, raw).render(frame, sprite, nullptr, &result.instances);
    if (sprite && is_button_tag(movie.tags()[*sprite].code)) return result;
    const auto& tags = movie.tags();
    const auto end = sprite ? tags[*sprite].next_sibling : tags.size();
    unsigned current = 1;
    for (auto index = sprite ? *sprite + 1 : 0; index < end; index = tags[index].next_sibling)
    {
        const auto code = tags[index].code;
        if (code == 0 || (code == 1 && current++ == frame)) break;
        if (current != frame || code != 15 || tags[index].size < 3) continue;
        Reader input(movie.data(index));
        const auto id = input.u16();
        const auto flags = input.u8();
        if (flags & 32) continue;
        const auto offsets = (flags & 1 ? 4u : 0u) + (flags & 2 ? 4u : 0u);
        if (input.remaining() < offsets) continue;
        input.skip(offsets);
        const auto loops = (flags & 4) && input.remaining() >= 2 ? std::max<unsigned>(1, input.u16()) : 1;
        result.sounds.push_back({frame, id, loops});
    }
    return result;
}

EditableSpriteFrame edit_frame_preview(const Movie& movie, std::optional<std::size_t> sprite, unsigned frame)
{
    return editable_frame(movie, sprite, frame, false);
}

EditableSpriteFrame timeline::raw_frame(const Movie& movie, std::optional<std::size_t> sprite, unsigned frame)
{
    return editable_frame(movie, sprite, frame, true);
}

Asset timeline_symbol_preview(const Movie& movie, std::size_t tag)
{
    const auto& symbol = movie.tags().at(tag);
    if (!symbol.character_id || !can_place_character(symbol.code) || symbol.code == 60)
        throw std::runtime_error("Aperçu de la ressource indisponible.");
    return Scene(movie).render(1, {}, nullptr, nullptr, symbol.character_id).image;
}

Movie replace_timeline_frames(const Movie& movie, std::optional<std::size_t> sprite, std::span<const SpriteInstanceEdit> edits,
    std::vector<std::size_t>& tag_positions, std::span<const TimelineSound> sounds)
{
    const auto frames = timeline::edit_count(movie, sprite);
    const bool button = sprite && is_button_tag(movie.tags()[*sprite].code);
    if (edits.empty() && sounds.empty())
        throw std::runtime_error("Aucune instance modifiée.");
    if (!button && movie.header().version < 3)
        throw std::runtime_error("L’édition des instances nécessite un SWF de version 3 ou supérieure.");
    struct FrameEdits
    {
        std::map<unsigned, const SpriteInstanceEdit*> objects;
        std::vector<TimelineSound> sounds;
    };
    if (std::ranges::any_of(edits, [](const auto& edit) { return edit.morph_target.has_value(); }))
    {
        // Share one native shape definition between every ratio of a pair.
        // The regular library pass relocates it and its bitmap dependencies.
        if (button) throw std::runtime_error("Un bouton ne peut pas contenir une interpolation temporelle.");
        std::optional<Movie> draft;
        std::map<std::pair<unsigned, unsigned>, unsigned> pairs;
        std::vector<SpriteInstanceEdit> converted(edits.begin(), edits.end());
        const auto end = movie.tags().size() - 1;
        for (auto& edit : converted)
        {
            if (!edit.morph_target) continue;
            if (!edit.character || !edit.ratio) throw std::runtime_error("Interpolation de forme invalide.");
            auto [entry, created] = pairs.try_emplace(std::pair{*edit.character, *edit.morph_target});
            if (created)
            {
                const auto& input = draft ? *draft : movie;
                entry->second = available_character_id(input);
                const auto data = encode_morph(input, *edit.character, *edit.morph_target, entry->second);
                draft = input.insert_root_tag(end, movie.header().version >= 8 ? 84 : 46, data);
            }
            edit.character = entry->second;
            edit.morph_target.reset();
        }
        auto updated = replace_timeline_frames(*draft, sprite, converted, tag_positions, sounds);
        tag_positions[end] = tag_positions.back();
        tag_positions.resize(end + 1);
        return updated;
    }

    std::map<unsigned, FrameEdits> by_frame;
    std::map<unsigned, std::vector<std::size_t>> restore_at_depth;
    for (const auto& edit : edits)
    {
        if (!edit.frame || edit.frame > frames || !edit.depth || edit.depth > UINT16_MAX ||
            (edit.remove && edit.character) || (!edit.position && !edit.name && !edit.matrix && !edit.character &&
                !edit.remove && !(edit.style && edit.style->authored)) ||
            !by_frame[edit.frame].objects.try_emplace(edit.depth, &edit).second)
            throw std::runtime_error("Modification de timeline invalide.");
        if (edit.name) check_name(movie, *edit.name);
        if (edit.remove || edit.replace) restore_at_depth.try_emplace(edit.depth);
        if (edit.ratio && (*edit.ratio > UINT16_MAX || button || !edit.character))
            throw std::runtime_error("Rapport d’interpolation invalide.");
    }
    for (const auto& sound : sounds)
    {
        if (!sound.frame || sound.frame > frames || !sound.loops || sound.loops > UINT16_MAX)
            throw std::runtime_error("Modification de timeline invalide.");
        by_frame[sound.frame].sounds.push_back(sound);
    }

    const auto& tags = movie.tags();
    if (tags.empty())
        throw std::runtime_error("Image introuvable dans la timeline.");
    auto early = tags.size();
    std::set<std::size_t> late;
    std::set<unsigned> bitmaps;
    std::set<unsigned> checked_clips;
    // A long paste or tween can touch every frame. Walk the root once in
    // frame order, skipping nested timelines and stopping at the last edit.
    std::size_t cursor_tag = 0;
    unsigned seen_frames = 0;
    for (const auto& [number, frame_edits] : by_frame)
    {
        std::optional<std::size_t> before = sprite;
        const auto inspect = [&](unsigned character, bool sound)
        {
            const auto definition = movie.character(character);
            if (!definition || tags[*definition].parent ||
                !(sound ? tags[*definition].code == 14 : can_place_character(tags[*definition].code)))
                throw std::runtime_error("La ressource sélectionnée est incompatible avec cette piste.");
            if (!sound && sprite && checked_clips.insert(character).second && reaches_sprite(movie, *definition, *sprite))
                throw std::runtime_error("Ce placement créerait une référence circulaire entre clips.");
            while (!before)
            {
                if (cursor_tag >= tags.size() || !tags[cursor_tag].code)
                    throw std::runtime_error("Image introuvable dans la timeline.");
                if (tags[cursor_tag].code == 1 && ++seen_frames == number) before = cursor_tag;
                cursor_tag = tags[cursor_tag].next_sibling;
            }
            if (*definition >= *before)
            {
                early = std::min(early, *before);
                late.insert(*definition);
            }
            if (!sound && is_bitmap_tag(tags[*definition].code))
                bitmaps.insert(character);
        };
        for (const auto& [depth, edit] : frame_edits.objects)
            if (edit->character) inspect(*edit->character, false);
        for (const auto& sound : frame_edits.sounds) inspect(sound.character, true);
    }
    if (!late.empty() || !bitmaps.empty())
    {
        std::vector<std::size_t> positions(tags.size());
        std::iota(positions.begin(), positions.end(), std::size_t{0});
        std::optional<Movie> draft;
        if (!late.empty())
        {
            while (tags[early].parent) early = *tags[early].parent;
            TimelineLibrary library{movie, early};
            for (const auto tag : late) library.visit(tag);
            draft = library.rewrite(positions);
        }
        std::map<unsigned, unsigned> graphics;
        for (const auto id : bitmaps)
        {
            const auto& input = draft ? *draft : movie;
            auto graphic = create_bitmap_shape(input, *input.character(id));
            graphics.emplace(id, *graphic.movie.tags()[graphic.tag].character_id);
            for (auto& index : positions)
                index += std::ranges::upper_bound(graphic.insertions, index) - graphic.insertions.begin();
            draft = std::move(graphic.movie);
        }
        std::vector<SpriteInstanceEdit> converted(edits.begin(), edits.end());
        for (auto& edit : converted)
            if (edit.character)
                if (const auto found = graphics.find(*edit.character); found != graphics.end())
                    edit.character = found->second;
        const auto target = sprite ? std::optional(positions[*sprite]) : std::nullopt;
        std::vector<std::size_t> edited_positions;
        auto updated = replace_timeline_frames(*draft, target, converted, edited_positions, sounds);
        for (auto& index : positions) index = edited_positions[index];
        tag_positions = std::move(positions);
        return updated;
    }
    if (button)
    {
        if (!sounds.empty()) throw std::runtime_error("Impossible d’ajouter une piste son à un bouton.");
        tag_positions.resize(tags.size());
        std::iota(tag_positions.begin(), tag_positions.end(), std::size_t{0});
        return edit_button(movie, *sprite, edits);
    }
    const auto base = sprite ? tags[*sprite].offset : tags.front().header_offset;
    const auto original = sprite ? movie.data(*sprite) : movie.uncompressed().subspan(base);
    Bytes result;
    std::vector<std::size_t> inserted;
    unsigned frame = 1;
    std::size_t cursor = 0;
    Display display;
    const bool capture_effects = std::ranges::any_of(edits, [](const auto& e) { return e.style && e.style->authored; });
    auto wanted = by_frame.begin();
    std::set<unsigned> continuing;

    const auto write_placement = [&](unsigned depth, const SpriteInstanceEdit& edit,
        const Position& p, std::string_view name, std::size_t before)
    {
        Bytes move;
        const auto matrix_changed = edit.character || edit.position || edit.matrix;
        const auto* style = edit.character || (edit.style && edit.style->authored) ? edit.style.get() : nullptr;
        const auto extra = style ? style->flags() : 0u;
        const bool color = style && !style->color.empty();
        move.push_back((edit.character ? 2 : 1) | (matrix_changed ? 4 : 0) | (color ? 8 : 0) |
            (edit.ratio ? 16 : 0) | (edit.name ? 32 : 0));
        if (extra) move.push_back(static_cast<std::uint8_t>(extra));
        put16(move, static_cast<std::uint16_t>(depth));
        if (edit.character)
            put16(move, static_cast<std::uint16_t>(*edit.character));
        if (matrix_changed)
            write_matrix(move, {p.a, p.d, p.c, p.b, static_cast<std::int32_t>(p.x), static_cast<std::int32_t>(p.y)});
        if (color) append(move, style->color);
        if (edit.ratio) put16(move, static_cast<std::uint16_t>(*edit.ratio));
        if (edit.name)
        {
            move.insert(move.end(), name.begin(), name.end());
            move.push_back(0);
        }
        if (extra) style->append_effects(move);
        put_tag_header(result, extra ? 70 : 26, move.size());
        append(result, move);
        inserted.push_back(before);
    };
    const auto write_removal = [&](unsigned depth, std::size_t before)
    {
        put_tag_header(result, 28, 2);
        put16(result, static_cast<std::uint16_t>(depth));
        inserted.push_back(before);
    };

    const auto end = sprite ? tags[*sprite].next_sibling : tags.size();
    for (auto index = sprite ? *sprite + 1 : 0; index < end && wanted != by_frame.end();
        index = tags[index].next_sibling)
    {
        if (tags[index].code == 0)
            break;
        if (tags[index].code != 1)
        {
            if (!restore_at_depth.empty() || !continuing.empty())
            {
                const auto code = tags[index].code;
                if (code == 4 || code == 5 || code == 26 || code == 28 || code == 70 || code == 94)
                {
                    Reader data(movie.data(index));
                    const auto flags = code == 26 || code == 70 || code == 94 ? data.u8() : 0;
                    if (code == 4 || code == 5) data.skip(2);
                    if (code == 70 || code == 94) data.skip(1);
                    const auto depth = data.u16();
                    if (code == 5 || code == 28 || (flags & 2) || code == 4) continuing.erase(depth);
                    if (const auto history = restore_at_depth.find(depth); history != restore_at_depth.end())
                    {
                        if (!(flags & 1))
                            history->second.clear();
                        if (code != 5 && code != 28)
                            history->second.push_back(index);
                    }
                }
            }
            apply_display_tag(display, movie, index, frame, false, capture_effects);
            continue;
        }
        if (wanted->first == frame)
        {
            const auto offset = tags[index].header_offset - base;
            append(result, original.subspan(cursor, offset - cursor));
            for (const auto& [depth, edit] : wanted->second.objects)
            {
                const auto found = display.layers.find(depth);
                if (edit->character)
                {
                    if (found != display.layers.end() && !continuing.contains(depth))
                    {
                        if (!edit->replace) throw std::runtime_error("Cette profondeur est déjà utilisée.");
                        write_removal(depth, index);
                    }
                }
                else if (found == display.layers.end())
                    throw std::runtime_error("Instance absente de cette image.");
                if (edit->remove)
                {
                    write_removal(depth, index);
                    continue;
                }
                auto position = edit->character ? Position{} : found->second.transform;
                if (edit->position)
                {
                    position.x = (*edit->position)[0];
                    position.y = (*edit->position)[1];
                }
                if (edit->matrix)
                {
                    position.a = (*edit->matrix)[0];
                    position.b = (*edit->matrix)[1];
                    position.c = (*edit->matrix)[2];
                    position.d = (*edit->matrix)[3];
                }
                const auto name = edit->name ? std::string_view(*edit->name) : std::string_view{};
                if (continuing.erase(depth))
                {
                    // A matrix move keeps the nested timeline playing across the tween.
                    auto move = *edit;
                    move.character.reset();
                    write_placement(depth, move, position, name, index);
                }
                else write_placement(depth, *edit, position, name, index);
            }
            for (const auto& cue : wanted->second.sounds)
            {
                const bool repeats = cue.loops > 1;
                put_tag_header(result, 15, repeats ? 5 : 3);
                put16(result, static_cast<std::uint16_t>(cue.character));
                result.push_back(repeats ? 0x14 : 0x10);
                if (repeats) put16(result, static_cast<std::uint16_t>(cue.loops));
                inserted.push_back(index);
            }
            cursor = tags[index].offset + tags[index].size - base;
            append(result, original.subspan(offset, cursor - offset));

            // Restore the original fields before the next frame's authored control records.
            if (frame < frames)
                for (const auto& [depth, edit] : wanted->second.objects)
                {
                    const auto before = tags[index].next_sibling;
                    const bool effects_only = edit->style && edit->style->authored && !edit->character &&
                        !edit->position && !edit->matrix && !edit->name;
                    if ((edit->motion || effects_only) && !edit->remove)
                    {
                        const auto next = by_frame.find(frame + 1);
                        if (next != by_frame.end())
                        {
                            const auto follow = next->second.objects.find(depth);
                            // The next authored stack overwrites every effect, even on a
                            // stationary pose. Avoid emitting a second FILTERLIST per frame.
                            if (effects_only && follow != next->second.objects.end() && !follow->second->character &&
                                follow->second->style && follow->second->style->authored)
                                continue;
                            if (edit->motion && follow != next->second.objects.end() && follow->second->motion &&
                                !follow->second->remove && follow->second->character == edit->character &&
                                follow->second->position && follow->second->matrix && edit->name == follow->second->name &&
                                (!edit->style || !edit->style->authored || (follow->second->style && follow->second->style->authored)))
                            {
                                if (edit->character) continuing.insert(depth);
                                continue;
                            }
                        }
                    }
                    if (edit->character)
                        write_removal(depth, before);
                    if (edit->remove || (edit->replace && edit->character && display.layers.contains(depth)))
                    {
                        // The original records preserve properties such as filters and clip actions.
                        for (const auto original_tag : restore_at_depth.at(depth))
                        {
                            const auto& tag = tags[original_tag];
                            append(result, movie.uncompressed().subspan(tag.header_offset, tag.offset + tag.size - tag.header_offset));
                            inserted.push_back(before);
                        }
                    }
                    else if (!edit->character)
                    {
                        const auto& instance = display.layers.at(depth);
                        const auto& p = instance.transform;
                        const bool moved = edit->position && ((*edit->position)[0] != p.x || (*edit->position)[1] != p.y);
                        const bool transformed = edit->matrix && *edit->matrix != std::array{p.a, p.b, p.c, p.d};
                        if (edit->style && edit->style->authored)
                        {
                            auto restore = *edit;
                            restore.style.reset();
                            timeline::set_effects(restore, instance.color,
                                instance.filter_data ? ByteView(*instance.filter_data) : ByteView{}, instance.blend, movie.header().version);
                            write_placement(depth, restore, p, instance.name, before);
                        }
                        else if (moved || transformed || (edit->name && *edit->name != instance.name))
                            write_placement(depth, *edit, p, instance.name, before);
                    }
                }
            ++wanted;
        }
        ++frame;
    }
    if (wanted != by_frame.end())
        throw std::runtime_error("Image introuvable dans la timeline.");
    append(result, original.subspan(cursor));
    auto updated = sprite ? movie.replace_tag(*sprite, result) : movie.replace_root_records(result);
    tag_positions.resize(tags.size());
    auto next = inserted.begin();
    for (std::size_t index = 0; index < tags.size(); ++index)
    {
        while (next != inserted.end() && *next <= index) ++next;
        tag_positions[index] = index + static_cast<std::size_t>(next - inserted.begin());
    }
    return updated;
}

void render_sprite_frames(const Movie& movie, std::size_t sprite, const std::function<void(unsigned, FramePreview)>& accept)
{
    const auto count = (std::max)(1u, frame_count(movie, sprite));
    Scene scene(movie);
    Bounds viewport;
    for (unsigned i = 1; i <= count; ++i)
    {
        const auto bounds = scene.measure(i, sprite);
        if (bounds.valid)
        {
            viewport.add(bounds.x1, bounds.y1);
            viewport.add(bounds.x2, bounds.y2);
        }
    }
    for (unsigned i = 1; i <= count; ++i)
        accept(i, scene.render(i, sprite, &viewport));
}

namespace web
{
namespace
{
void item_json(std::string& text, unsigned depth, const Instance& item)
{
    const auto& p = item.transform;
    text += std::format("[{},{},[{:.12g},{:.12g},{:.12g},{:.12g},{:.12g},{:.12g}],{:g},{},{},{},{}",
        depth, item.id, p.a, p.b, p.c, p.d, p.x, p.y, item.opacity, json_string(item.name),
        item.clip_end, item.visible ? "true" : "false", item.placed);
    if (item.color != ColorTransform{})
        text += std::format(",[{},{},{},{},{},{},{},{}]",
            item.color.multiplier[0], item.color.multiplier[1], item.color.multiplier[2], item.color.multiplier[3],
            item.color.addition[0], item.color.addition[1], item.color.addition[2], item.color.addition[3]);
    else if (!item.filters.empty() || item.blend > 1 || item.ratio || !item.clip_actions.empty() || !item.metadata.empty())
        text += ",null";
    if (!item.filters.empty() || item.blend > 1 || item.ratio || !item.clip_actions.empty() || !item.metadata.empty())
        text += ",[" + item.filters + "]," + json_string(blend_name(item.blend));
    if (item.ratio || !item.clip_actions.empty() || !item.metadata.empty())
        text += ',' + std::to_string(item.ratio);
    if (!item.clip_actions.empty())
    {
        text += ",[";
        bool comma = false;
        for (const auto& [flags, key, action] : item.clip_actions)
        {
            if (std::exchange(comma, true))
                text += ',';
            text += std::format("[{},{},{}]", flags, key, action);
        }
        text += ']';
    }
    if (!item.metadata.empty())
    {
        if (item.clip_actions.empty())
            text += ",null";
        text += ',' + json_string(encode_base64(item.metadata));
    }
    text += ']';
}

template<class Range, class Emit>
void array_json(std::string& text, const Range& values, Emit emit)
{
    text += '[';
    bool comma = false;
    for (const auto& value : values)
    {
        if (std::exchange(comma, true))
            text += ',';
        emit(text, value);
    }
    text += ']';
}

void merge_frame_action(const Movie& movie, std::size_t index, std::string& code, ExportReport& report, WasmProgram* wasm)
{
    try { code += frame_action(movie.data(index), wasm); }
    catch (const std::exception& error)
    {
        omission(report, std::format("Script du tag {} : {}", index, error.what()));
    }
}

std::string store_action(std::vector<std::string>& actions, std::string code)
{
    if (code.empty())
        return "null";
    actions.push_back("clip => {\n" + code + "}");
    return std::to_string(actions.size() - 1);
}

void read_clip_actions(Instance& item, ByteView payload, unsigned version, std::size_t tag,
    std::vector<std::string>& actions, ExportReport& report, WasmProgram* wasm)
{
    item.clip_actions.clear();
    for (const auto& [events, key, bytes] : script::avm1_clip_actions(payload, version))
    {
        if (events & ~0x7feffu)
            omission(report, std::format("Placement {} : événements AVM1 non convertis (0x{:X}).", tag, events & ~0x7feffu));
        if (!(events & 0x7feffu))
            continue;
        try
        {
            auto code = frame_action(bytes, wasm);
            if (code.empty())
                continue;
            item.clip_actions.push_back({events & 0x7feffu, key, static_cast<unsigned>(actions.size())});
            store_action(actions, std::move(code));
        }
        catch (const std::exception& error)
        {
            omission(report, std::format("Placement {} : {}", tag, error.what()));
        }
    }
}

std::string buttons_json(const Movie& movie, std::size_t index, std::vector<std::string>& actions, ExportReport& report, WasmProgram* wasm)
{
    const auto modern = movie.tags()[index].code == 34;
    Reader input(movie.data(index));
    input.skip(2);
    unsigned offset = 0;
    if (modern)
    {
        input.skip(1);
        offset = input.u16();
    }
    std::array<std::map<unsigned, Instance>, 4> states;
    while (const auto flags = input.u8())
    {
        Instance item;
        item.id = input.u16();
        item.placed = 1;
        const auto depth = input.u16();
        item.transform = position(read_matrix(input));
        if (modern)
        {
            item.color = read_color_transform(input, true);
            item.opacity = item.color.opacity();
            bool omitted = false;
            if (flags & 16)
                item.filters = read_filters(input, &omitted);
            if (flags & 32)
            {
                item.blend = input.u8();
                omitted |= item.blend > 1 && blend_name(item.blend).empty();
            }
            if (omitted)
                omission(report, std::format("Bouton {} : filtre ou mode de fusion à porter.", index));
        }
        for (unsigned state = 0; state < states.size(); ++state)
            if (flags & (1u << state))
                states[state][depth] = item;
    }
    std::array<std::string, 8> handlers;
    std::map<unsigned, std::string> keys;
    if (!modern)
    {
        try { handlers[0] = frame_action(input.take(input.remaining()), wasm); }
        catch (const std::exception& error) { omission(report, std::format("Bouton {} : {}", index, error.what())); }
    }
    else if (offset)
    {
        // The offset is relative to the start of the ActionOffset field.
        if (3 + offset >= movie.data(index).size())
            throw std::runtime_error("Position des événements de bouton hors limites.");
        Reader events(movie.data(index).subspan(3 + offset));
        for (unsigned count = 0;; ++count)
        {
            if (count >= 1024)
                throw std::runtime_error("Trop d’événements dans le bouton.");
            const auto size = events.u16();
            if (size && size < 4)
                throw std::runtime_error("Taille d’événement SWF invalide.");
            Reader event(events.take(size ? size - 2 : events.remaining()));
            const auto flags = event.u8();
            const auto key = event.u8();
            try
            {
                const auto code = frame_action(event.take(event.remaining()), wasm);
                constexpr std::array<std::uint8_t, 8> supported{8, 4, 1, 2, 64, 16, 32, 128};
                for (std::size_t i = 0; i < supported.size(); ++i)
                    if (flags & supported[i])
                        handlers[i] += code;
                if (key & 1)
                    handlers[4] += code;
                if (key >> 1)
                    keys[key >> 1] += code;
            }
            catch (const std::exception& error)
            {
                omission(report, std::format("Bouton {} : {}", index, error.what()));
            }
            if (!size)
                break;
        }
    }
    std::string json = "{\"states\":";
    array_json(json, states, [](std::string& output, const auto& state)
    {
        array_json(output, state, [](std::string& result, const auto& layer)
        {
            item_json(result, layer.first, layer.second);
        });
    });
    json += ",\"handlers\":";
    array_json(json, handlers, [&](std::string& output, const std::string& handler)
    {
        output += store_action(actions, handler);
    });
    json += ",\"keys\":{";
    bool comma = false;
    for (const auto& [key, code] : keys)
    {
        if (std::exchange(comma, true)) json += ',';
        json += json_string(std::to_string(key)) + ':' + store_action(actions, code);
    }
    return json + "}}";
}

std::string timeline_json(const Movie& movie, std::optional<std::size_t> sprite, std::vector<std::string>& actions,
    ExportReport& report, const std::set<unsigned>& visual, const ScriptAsset* script, const std::filesystem::path& destination,
    std::map<unsigned, std::set<unsigned>>& morph_ratios, WasmProgram* wasm)
{
    Display display, previous;
    std::string frames = "[";
    std::map<std::string, unsigned> labels;
    std::map<unsigned, std::string> scene_offsets;
    std::map<unsigned, std::vector<std::string>> frame_labels;
    const auto add_label = [&](std::string name, unsigned at)
    {
        labels.insert_or_assign(name, at);
        auto& current = frame_labels[at];
        if (std::ranges::find(current, name) == current.end())
            current.push_back(std::move(name));
    };
    std::string action;
    struct SoundEvent
    {
        std::array<unsigned, 6> settings;
        std::vector<std::array<unsigned, 3>> envelope;
    };
    std::vector<SoundEvent> sounds;
    struct Stream
    {
        unsigned settings{}, first{}, last{};
        std::optional<std::size_t> tag;
        double offset{};
        Bytes samples;
    };
    Stream stream;
    std::string tracks = "[";
    const auto save_stream = [&]
    {
        if (stream.samples.empty())
            return;
        const auto mp3 = stream.settings >> 4 == 2;
        const auto filename = std::format("stream-{}{}", *stream.tag, mp3 ? ".mp3" : ".wav");
        if (mp3)
            write_file(destination / "assets" / filename, stream.samples);
        else
            write_file(destination / "assets" / filename, pcm_audio(stream.settings, stream.samples).bytes);
        ++report.files;
        if (tracks.size() > 1)
            tracks += ',';
        tracks += std::format("[{},{},{},{:g}]", stream.first, stream.last, json_string("assets/" + filename), stream.offset);
    };
    std::set<unsigned> unsupported;
    unsigned frame = 1;
    const auto flush = [&]
    {
        if (frame > 1)
            frames += ',';
        frames += "[[";
        bool comma = false;
        for (const auto& [depth, item] : display.layers)
        {
            const auto old = previous.layers.find(depth);
            if (old != previous.layers.end() && old->second == item)
                continue;
            if (std::exchange(comma, true))
                frames += ',';
            item_json(frames, depth, item);
            if (item.ratio)
                if (const auto index = movie.character(item.id))
                {
                    const auto code = movie.tags()[*index].code;
                    if (code == 46 || code == 84)
                        morph_ratios[item.id].insert(item.ratio);
                }
            if (!visual.contains(item.id))
                unsupported.insert(item.id);
        }
        frames += "],[";
        comma = false;
        for (const auto& [depth, item] : previous.layers)
            if (!display.layers.contains(depth))
            {
                if (std::exchange(comma, true))
                    frames += ',';
                frames += std::to_string(depth);
            }
        frames += "],";
        if (display.background != previous.background && display.background)
        {
            const auto& color = *display.background;
            frames += std::format("\"#{:02x}{:02x}{:02x}\"", color[0], color[1], color[2]);
        }
        else
            frames += "null";
        frames += ',' + store_action(actions, std::exchange(action, {})) + ',';
        array_json(frames, sounds, [](std::string& text, const auto& sound)
        {
            const auto number = [](std::string& output, unsigned value) { output += std::to_string(value); };
            array_json(text, sound.settings, number);
            if (!sound.envelope.empty())
            {
                text.back() = ',';
                array_json(text, sound.envelope, [&](std::string& output, const auto& point)
                {
                    array_json(output, point, number);
                });
                text += ']';
            }
        });
        frames += ']';
        sounds.clear();
        previous = display;
        ++frame;
        if (frames.size() > 64 * 1024 * 1024)
            throw std::runtime_error("Timeline HTML5 supérieure à 64 Mio.");
    };
    for (std::size_t i = sprite ? *sprite + 1 : 0; i < movie.tags().size(); i = movie.tags()[i].next_sibling)
    {
        const auto tag = movie.tags()[i].code;
        if (!tag)
            break;
        if (tag == 1)
        {
            flush();
            continue;
        }
        try
        {
            Reader input(movie.data(i));
            switch (tag)
            {
            case 4: case 26: case 70: case 94:
            {
                bool omitted = false;
                ByteView clip_events;
                const auto flags = input.u8();
                if (tag != 4 && (flags & 128))
                {
                    if (tag == 70 || tag == 94)
                        input.skip(1);
                    const auto depth = input.u16();
                    place_object(display, tag, movie.data(i), frame, &omitted, &clip_events);
                    if (const auto placed = display.layers.find(depth); placed != display.layers.end())
                        read_clip_actions(placed->second, clip_events, movie.header().version, i, actions, report, wasm);
                }
                else
                    place_object(display, tag, movie.data(i), frame, &omitted);
                if (omitted)
                    omission(report, std::format("Placement {} : filtre, mode de fusion ou fond opaque à porter.", i));
                break;
            }
            case 5: case 28:
                if (tag == 5)
                    input.skip(2);
                display.layers.erase(input.u16());
                break;
            case 9: display.background = {input.u8(), input.u8(), input.u8()}; break;
            case 12: merge_frame_action(movie, i, action, report, wasm); break;
            case 15:
            {
                const auto id = input.u16();
                const auto flags = input.u8();
                const auto from = flags & 1 ? input.u32() : 0u;
                const auto to = flags & 2 ? input.u32() : 0u;
                const auto loops = flags & 4 ? input.u16() : 1u;
                SoundEvent event{{id, from, to, loops, bool(flags & 16), bool(flags & 32)}, {}};
                if (flags & 8)
                {
                    const auto points = input.u8();
                    event.envelope.reserve(points);
                    for (unsigned point = 0; point < points; ++point)
                        event.envelope.push_back({input.u32(), input.u16(), input.u16()});
                }
                sounds.push_back(std::move(event));
                break;
            }
            case 43:
                add_label(input.cstring(), frame);
                break;
            case 86:
            {
                for (const bool scenes : {true, false})
                {
                    const auto count = input.v32();
                    if (count > input.remaining() / 2)
                        throw std::runtime_error("Nombre d’étiquettes de la timeline invalide.");
                    for (unsigned entry = 0; entry < count; ++entry)
                    {
                        const auto position = input.v32();
                        auto name = input.cstring();
                        if (position < 65535)
                        {
                            if (scenes)
                                scene_offsets.insert_or_assign(position, std::move(name));
                            else
                                add_label(std::move(name), position + 1);
                        }
                    }
                }
                break;
            }
            case 18: case 45:
                save_stream();
                stream = {};
                input.skip(1);
                stream.tag = i;
                stream.settings = input.u8();
                input.skip(2);
                if (const auto codec = stream.settings >> 4; codec != 0 && codec != 2 && codec != 3)
                    omission(report, std::format("Tag {} : codec de streaming {} à porter.", i, codec));
                break;
            case 19:
            {
                if (!stream.tag)
                    break;
                const auto codec = stream.settings >> 4;
                if (codec != 0 && codec != 2 && codec != 3)
                    break;
                if (codec == 2)
                {
                    input.skip(2);
                    const auto skip = std::bit_cast<std::int16_t>(input.u16());
                    constexpr unsigned rates[]{5512, 11025, 22050, 44100};
                    if (!stream.first)
                        stream.offset = static_cast<double>(skip) / rates[(stream.settings >> 2) & 3];
                }
                const auto bytes = input.take(input.remaining());
                if (!bytes.empty())
                {
                    if (bytes.size() > 64 * 1024 * 1024 - stream.samples.size())
                        throw std::runtime_error("Piste audio supérieure à 64 Mio.");
                    if (!stream.first)
                        stream.first = frame;
                    stream.last = frame;
                    append(stream.samples, bytes);
                }
                break;
            }
            case 89:
                omission(report, std::format("Tag {} : lecture audio nommée à porter.", i));
                break;
            default: break;
            }
        }
        catch (const std::exception& error) { omission(report, std::format("Timeline, tag {} : {}", i, error.what())); }
    }
    try { save_stream(); }
    catch (const std::exception& error) { omission(report, std::format("Piste audio {} : {}", stream.tag.value_or(0), error.what())); }
    if (frame == 1)
        flush();
    for (const auto id : unsupported)
        omission(report, std::format("Ressource #{} : aucun visuel converti dans cette timeline.", id));
    std::string label_json = "{";
    for (const auto& [name, number] : labels)
    {
        if (label_json.size() > 1)
            label_json += ',';
        label_json += json_string(name) + ':' + std::to_string(number);
    }
    const auto legacy = script ? store_action(actions, script->legacy_initializer) : "null";
    std::string scene_json;
    if (!scene_offsets.empty())
    {
        scene_json += ",\"scenes\":[";
        bool comma = false;
        for (const auto& [offset, name] : scene_offsets)
        {
            if (offset >= frame - 1) break;
            if (std::exchange(comma, true)) scene_json += ',';
            scene_json += '[' + std::to_string(offset) + ',' + json_string(name) + ']';
        }
        scene_json += ']';
    }
    if (!frame_labels.empty())
    {
        scene_json += ",\"frameLabels\":[";
        bool comma = false;
        for (const auto& [at, names] : frame_labels)
        {
            if (at >= frame) break;
            for (const auto& name : names)
            {
                if (std::exchange(comma, true)) scene_json += ',';
                scene_json += '[' + std::to_string(at) + ',' + json_string(name) + ']';
            }
        }
        scene_json += ']';
    }
    return "{\"frames\":" + frames + "],\"labels\":" + label_json + '}' + scene_json + ",\"legacyInitialize\":" + legacy +
        ",\"type\":" + (script && !script->type.empty() ? json_string(script->type) : "null") +
        ",\"streams\":" + tracks + "]}";
}
}

static std::string solid_color_property(const ShapeDrawing& drawing)
{
    unsigned fill = 0;
    for (const auto& edge : drawing.edges)
    {
        if (edge.stroke)
            return {};
        if (edge.fill0 == edge.fill1)
            continue;
        if (edge.fill0 && edge.fill1)
            return {};
        const auto side = edge.fill0 ? edge.fill0 : edge.fill1;
        if (fill && side != fill)
            return {};
        fill = side;
    }
    if (!fill)
        return {};
    const auto& paint = drawing.fills.at(fill);
    if (paint.type || paint.color[3] != 255)
        return {};
    return std::format(",\"solidColor\":{}", (paint.color[0] << 16) | (paint.color[1] << 8) | paint.color[2]);
}

std::string export_timeline(const Movie& movie, const std::filesystem::path& destination, ExportReport& report,
    std::vector<std::string>& actions, const std::map<unsigned, ScriptAsset>& scripts,
    const std::function<std::string(const Asset&)>& share_visual, const std::function<void(unsigned)>& progress, WasmProgram* wasm)
{
    std::filesystem::create_directories(destination / "assets");
    std::string assets = "{", audios = "{", audio_timing = "{", buttons = "{", clips = "{", binary = "{";
    std::map<unsigned, FontPreview> static_text_fonts;
    std::set<unsigned> visual;
    std::vector<std::pair<unsigned, std::size_t>> sprites;
    const auto entry = [](std::string& object, unsigned id, std::string value)
    {
        if (object.size() > 1)
            object += ',';
        object += json_string(std::to_string(id)) + ':' + value;
    };
    std::map<unsigned, std::set<unsigned>> morph_ratios;
    unsigned notified = 0;
    for (std::size_t index = 0; index < movie.tags().size(); ++index)
    {
        if (progress)
        {
            const auto percent = static_cast<unsigned>(index * 75 / movie.tags().size());
            if (percent > notified) progress(notified = percent);
        }
        const auto& tag = movie.tags()[index];
        if (!tag.character_id || movie.character(*tag.character_id) != index)
            continue;
        const auto id = *tag.character_id;
        try
        {
            if (tag.code == 39)
            {
                visual.insert(id);
                sprites.emplace_back(id, index);
                continue;
            }
            if (tag.code == 7 || tag.code == 34)
            {
                auto button = buttons_json(movie, index, actions, report, wasm);
                if (const auto script = scripts.find(id); script != scripts.end() && !script->second.type.empty())
                {
                    button.pop_back();
                    button += ",\"type\":" + json_string(script->second.type) + '}';
                }
                entry(buttons, id, std::move(button));
                visual.insert(id);
                continue;
            }
            if (tag.code == 37)
            {
                entry(assets, id, text_field_json(movie, index));
                visual.insert(id);
                continue;
            }
            std::string solid_color, paths, static_text;
            std::optional<Asset> asset;
            if (is_editable_shape(tag.code))
            {
                const auto drawing = read_shape_drawing(tag.code, movie.data(index));
                solid_color = solid_color_property(drawing);
                asset = shape_svg(drawing, &movie, &paths);
            }
            else if (tag.code == 11 || tag.code == 33)
                asset = web_static_text(movie, index, static_text_fonts, static_text);
            else
                asset = extract(movie, index);
            if (!asset && (tag.code == 10 || tag.code == 48 || tag.code == 75))
            {
                if (tag.code != 10)
                {
                    Reader font(movie.data(index));
                    font.skip(4);
                    font.skip(font.u8());
                    if (!font.u16())
                        continue;
                }
                asset = font_svg(movie, index);
            }
            if (!asset)
            {
                if (tag.category == Category::sounds || tag.category == Category::shapes || tag.code == 60)
                    omission(report, std::format("Ressource #{} ({}) à porter.", id, tag_name(tag.code)));
                continue;
            }
            const auto file = std::format(L"asset-{}{}", id, asset->extension);
            const auto displayed = tag.category == Category::shapes || tag.category == Category::images ||
                tag.code == 11 || tag.code == 33;
            std::string path;
            if (displayed && share_visual)
                path = share_visual(*asset);
            else
            {
                write_file(destination / "assets" / file, asset->bytes);
                ++report.files;
                path = "assets/" + std::filesystem::path(file).generic_string();
            }
            if (tag.code == 14)
            {
                entry(audios, id, json_string(path));
                Reader input(movie.data(index));
                input.skip(2);
                const auto flags = input.u8();
                const auto samples = input.u32();
                constexpr unsigned rates[]{5512, 11025, 22050, 44100};
                const auto priming = flags >> 4 == 2 ? static_cast<std::int16_t>(input.u16()) : 0;
                entry(audio_timing, id, std::format("[{},{},{}]", rates[(flags >> 2) & 3], samples, priming));
            }
            else if (tag.code == 87)
            {
                if (const auto script = scripts.find(id); script != scripts.end() && !script->second.type.empty())
                    entry(binary, id, std::format("{{\"url\":{},\"type\":{}}}", json_string(path), json_string(script->second.type)));
            }
            else if (displayed)
            {
                std::string view;
                if (tag.category == Category::images)
                {
                    const auto [width, height] = bitmap_dimensions(*asset);
                    view = std::format(",\"bounds\":[0,0,{},{}]", width * 20u, height * 20u);
                }
                else
                {
                    Reader input(movie.data(index));
                    input.skip(2);
                    BitReader box(input);
                    const auto width = box.unsigned_bits(5);
                    const auto x1 = box.signed_bits(width), x2 = box.signed_bits(width);
                    const auto y1 = box.signed_bits(width), y2 = box.signed_bits(width);
                    view = std::format(",\"bounds\":[{},{},{},{}]", x1, y1,
                        std::max<std::int64_t>(20, std::int64_t{x2} - x1), std::max<std::int64_t>(20, std::int64_t{y2} - y1));
                }
                std::string type;
                if (tag.category == Category::images)
                    if (const auto found = scripts.find(id); found != scripts.end() && !found->second.type.empty())
                        type = ",\"type\":" + json_string(found->second.type);
                if (!static_text.empty())
                    view += ",\"staticText\":" + static_text;
                entry(assets, id, "{\"url\":" + json_string(path) + view + type + solid_color + paths + '}');
                visual.insert(id);
            }
        }
        catch (const std::exception& error) { omission(report, std::format("Ressource #{} : {}", id, error.what())); }
    }
    const auto add_timeline = [&](unsigned id, std::optional<std::size_t> sprite)
    {
        const auto script = scripts.find(id);
        entry(clips, id, timeline_json(movie, sprite, actions, report, visual,
            script == scripts.end() ? nullptr : &script->second, destination, morph_ratios, wasm));
    };
    add_timeline(0, {});
    std::size_t visited = 0;
    for (const auto& [id, index] : sprites)
    {
        add_timeline(id, index);
        if (progress)
        {
            const auto percent = 75u + static_cast<unsigned>(++visited * 20 / sprites.size());
            if (percent > notified) progress(notified = percent);
        }
    }
    for (const auto& [id, ratios] : morph_ratios)
    {
        const auto index = *movie.character(id);
        for (const auto ratio : ratios)
            try
            {
                const auto drawing = read_morph_drawing(movie.tags()[index].code, movie.data(index), ratio);
                std::string paths;
                const auto asset = shape_svg(drawing, &movie, &paths);
                const auto key = std::format("{}@{}", id, ratio);
                auto path = "assets/asset-" + key + ".svg";
                if (share_visual)
                    path = share_visual(asset);
                else
                {
                    write_file(destination / path, asset.bytes);
                    ++report.files;
                }
                const auto& [x1, x2, y1, y2] = drawing.bounds;
                assets += ',' + json_string(key) + std::format(":{{\"url\":{},\"bounds\":[{},{},{},{}]{}}}",
                    json_string(path), x1, y1, std::max<std::int64_t>(20, std::int64_t{x2} - x1),
                    std::max<std::int64_t>(20, std::int64_t{y2} - y1), solid_color_property(drawing) + paths);
            }
            catch (const std::exception& error)
            {
                omission(report, std::format("Forme interpolée #{} (ratio {}) : {}.", id, ratio, error.what()));
            }
    }
    std::map<std::string, unsigned> exports;
    for (std::size_t i = 0; i < movie.tags().size(); ++i)
        if (movie.tags()[i].code == 56)
        {
            try
            {
                Reader input(movie.data(i));
                const auto count = input.u16();
                for (unsigned symbol = 0; symbol < count; ++symbol)
                {
                    const auto id = input.u16();
                    exports.try_emplace(input.cstring(), id);
                }
            }
            catch (const std::runtime_error& error)
            {
                omission(report, std::format("ExportAssets {} : {}", i, error.what()));
            }
        }
    std::string legacy_symbols = "{";
    for (const auto& [name, id] : exports)
    {
        if (legacy_symbols.size() > 1) legacy_symbols += ',';
        legacy_symbols += json_string(name) + ':' + std::to_string(id);
    }
    const auto& h = movie.header();
    return std::format("{{\"fps\":{:g},\"viewBox\":[{},{},{},{}],\"assets\":{},\"audio\":{},\"audioTiming\":{},\"buttons\":{},\"clips\":{},\"binary\":{},\"legacySymbols\":{},\"byteSize\":{}}}",
        playback_fps(movie), h.left, h.top, std::max<std::int64_t>(20, std::int64_t{h.right} - h.left),
        std::max<std::int64_t>(20, std::int64_t{h.bottom} - h.top), assets + '}', audios + '}', audio_timing + '}', buttons + '}',
        clips + '}', binary + '}', legacy_symbols + '}', h.expanded_size);
}
}
}
