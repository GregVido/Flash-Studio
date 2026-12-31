#include "UiStyle.hpp"
#include "../FlashCore/ResourceEditing.hpp"
#include "../FlashCore/ShapeEditing.hpp"
#include "../FlashCore/TimelineData.hpp"

#include <cmath>
#include <set>
#include <winrt/Windows.Security.Cryptography.h>
#include <winrt/Windows.Storage.Streams.h>
#include <winrt/Microsoft.Web.WebView2.Core.h>
#include <winrt/Microsoft.UI.Xaml.Media.Imaging.h>

namespace studio
{
using namespace ui;
using namespace Windows::Data::Json;
using namespace Microsoft::Web::WebView2::Core;

namespace
{
constexpr std::wstring_view host = L"vector.flashstudio.local";
constexpr std::wstring_view url = L"https://vector.flashstudio.local/shape-editor.html";
constexpr std::wstring_view timeline_url = L"https://vector.flashstudio.local/timeline-editor.html";

// SWF has no authoring records for folders, guide paths or easing handles.
// Keep them with the local document settings, never among playable tags.
std::filesystem::path design_file(const std::filesystem::path& path, unsigned id)
{
    return settings_path(std::format(L"timelines/{:016x}-{}.json",
        std::hash<std::wstring>{}(path.lexically_normal().native()), id));
}

void shape_caption_theme(const Window& window)
{
    const auto caption = window.AppWindow().TitleBar();
    caption.ButtonForegroundColor(color(primary));
    caption.ButtonInactiveForegroundColor(color(secondary));
    caption.ButtonBackgroundColor(Windows::UI::Color{});
    caption.ButtonInactiveBackgroundColor(Windows::UI::Color{});
    caption.ButtonHoverForegroundColor(color(primary));
    caption.ButtonHoverBackgroundColor(color(surface));
}

void number(const JsonObject& object, std::wstring_view key, double value)
{
    object.SetNamedValue(hstring(key), JsonValue::CreateNumberValue(value));
}

void text(const JsonObject& object, std::wstring_view key, std::wstring_view value)
{
    object.SetNamedValue(hstring(key), JsonValue::CreateStringValue(hstring(value)));
}

JsonArray numbers(std::initializer_list<double> values)
{
    JsonArray result;
    for (const auto value : values)
        result.Append(JsonValue::CreateNumberValue(value));
    return result;
}

JsonArray timeline_tracks(const flash::Movie& movie, std::optional<std::size_t> tag)
{
    using Kind = flash::timeline::Track::Kind;
    JsonArray tracks;
    for (const auto& track : flash::timeline::tracks(movie, tag))
    {
        JsonObject row;
        text(row, L"kind", track.kind == Kind::layer ? L"layer" : track.kind == Kind::labels ? L"labels" :
            track.kind == Kind::sound ? L"sound" : L"actions");
        number(row, L"depth", track.depth);
        JsonArray keys;
        for (const auto& key : track.keys)
        {
            auto cell = numbers({double(key.frame), double(key.id), double(unsigned(key.mask) | (unsigned(key.hidden) << 1))});
            cell.Append(JsonValue::CreateStringValue(widen(key.name)));
            if (track.kind == Kind::layer && key.id)
            {
                const auto& p = key.transform;
                cell.Append(numbers({p.a, p.b, p.c, p.d, double(p.x), double(p.y)}));
                cell.Append(JsonValue::CreateNumberValue(key.clip_end));
                cell.Append(JsonValue::CreateNumberValue(key.ratio));
                if (key.blend > 1 || key.color != flash::timeline::ColorTransform{} || (key.filters && key.filters->size() > 1))
                {
                    JsonObject fx;
                    number(fx, L"blend", key.blend ? key.blend : 1);
                    JsonArray channels;
                    for (int v : key.color.multiplier) channels.Append(JsonValue::CreateNumberValue(v));
                    for (int v : key.color.addition) channels.Append(JsonValue::CreateNumberValue(v));
                    fx.SetNamedValue(L"color", channels);
                    if (key.filters) text(fx, L"filters", widen(flash::encode_base64(*key.filters)));
                    cell.Append(fx);
                }
            }
            keys.Append(cell);
        }
        row.SetNamedValue(L"keys", keys);
        tracks.Append(row);
    }
    return tracks;
}

JsonArray point(flash::ShapePoint value) { return numbers({double(value.x), double(value.y)}); }
JsonArray color_value(const flash::ShapeColor& color) { return numbers({double(color[0]), double(color[1]), double(color[2]), double(color[3])}); }

JsonObject paint_value(const flash::ShapePaint& paint)
{
    JsonObject result;
    number(result, L"type", paint.type);
    result.SetNamedValue(L"color", color_value(paint.color));
    result.SetNamedValue(L"matrix", numbers({paint.matrix.scale_x, paint.matrix.skew_y, paint.matrix.skew_x, paint.matrix.scale_y,
        double(paint.matrix.x), double(paint.matrix.y)}));
    number(result, L"flags", paint.gradient_flags);
    number(result, L"focal", paint.focal);
    number(result, L"bitmap", paint.bitmap);
    JsonArray stops;
    for (const auto& stop : paint.stops)
    {
        JsonObject value;
        number(value, L"ratio", stop.ratio);
        value.SetNamedValue(L"color", color_value(stop.color));
        stops.Append(value);
    }
    result.SetNamedValue(L"stops", stops);
    return result;
}

hstring serialize_drawing(const flash::Movie& movie, const flash::ShapeDrawing& drawing, std::wstring_view title, bool french)
{
    JsonObject result;
    text(result, L"action", L"open");
    text(result, L"locale", french ? L"fr" : L"en");
    text(result, L"title", title);
    number(result, L"version", drawing.version);
    number(result, L"flags", drawing.flags);
    const auto& b = drawing.bounds;
    result.SetNamedValue(L"bounds", numbers({double(b[0]), double(b[1]), double(b[2]), double(b[3])}));
    JsonArray fills, strokes, edges;
    std::set<unsigned> bitmaps;
    const auto collect_bitmap = [&](const flash::ShapePaint& paint)
    {
        if (paint.type >= 0x40 && paint.type <= 0x43)
            bitmaps.insert(paint.bitmap);
    };
    for (const auto& fill : drawing.fills)
    {
        fills.Append(paint_value(fill));
        collect_bitmap(fill);
    }
    for (const auto& line : drawing.strokes)
    {
        JsonObject value;
        number(value, L"width", line.width);
        number(value, L"flags", line.flags);
        number(value, L"miter", line.miter);
        value.SetNamedValue(L"paint", paint_value(line.paint));
        strokes.Append(value);
        collect_bitmap(line.paint);
    }
    for (const auto& edge : drawing.edges)
    {
        JsonArray value;
        value.Append(point(edge.from));
        value.Append(point(edge.to));
        if (edge.control)
            value.Append(point(*edge.control));
        else
            value.Append(JsonValue::CreateNullValue());
        for (const auto item : {edge.fill0, edge.fill1, edge.stroke, edge.layer})
            value.Append(JsonValue::CreateNumberValue(item));
        edges.Append(value);
    }
    JsonObject textures;
    std::size_t embedded_size = 0;
    for (unsigned bitmap : bitmaps)
        if (const auto index = movie.character(bitmap))
        {
            try
            {
                const auto source = flash::embedded_bitmap(movie, *index);
                if (source.data_uri.size() > 8 * 1024 * 1024 - embedded_size)
                    continue;
                embedded_size += source.data_uri.size();
                JsonObject value;
                text(value, L"src", widen(source.data_uri));
                number(value, L"width", source.width);
                number(value, L"height", source.height);
                textures.SetNamedValue(to_hstring(bitmap), value);
            }
            catch (const std::runtime_error&) {}
        }
    result.SetNamedValue(L"fills", fills);
    result.SetNamedValue(L"strokes", strokes);
    result.SetNamedValue(L"edges", edges);
    result.SetNamedValue(L"textures", textures);
    return result.Stringify();
}

[[noreturn]] void invalid_drawing()
{
    throw std::runtime_error("Les données du dessin sont invalides.");
}

int integer(double value, int minimum, int maximum)
{
    if (!(value >= minimum && value <= maximum) || std::trunc(value) != value)
        invalid_drawing();
    return static_cast<int>(value);
}

flash::ShapePoint read_point(const JsonArray& value)
{
    if (value.Size() != 2)
        invalid_drawing();
    constexpr auto limit = flash::shape_coordinate_limit;
    return {integer(value.GetNumberAt(0), -limit, limit), integer(value.GetNumberAt(1), -limit, limit)};
}

flash::ShapeColor read_color(const JsonArray& value)
{
    if (value.Size() != 4)
        invalid_drawing();
    flash::ShapeColor color{};
    for (unsigned i = 0; i < color.size(); ++i)
        color[i] = static_cast<std::uint8_t>(integer(value.GetNumberAt(i), 0, 255));
    return color;
}

flash::ShapePaint decode_paint(const JsonObject& value)
{
    flash::ShapePaint paint;
    paint.type = static_cast<std::uint8_t>(integer(value.GetNamedNumber(L"type"), 0, 255));
    paint.color = read_color(value.GetNamedArray(L"color"));
    paint.gradient_flags = static_cast<std::uint8_t>(integer(value.GetNamedNumber(L"flags"), 0, 240));
    paint.focal = static_cast<std::int16_t>(integer(value.GetNamedNumber(L"focal"), INT16_MIN, INT16_MAX));
    paint.bitmap = static_cast<std::uint16_t>(integer(value.GetNamedNumber(L"bitmap"), 0, UINT16_MAX));
    const auto matrix = value.GetNamedArray(L"matrix");
    if (matrix.Size() != 6)
        invalid_drawing();
    paint.matrix = {matrix.GetNumberAt(0), matrix.GetNumberAt(3), matrix.GetNumberAt(2), matrix.GetNumberAt(1),
        integer(matrix.GetNumberAt(4), -flash::shape_coordinate_limit, flash::shape_coordinate_limit),
        integer(matrix.GetNumberAt(5), -flash::shape_coordinate_limit, flash::shape_coordinate_limit)};
    const auto stops = value.GetNamedArray(L"stops");
    if (stops.Size() > 15)
        invalid_drawing();
    for (unsigned i = 0; i < stops.Size(); ++i)
    {
        const auto item = stops.GetObjectAt(i);
        const auto ratio = static_cast<std::uint8_t>(integer(item.GetNamedNumber(L"ratio"), 0, 255));
        if (!paint.stops.empty() && paint.stops.back().ratio > ratio)
            invalid_drawing();
        paint.stops.push_back({ratio, read_color(item.GetNamedArray(L"color"))});
    }
    return paint;
}

flash::ShapeDrawing decode_draft(const flash::Movie& movie, std::size_t index, const hstring& message)
{
    if (message.size() > 12 * 1024 * 1024)
        invalid_drawing();
    const auto meta = flash::read_shape_drawing(movie.tags()[index].code, movie.data(index));
    flash::ShapeDrawing draft;
    draft.version = meta.version;
    draft.character = meta.character;
    draft.flags = meta.flags;
    const auto data = JsonObject::Parse(message);
    const auto fills = data.GetNamedArray(L"fills"), strokes = data.GetNamedArray(L"strokes"), edges = data.GetNamedArray(L"edges");
    if (!fills.Size() || !strokes.Size() || fills.Size() > 65536 || strokes.Size() > 65536 || edges.Size() > flash::shape_edge_limit)
        invalid_drawing();
    draft.fills.reserve(fills.Size());
    draft.strokes.reserve(strokes.Size());
    draft.edges.reserve(edges.Size());
    for (unsigned i = 1; i < fills.Size(); ++i)
        draft.fills.push_back(decode_paint(fills.GetObjectAt(i)));
    for (unsigned i = 1; i < strokes.Size(); ++i)
    {
        const auto line = strokes.GetObjectAt(i);
        draft.strokes.push_back({
            static_cast<std::uint16_t>(integer(line.GetNamedNumber(L"width"), 0, UINT16_MAX)),
            static_cast<std::uint16_t>(integer(line.GetNamedNumber(L"flags"), 0, UINT16_MAX)),
            static_cast<std::uint16_t>(integer(line.GetNamedNumber(L"miter"), 0, UINT16_MAX)),
            decode_paint(line.GetNamedObject(L"paint"))});
    }
    for (const auto& value : edges)
    {
        const auto edge = value.GetArray();
        if (edge.Size() != 7)
            invalid_drawing();
        const auto control = edge.GetAt(2);
        draft.edges.push_back({
            read_point(edge.GetArrayAt(0)), read_point(edge.GetArrayAt(1)),
            control.ValueType() == JsonValueType::Null ? std::nullopt : std::optional{read_point(control.GetArray())},
            static_cast<unsigned>(integer(edge.GetNumberAt(3), 0, static_cast<int>(draft.fills.size() - 1))),
            static_cast<unsigned>(integer(edge.GetNumberAt(4), 0, static_cast<int>(draft.fills.size() - 1))),
            static_cast<unsigned>(integer(edge.GetNumberAt(5), 0, static_cast<int>(draft.strokes.size() - 1))),
            static_cast<unsigned>(integer(edge.GetNumberAt(6), 0, 65535))});
    }
    return draft;
}
}

static std::vector<flash::timeline::Retime> read_layout(const JsonArray& array)
{
    if (array.Size() > 100'000) invalid_drawing();
    std::vector<flash::timeline::Retime> changes;
    for (unsigned i = 0; i < array.Size(); ++i)
    {
        const auto value = array.GetObjectAt(i);
        changes.push_back({static_cast<unsigned>(integer(value.GetNamedNumber(L"depth"), 1, UINT16_MAX)),
            static_cast<unsigned>(integer(value.GetNamedNumber(L"from"), 0, UINT16_MAX)),
            static_cast<unsigned>(integer(value.GetNamedNumber(L"to"), 0, UINT16_MAX))});
    }
    return changes;
}

static void attach_design(const JsonObject& message, const std::filesystem::path& path, unsigned design_id, std::string design)
{
    try
    {
        if (design.empty() && !path.empty())
        {
            const auto file = design_file(path, design_id);
            if (std::filesystem::is_regular_file(file) && std::filesystem::file_size(file) <= 1024 * 1024)
            {
                const auto bytes = flash::read_file(file);
                design.assign(bytes.begin(), bytes.end());
            }
        }
        JsonObject saved;
        if (!design.empty() && JsonObject::TryParse(widen(design), saved))
            message.SetNamedValue(L"design", saved);
    }
    catch (const std::exception&) {}
}

// Tag offsets change whenever a placement or frame is inserted in another
// sprite. Always resolve the next symbol by character ID on the latest movie.
struct TimelineBatch
{
    std::shared_ptr<const flash::Movie> movie;
    std::vector<std::size_t> positions;
    std::map<unsigned, std::string> designs;
    bool removed_actions = false;
};

static std::optional<std::size_t> timeline_scope(const flash::Movie& movie, unsigned id)
{
    if (!id) return {};
    const auto tag = movie.character(id);
    if (!tag || (movie.tags()[*tag].code != 39 && !flash::is_button_tag(movie.tags()[*tag].code))) invalid_drawing();
    return tag;
}

// Text symbols are global resources, even when edited from a nested clip.
static void apply_texts(TimelineBatch& batch, const JsonObject& payload)
{
    auto& edited = batch.movie;
    const auto replacements = payload.GetNamedArray(L"texts", JsonArray());
    for (unsigned i = 0; i < replacements.Size(); ++i)
    {
        const auto item = replacements.GetObjectAt(i);
        const auto character = integer(item.GetNamedNumber(L"character"), 1, UINT16_MAX);
        const auto tag = edited->character(character);
        if (!tag)
            invalid_drawing();
        edited = std::make_shared<flash::Movie>(edited->replace_text(*tag, winrt::to_string(item.GetNamedString(L"text"))));
    }
}

static unsigned apply_timeline(TimelineBatch& batch, const JsonObject& payload, unsigned id,
    std::optional<unsigned> style_source = {})
{
    const auto movie = batch.movie;
    const auto scope = timeline_scope(*movie, id);
    const auto source = style_source ? timeline_scope(*movie, *style_source) : scope;
    std::shared_ptr<const flash::Movie> edited;
    std::vector<std::size_t> insertions, tag_positions;
    std::string design;
    unsigned target_frame;
    auto& removed_actions = batch.removed_actions;
    const auto existing = flash::timeline::edit_count(*movie, scope);
    const auto source_count = style_source ? flash::timeline::edit_count(*movie, source) : existing;
    if (payload.HasKey(L"design"))
    {
        design = winrt::to_string(payload.GetNamedObject(L"design").Stringify());
        if (design.size() > 1024 * 1024) invalid_drawing();
    }
    const auto changes = read_layout(payload.GetNamedArray(L"layout", JsonArray()));
    const auto added = static_cast<unsigned>(integer(payload.GetNamedNumber(L"added", 0), 0, UINT16_MAX - existing));
    if (scope && flash::is_button_tag(movie->tags()[*scope].code) && (added || !changes.empty()))
        invalid_drawing();
    const auto limit = existing + added;
    target_frame = static_cast<unsigned>(integer(payload.GetNamedNumber(L"frame"), 1, limit));
    const auto fields = payload.GetNamedArray(L"instances");
    const auto cue_values = payload.GetNamedArray(L"sounds", JsonArray());
    if (cue_values.Size() > 100'000)
        invalid_drawing();
    std::vector<flash::TimelineSound> cues;
    cues.reserve(cue_values.Size());
    for (unsigned index = 0; index < cue_values.Size(); ++index)
    {
        const auto cue = cue_values.GetObjectAt(index);
        cues.push_back({static_cast<unsigned>(integer(cue.GetNamedNumber(L"frame"), 1, limit)),
            static_cast<unsigned>(integer(cue.GetNamedNumber(L"character"), 1, UINT16_MAX)),
            static_cast<unsigned>(integer(cue.GetNamedNumber(L"loops", 1), 1, UINT16_MAX))});
    }
    if (fields.Size() > 100'000)
        invalid_drawing();
    std::vector<flash::SpriteInstanceEdit> instances;
    std::vector<flash::timeline::CopySource> copies;
    instances.reserve(fields.Size());
    for (unsigned i = 0; i < fields.Size(); ++i)
    {
        const auto item = fields.GetObjectAt(i);
        flash::SpriteInstanceEdit edit{
            static_cast<unsigned>(integer(item.GetNamedNumber(L"frame"), 1, limit)),
            static_cast<unsigned>(integer(item.GetNamedNumber(L"depth"), 1, UINT16_MAX))};
        if (item.HasKey(L"x"))
        {
            constexpr int coordinate_limit = 1 << 30;
            edit.position = std::array<std::int32_t, 2>{integer(item.GetNamedNumber(L"x"), -coordinate_limit, coordinate_limit - 1),
                integer(item.GetNamedNumber(L"y"), -coordinate_limit, coordinate_limit - 1)};
        }
        if (item.HasKey(L"name"))
            edit.name = winrt::to_string(item.GetNamedString(L"name"));
        if (item.HasKey(L"character"))
            edit.character = static_cast<unsigned>(integer(item.GetNamedNumber(L"character"), 1, UINT16_MAX));
        edit.remove = item.GetNamedBoolean(L"remove", false);
        edit.motion = item.GetNamedBoolean(L"motion", false);
        edit.replace = item.GetNamedBoolean(L"replace", false);
        if (item.HasKey(L"sourceFrame"))
            copies.push_back({static_cast<unsigned>(integer(item.GetNamedNumber(L"sourceFrame"), 1, source_count)),
                static_cast<unsigned>(integer(item.GetNamedNumber(L"sourceDepth"), 1, UINT16_MAX)), i});
        if (item.HasKey(L"target"))
            edit.morph_target = integer(item.GetNamedNumber(L"target"), 1, UINT16_MAX);
        if (item.HasKey(L"ratio"))
            edit.ratio = integer(item.GetNamedNumber(L"ratio"), 0, UINT16_MAX);
        if (item.HasKey(L"matrix"))
        {
            const auto matrix = item.GetNamedArray(L"matrix");
            if (matrix.Size() != 4)
                invalid_drawing();
            edit.matrix = {matrix.GetNumberAt(0), matrix.GetNumberAt(1), matrix.GetNumberAt(2), matrix.GetNumberAt(3)};
        }
        instances.push_back(std::move(edit));
    }

    edited = movie;
    flash::timeline::copy_styles(*edited, source, copies, instances);
    for (unsigned i = 0; i < fields.Size(); ++i)
    {
        const auto item = fields.GetObjectAt(i);
        if (!item.HasKey(L"effects")) continue;
        const auto fx = item.GetNamedObject(L"effects");
        const auto channels = fx.GetNamedArray(L"color");
        if (channels.Size() != 8) invalid_drawing();
        flash::timeline::ColorTransform color;
        for (unsigned j = 0; j < 4; ++j)
        {
            color.multiplier[j] = integer(channels.GetNumberAt(j), -16384, 16383);
            color.addition[j] = integer(channels.GetNumberAt(j + 4), -16384, 16383);
        }
        const auto filters = fx.GetNamedString(L"filters", L"AA==");
        if (filters.size() > 1'400'000) invalid_drawing();
        auto buffer = winrt::Windows::Security::Cryptography::CryptographicBuffer::DecodeFromBase64String(filters);
        flash::timeline::set_effects(instances[i], color, {buffer.data(), buffer.Length()},
            integer(fx.GetNamedNumber(L"blend"), 1, 14), movie->header().version);
    }
    if (style_source && scope && flash::is_button_tag(movie->tags()[*scope].code))
    {
        // Initialize Up, Over, Down and Hit with independent records. Further
        // edits to a state go through the ordinary button timeline.
        const auto count = instances.size();
        instances.reserve(count * 4);
        for (unsigned frame = 2; frame <= 4; ++frame)
            for (std::size_t i = 0; i < count; ++i)
            {
                instances.push_back(instances[i]);
                instances.back().frame = frame;
            }
    }
    std::vector<std::size_t> reordered;
    if (!changes.empty())
    {
        edited = std::make_shared<flash::Movie>(flash::timeline::retime(*edited, scope, changes, reordered));
        // A deleted placement may own an AVM1 clip action. Its script tab
        // must not be remapped to whichever tag now occupies the slot.
        if (std::ranges::any_of(changes, [](const auto& c) { return !c.from; }))
        {
            const auto& tags = movie->tags();
            const auto end = scope ? tags[*scope].next_sibling : tags.size();
            for (auto i = scope ? *scope + 1 : 0; i < end; i = tags[i].next_sibling)
                if ((tags[i].code == 26 || tags[i].code == 70 || tags[i].code == 94) &&
                    flash::has_avm1_actions(*movie, i) &&
                    (reordered[i] >= edited->tags().size() || !std::ranges::equal(movie->data(i), edited->data(reordered[i]))))
                {
                    removed_actions = true;
                    break;
                }
        }
    }
    const auto before_append = edited->tags().size();
    const auto prepared = flash::timeline::edit_count(*edited, scope);
    if (prepared > limit) invalid_drawing();
    if (prepared < limit)
    {
        auto result = flash::timeline::extend_motion(*edited, scope, limit - prepared, instances);
        insertions = std::move(result.insertions);
        edited = std::make_shared<flash::Movie>(std::move(result.movie));
    }
    if (!instances.empty() || !cues.empty())
    {
        edited = std::make_shared<flash::Movie>(flash::replace_timeline_frames(*edited, scope, instances, tag_positions, cues));
        if (!insertions.empty())
        {
            std::vector<std::size_t> combined(before_append);
            for (std::size_t index = 0; index < combined.size(); ++index)
            {
                const auto after_append = index + static_cast<std::size_t>(
                    std::ranges::upper_bound(insertions, index) - insertions.begin());
                combined[index] = tag_positions[after_append];
            }
            tag_positions = std::move(combined);
            insertions.clear();
        }
    }
    if (!reordered.empty())
    {
        for (auto& index : reordered)
            if (!tag_positions.empty()) index = tag_positions.at(index);
            else index += static_cast<std::size_t>(std::ranges::upper_bound(insertions, index) - insertions.begin());
        tag_positions = std::move(reordered);
        insertions.clear();
    }
    const auto order = payload.GetNamedArray(L"order", JsonArray());
    if (order.Size())
    {
        if (order.Size() > UINT16_MAX) invalid_drawing();
        std::vector<unsigned> depths;
        for (unsigned i = 0; i < order.Size(); ++i)
            depths.push_back(integer(order.GetNumberAt(i), 1, UINT16_MAX));
        auto symbol = scope;
        if (symbol && !tag_positions.empty()) symbol = tag_positions.at(*symbol);
        edited = std::make_shared<flash::Movie>(flash::timeline::reorder(*edited, symbol, depths));
    }
    const auto masks = payload.GetNamedArray(L"masks", JsonArray());
    if (masks.Size())
    {
        if (masks.Size() > UINT16_MAX) invalid_drawing();
        std::vector<flash::timeline::Mask> clips;
        for (unsigned i = 0; i < masks.Size(); ++i)
        {
            auto mask = masks.GetObjectAt(i);
            clips.push_back({static_cast<unsigned>(integer(mask.GetNamedNumber(L"depth"), 1, UINT16_MAX)),
                static_cast<unsigned>(integer(mask.GetNamedNumber(L"end"), 0, UINT16_MAX))});
        }
        auto symbol = scope;
        if (symbol && !tag_positions.empty()) symbol = tag_positions.at(*symbol);
        edited = std::make_shared<flash::Movie>(flash::timeline::set_masks(*edited, symbol, clips));
    }
    if (!insertions.empty() || !tag_positions.empty())
    {
        if (batch.positions.empty())
        {
            batch.positions.resize(movie->tags().size());
            for (std::size_t i = 0; i < batch.positions.size(); ++i) batch.positions[i] = i;
        }
        for (auto& index : batch.positions)
        {
            if (!tag_positions.empty()) index = tag_positions.at(index);
            else index += static_cast<std::size_t>(std::ranges::upper_bound(insertions, index) - insertions.begin());
        }
    }
    if (!design.empty()) batch.designs[id] = std::move(design);
    batch.movie = std::move(edited);
    return target_frame;
}

using SymbolCopies = std::map<unsigned, std::shared_ptr<const flash::SymbolCopy>>;

static void apply_definitions(TimelineBatch& batch, const JsonArray& definitions, SymbolCopies& copies)
{
    if (!definitions.Size()) return;
    if (definitions.Size() > UINT16_MAX) invalid_drawing();
    std::vector<flash::SymbolDraft> drafts;
    for (unsigned i = 0; i < definitions.Size(); ++i)
    {
        const auto def = definitions.GetObjectAt(i);
        drafts.push_back({static_cast<unsigned>(integer(def.GetNamedNumber(L"id"), 1, UINT16_MAX)),
            winrt::to_string(def.GetNamedString(L"name")), def.GetNamedBoolean(L"button")});
        if (def.HasKey(L"copyOf"))
        {
            const auto source = static_cast<unsigned>(integer(def.GetNamedNumber(L"copyOf"), 1, UINT16_MAX));
            const auto id = drafts.back().id;
            // Freeze the source once. Rebuilding the preview, or editing the
            // original shape later, must not change its independent duplicate.
            if (!copies.contains(id))
                copies[id] = copies.contains(source) ? copies.at(source) : flash::copy_symbol(*batch.movie, source);
            drafts.back().copy = copies.at(id);
        }
    }
    // Reserve all draft IDs before bitmap and morph conversion allocates
    // additional definitions. Only the original root End tag shifts here.
    const auto original = batch.movie->tags().size();
    batch.movie = std::make_shared<flash::Movie>(flash::declare_symbols(*batch.movie, drafts));
    batch.positions.resize(original);
    for (std::size_t i = 0; i < original; ++i) batch.positions[i] = i;
    batch.positions.back() = batch.movie->tags().size() - 1;
    for (unsigned i = 0; i < definitions.Size(); ++i)
    {
        const auto def = definitions.GetObjectAt(i);
        if (!drafts[i].copy)
        {
            const auto from = static_cast<unsigned>(integer(def.GetNamedNumber(L"source"), 0, UINT16_MAX));
            apply_timeline(batch, def, drafts[i].id, from);
        }
        // Replay the source's pending timeline at duplication time on the
        // fresh ID, before applying any edits made to the new symbol itself.
        const auto snapshots = def.GetNamedArray(L"snapshots", JsonArray());
        for (unsigned j = 0; j < snapshots.Size(); ++j)
            apply_timeline(batch, snapshots.GetObjectAt(j), drafts[i].id);
    }
}

struct Workspace::ShapeEdit
{
    std::shared_ptr<const flash::Movie> movie;
    std::shared_ptr<const flash::Movie> document_movie;
    // The preview contains inactive timelines only. The WebView overlays the
    // active timeline's own draft, including undo/redo, exactly once.
    std::shared_ptr<const flash::Movie> context;
    std::optional<std::size_t> context_tag;
    unsigned context_version{};
    std::filesystem::path path;
    std::map<unsigned, std::string> designs;
    std::weak_ptr<ShapeEdit> parent;
    SymbolCopies copies;
    TabViewItem document_tab{nullptr};
    std::optional<std::size_t> tag;
    Window window{nullptr};
    WebView2 web{nullptr};
    hstring initial;
    std::optional<unsigned> timeline_frame;
    unsigned revision{};
    std::vector<flash::timeline::Retime> layout;
    std::shared_ptr<const flash::Movie> preview;
    std::pair<unsigned, unsigned> morph_pair{};
    std::shared_ptr<const flash::Bytes> morph;
    bool rendering = false;
    bool saving = false;
    bool closed = false;
    bool dirty = false;
    bool drawing_changed = false;
    bool closing = false;

    void close()
    {
        if (window && !closed)
        {
            closing = true;
            window.Close();
        }
    }

    void feedback(std::wstring_view message, bool error = false) const
    {
        if (closed)
            return;
        try
        {
            JsonObject state;
            text(state, L"action", L"state");
            text(state, L"message", message);
            state.SetNamedValue(L"error", JsonValue::CreateBooleanValue(error));
            state.SetNamedValue(L"saving", JsonValue::CreateBooleanValue(saving));
            web.CoreWebView2().PostWebMessageAsJson(state.Stringify());
        }
        catch (const hresult_error&) {}
    }
};

void Workspace::close_shape_editor()
{
    if (const auto child = shape_child_) child->close();
    if (const auto session = shape_session_) session->close();
}

void Workspace::sync_shape_theme()
{
    for (const auto& session : {shape_session_, shape_child_})
    {
        if (!session || session->closed || !session->web)
            continue;
        try
        {
            if (const auto pane = session->window.Content().try_as<FrameworkElement>())
                pane.RequestedTheme(element_theme());
            shape_caption_theme(session->window);
            session->web.DefaultBackgroundColor(color(base));
            if (const auto web = session->web.CoreWebView2())
            {
                JsonObject message;
                text(message, L"action", L"theme");
                text(message, L"value", light_theme() ? L"light" : L"dark");
                web.PostWebMessageAsJson(message.Stringify());
            }
        }
        catch (const hresult_error&) {}
    }
}

bool Workspace::has_shape_draft() const
{
    return (shape_session_ && (shape_session_->dirty || shape_session_->drawing_changed)) ||
        (shape_child_ && shape_child_->dirty);
}
bool Workspace::shape_editor_for(std::size_t index) const
{
    return shape_session_ && shape_session_->document_tab == documents_[index].tab;
}

void Workspace::save_timeline_designs(const OpenDocument& document)
{
    if (document.path.empty()) return;
    try
    {
        for (const auto& [id, json] : document.timeline_designs)
        {
            const auto path = design_file(document.path, id);
            std::filesystem::create_directories(path.parent_path());
            flash::write_text(path, json);
        }
    }
    catch (const std::exception&) {} // A local preference cannot prevent SWF saving.
}

fire_and_forget Workspace::edit_shape(std::optional<unsigned> timeline_frame, bool main_stage,
    std::shared_ptr<ShapeEdit> parent, unsigned character)
{
    if (!parent && !can_edit()) co_return;
    if (closed_ || busy_ || source_session_ || (!parent && (!movie_ || !active_document_ ||
        (main_stage ? (!timeline_frame || mode_ != Mode::stage) : !selected_))) ||
        (parent && (parent != shape_session_ || parent->saving || parent->closed)))
        co_return;
    const auto movie = parent ? (parent->copies.contains(character) ? parent->context : parent->movie) : movie_;
    const auto tag = parent ? movie->character(character) : main_stage ? std::nullopt : timeline_frame ? frame_target() : selected_;
    const auto* resource = tag ? &movie->tags()[*tag] : nullptr;
    const bool button = resource && flash::is_button_tag(resource->code);
    if (timeline_frame ? (!button && (movie->header().version < 3 || (resource && resource->code != 39))) :
        (!resource || !flash::is_editable_shape(resource->code)))
        co_return;
    auto& active = parent ? shape_child_ : shape_session_;
    if (active)
    {
        if (active->window)
            active->window.Activate();
        co_return;
    }
    const auto lifetime = shared_from_this();
    auto session = std::make_shared<ShapeEdit>();
    session->movie = movie;
    session->parent = parent;
    session->document_movie = parent ? parent->document_movie : movie;
    session->document_tab = parent ? parent->document_tab : documents_[*active_document_].tab;
    session->tag = tag;
    session->context = movie;
    session->context_tag = tag;
    session->path = file_;
    session->timeline_frame = timeline_frame;
    const unsigned design_id = resource ? resource->character_id.value_or(0) : 0;
    const auto path = file_;
    std::string design;
    if (timeline_frame)
    {
        session->designs = documents_[*active_document_].timeline_designs;
        const auto& designs = session->designs;
        if (auto found = designs.find(design_id); found != designs.end()) design = found->second;
    }
    active = session;
    const auto french = language() == Language::french;
    const auto title = !resource ? std::wstring(tr(L"Scène principale")) : resource->name.empty() ?
        std::wstring(button ? (french ? L"Bouton" : L"Button") : timeline_frame ? L"MovieClip" : tr(L"Forme")) +
            L" #" + std::to_wstring(resource->character_id.value_or(0)) :
        widen(resource->name);
    const auto editor_title = timeline_frame ? tr(L"Éditeur de timeline") : tr(L"Éditeur de formes");
    const auto editor_url = timeline_frame ? timeline_url : url;
    const apartment_context ui;
    std::wstring error;
    co_await resume_background();
    try
    {
        if (timeline_frame)
        {
            JsonObject message;
            text(message, L"action", L"open");
            text(message, L"locale", french ? L"fr" : L"en");
            text(message, L"title", title);
            number(message, L"frame", *timeline_frame);
            message.SetNamedValue(L"button", JsonValue::CreateBooleanValue(button));
            number(message, L"count", flash::timeline::edit_count(*session->movie, session->tag));
            number(message, L"fps", flash::playback_fps(*session->movie));
            number(message, L"swfVersion", session->movie->header().version);
            message.SetNamedValue(L"tracks", timeline_tracks(*session->movie, session->tag));
            number(message, L"scope", design_id);
            JsonArray ranges;
            if (movie->header().version >= 3)
            {
                try
                {
                    for (const auto& [first, last] : flash::available_character_ranges(*movie))
                        ranges.Append(numbers({double(first), double(last)}));
                }
                catch (const std::runtime_error&)
                {
                    // A broken linkage table prevents safe ID allocation, but
                    // should not prevent editing the existing timeline.
                    ranges.Clear();
                }
            }
            message.SetNamedValue(L"freeIds", ranges);
            attach_design(message, path, design_id, std::move(design));
            JsonArray symbols;
            const auto& tags = movie->tags();
            for (std::size_t index = 0; index < tags.size(); index = tags[index].next_sibling)
            {
                const auto& symbol = tags[index];
                if (!symbol.character_id || session->tag == index || (symbol.code != 14 && !flash::can_place_character(symbol.code)))
                    continue;
                JsonObject entry;
                number(entry, L"character", *symbol.character_id);
                text(entry, L"name", symbol.name.empty() ? L"" : widen(symbol.name));
                text(entry, L"type", symbol.code == 39 ? std::wstring(L"MovieClip") : widen(flash::tag_name(symbol.code)));
                const auto category = symbol.code == 60 ? tr(L"Vidéos") :
                    symbol.code == 7 || symbol.code == 34 ? tr(L"Boutons") : tr(flash::category_name(symbol.category).data());
                text(entry, L"category", category);
                entry.SetNamedValue(L"sound", JsonValue::CreateBooleanValue(symbol.code == 14));
                entry.SetNamedValue(L"video", JsonValue::CreateBooleanValue(symbol.code == 60));
                entry.SetNamedValue(L"editable", JsonValue::CreateBooleanValue(flash::is_editable_shape(symbol.code)));
                symbols.Append(entry);
            }
            message.SetNamedValue(L"symbols", symbols);
            session->initial = message.Stringify();
        }
        else
        {
            const auto drawing = flash::read_shape_drawing(resource->code, session->movie->data(*session->tag));
            if (session->movie->tags()[*session->tag].character_id != drawing.character)
                throw std::runtime_error("Identifiant de la forme SWF invalide.");
            session->initial = serialize_drawing(*session->movie, drawing, title, french);
        }
    }
    catch (const hresult_error& problem) { error = problem.message(); }
    catch (const std::exception& problem) { error = widen(problem.what()); }
    co_await ui;
    if (closed_)
        co_return;
    if (!error.empty())
    {
        active.reset();
        status(error, true);
        co_return;
    }
    try
    {
        const auto assets = editor_assets();
        session->window = Window();
        session->window.Title(L"SWF Nova · " + std::wstring(editor_title) + L" · " + title);
        session->window.ExtendsContentIntoTitleBar(true);
        set_window_icon(session->window);
        session->window.AppWindow().Resize({1280, 820});
        shape_caption_theme(session->window);
        const auto weak = weak_from_this();
        const std::weak_ptr<ShapeEdit> weak_session(session);
        Grid pane;
        pane.RequestedTheme(element_theme());
        pane.Background(brush(base));
        row(pane, 42, GridUnitType::Pixel);
        row(pane, 1, GridUnitType::Star);
        Grid title_bar;
        title_bar.Background(brush(panel));
        column(title_bar, 1, GridUnitType::Star);
        const auto caption_space = column(title_bar, 138);
        auto title_content = horizontal(10);
        title_content.Padding(pad(13, 0, 10, 0));
        title_content.VerticalAlignment(VerticalAlignment::Center);
        Image logo;
        Microsoft::UI::Xaml::Media::Imaging::BitmapImage bitmap;
        load_logo(bitmap);
        logo.Source(bitmap);
        logo.Width(22);
        logo.Height(22);
        title_content.Children().Append(logo);
        auto caption = label(editor_title, 13, primary, true);
        caption.VerticalAlignment(VerticalAlignment::Center);
        title_content.Children().Append(caption);
        place(title_bar, title_content, 0);
        title_bar.Loaded([weak_session, caption_space](const Windows::Foundation::IInspectable& sender, auto&&)
        {
            if (const auto edit = weak_session.lock(); edit && !edit->closed)
            {
                const auto element = sender.as<FrameworkElement>();
                caption_space.Width({edit->window.AppWindow().TitleBar().RightInset() /
                    element.XamlRoot().RasterizationScale(), GridUnitType::Pixel});
                edit->window.SetTitleBar(element);
            }
        });
        place(pane, title_bar, 0);
        Grid content;
        auto loading = label(timeline_frame ? tr(L"Chargement de la timeline…") : tr(L"Chargement de l’éditeur de formes…"), 15);
        loading.HorizontalAlignment(HorizontalAlignment::Center);
        loading.VerticalAlignment(VerticalAlignment::Center);
        session->web = WebView2();
        session->web.DefaultBackgroundColor(color(base));
        content.Children().Append(session->web);
        content.Children().Append(loading);
        place(pane, content, 1);
        session->window.Content(pane);
        session->window.AppWindow().Closing([weak, weak_session](auto&&, const Microsoft::UI::Windowing::AppWindowClosingEventArgs& event)
        {
            const auto edit = weak_session.lock();
            if (!edit || edit->closing)
                return;
            if (const auto owner = weak.lock(); owner && edit == owner->shape_session_ && owner->shape_child_)
            {
                event.Cancel(true);
                if (owner->shape_child_->window) owner->shape_child_->window.Activate();
                return;
            }
            if (!edit->dirty && !edit->saving && !edit->drawing_changed)
                return;
            event.Cancel(true);
            if (edit->saving)
                return;
            try
            {
                JsonObject request;
                text(request, L"action", L"request-close");
                edit->web.CoreWebView2().PostWebMessageAsJson(request.Stringify());
            }
            catch (const hresult_error&) {}
        });
        session->window.Closed([weak, weak_session](auto&&, auto&&)
        {
            const auto edit = weak_session.lock();
            if (!edit)
                return;
            edit->closed = true;
            edit->web.Close();
            if (const auto owner = weak.lock())
            {
                if (owner->shape_session_ == edit) owner->shape_session_.reset();
                if (owner->shape_child_ == edit)
                {
                    owner->shape_child_.reset();
                    if (const auto parent = edit->parent.lock(); parent && !parent->closed)
                        parent->window.Activate();
                }
            }
        });
        session->window.Activate();
        co_await session->web.EnsureCoreWebView2Async();
        if (closed_ || session->closed)
            co_return;
        const auto web = session->web.CoreWebView2();
        web.SetVirtualHostNameToFolderMapping(hstring(host), assets.wstring(), CoreWebView2HostResourceAccessKind::Deny);
        web.Settings().AreDevToolsEnabled(false);
        web.Settings().AreDefaultContextMenusEnabled(false);
        web.Settings().AreDefaultScriptDialogsEnabled(false);
        web.Settings().AreBrowserAcceleratorKeysEnabled(false);
        web.NavigationStarting([editor_url](auto&&, const CoreWebView2NavigationStartingEventArgs& event)
        {
            event.Cancel(event.Uri() != editor_url);
        });
        web.NewWindowRequested([](auto&&, const CoreWebView2NewWindowRequestedEventArgs& event) { event.Handled(true); });
        web.NavigationCompleted([loading, timeline_frame](auto&&, const CoreWebView2NavigationCompletedEventArgs& event)
        {
            if (!event.IsSuccess())
                loading.Text(timeline_frame ? tr(L"Impossible de charger la timeline.") :
                    tr(L"Impossible de charger l’éditeur de formes."));
        });
        web.WebMessageReceived([weak, weak_session, loading, editor_url](auto&&, const CoreWebView2WebMessageReceivedEventArgs& event)
        {
            const auto owner = weak.lock();
            const auto edit = weak_session.lock();
            if (!owner || !edit || owner->closed_ || edit->closed || event.Source() != editor_url)
                return;
            try
            {
                const auto message = event.WebMessageAsJson();
                if (message.size() > 12 * 1024 * 1024)
                {
                    edit->feedback(tr(L"Les données du dessin sont invalides."), true);
                    return;
                }
                const auto payload = JsonObject::Parse(message);
                const auto action = payload.GetNamedString(L"action", L"");
                if (action == L"ready")
                {
                    owner->sync_shape_theme();
                    edit->web.CoreWebView2().PostWebMessageAsJson(edit->initial);
                    loading.Visibility(Visibility::Collapsed);
                }
                else if (action == L"close" && !edit->saving)
                {
                    if (edit != owner->shape_session_ || !owner->shape_child_)
                        edit->close();
                    else if (owner->shape_child_->window)
                        owner->shape_child_->window.Activate();
                }
                else if (action == L"dirty")
                    edit->dirty = payload.GetNamedBoolean(L"value", false);
                else if (action == L"frame" && edit->timeline_frame && !edit->saving)
                {
                    const auto revision = static_cast<unsigned>(integer(payload.GetNamedNumber(L"revision", 0), 0, INT_MAX));
                    if (revision != edit->revision)
                    {
                        edit->layout = read_layout(payload.GetNamedArray(L"layout"));
                        edit->revision = revision;
                        edit->preview.reset();
                    }
                    auto limit = flash::timeline::edit_count(*edit->context, edit->context_tag);
                    for (const auto& move : edit->layout) limit = std::max(limit, move.to);
                    edit->timeline_frame = integer(payload.GetNamedNumber(L"frame"), 1, limit);
                    owner->load_timeline_frame(edit);
                }
                else if (action == L"ghost" && edit->timeline_frame && !edit->saving &&
                    payload.GetNamedNumber(L"revision", 0) == edit->revision)
                    owner->load_timeline_frame(edit, integer(payload.GetNamedNumber(L"frame"), 1, UINT16_MAX));
                else if (action == L"symbol" && edit->timeline_frame)
                    owner->load_timeline_symbol(edit, integer(payload.GetNamedNumber(L"character"), 1, UINT16_MAX),
                        integer(payload.GetNamedNumber(L"target", 0), 0, UINT16_MAX),
                        integer(payload.GetNamedNumber(L"ratio", 0), 0, UINT16_MAX),
                        integer(payload.GetNamedNumber(L"sourceFrame", 0), 0, UINT16_MAX),
                        integer(payload.GetNamedNumber(L"sourceDepth", 0), 0, UINT16_MAX));
                else if (action == L"edit-symbol" && edit->timeline_frame)
                    owner->edit_shape({}, false, edit, integer(payload.GetNamedNumber(L"character"), 1, UINT16_MAX));
                else if (action == L"save" || (action == L"navigate" && edit->timeline_frame))
                    owner->save_shape(edit, message);
            }
            catch (const hresult_error& error) { edit->feedback(error.message(), true); }
        });
        web.Navigate(hstring(editor_url));
    }
    catch (const hresult_error& problem) { error = problem.message(); }
    catch (const std::exception& problem) { error = widen(problem.what()); }
    if (!closed_ && !error.empty())
    {
        session->close();
        if (active == session) active.reset();
        status(error, true);
    }
}

fire_and_forget Workspace::load_timeline_frame(std::shared_ptr<ShapeEdit> session, unsigned ghost)
{
    if (!ghost && session->rendering)
        co_return;
    const auto lifetime = shared_from_this();
    const apartment_context ui;
    if (!ghost) session->rendering = true;
    auto frame = *session->timeline_frame;
    unsigned revision{}, version{};
    std::shared_ptr<const flash::Movie> movie;
    do
    {
        frame = ghost ? ghost : *session->timeline_frame;
        movie = session->context;
        version = session->context_version;
        const auto scope = session->context_tag;
        revision = session->revision;
        auto preview = session->preview;
        auto changes = preview ? std::vector<flash::timeline::Retime>{} : session->layout;
        co_await resume_background();
        hstring result;
        std::wstring problem;
        try
        {
            if (!changes.empty())
            {
                std::vector<std::size_t> positions;
                preview = std::make_shared<flash::Movie>(flash::timeline::retime(*movie, scope, changes, positions));
            }
            const auto view = flash::timeline::raw_frame(preview ? *preview : *movie, scope, frame);
            JsonObject message;
            text(message, L"action", ghost ? L"ghost" : L"frame");
            number(message, L"revision", revision);
            number(message, L"frame", frame);
            number(message, L"omitted", view.preview.omitted);
            const auto& bytes = view.preview.image.bytes;
            text(message, L"svg", widen(std::string_view(reinterpret_cast<const char*>(bytes.data()), bytes.size())));
            JsonArray instances;
            for (const auto& instance : view.instances)
            {
                JsonObject item;
                number(item, L"depth", instance.depth);
                number(item, L"character", instance.character);
                number(item, L"clipEnd", instance.clip_end);
                number(item, L"age", instance.age);
                number(item, L"x", instance.x);
                number(item, L"y", instance.y);
                JsonArray matrix;
                for (const auto value : instance.matrix)
                    matrix.Append(JsonValue::CreateNumberValue(value));
                item.SetNamedValue(L"matrix", matrix);
                text(item, L"name", widen(instance.name));
                item.SetNamedValue(L"mask", JsonValue::CreateBooleanValue(instance.mask));
                item.SetNamedValue(L"visible", JsonValue::CreateBooleanValue(instance.visible));
                if (const auto tag = movie->character(instance.character))
                {
                    const auto& resource = movie->tags()[*tag];
                    text(item, L"type", widen(flash::tag_name(resource.code)));
                    text(item, L"symbol", widen(resource.name));
                    item.SetNamedValue(L"editable", JsonValue::CreateBooleanValue(flash::is_editable_shape(resource.code)));
                    if (resource.code == 11 || resource.code == 33 || resource.code == 37)
                    {
                        try { text(item, L"text", widen(flash::extract_text(*movie, *tag))); }
                        catch (const std::runtime_error&) {}
                    }
                }
                instances.Append(item);
            }
            message.SetNamedValue(L"instances", instances);
            JsonArray cues;
            for (const auto& sound : view.sounds)
            {
                JsonObject item;
                number(item, L"character", sound.character);
                number(item, L"loops", sound.loops);
                cues.Append(item);
            }
            message.SetNamedValue(L"sounds", cues);
            result = message.Stringify();
        }
        catch (const hresult_error& error) { problem = error.message(); }
        catch (const std::exception& error) { problem = widen(error.what()); }
        co_await ui;
        if (closed_ || session->closed)
            co_return;
        if (session->revision == revision && session->context == movie && session->context_version == version)
            session->preview = preview;
        if ((ghost || session->timeline_frame == frame) && session->context == movie && session->context_version == version && revision == session->revision)
        {
            try
            {
                if (!problem.empty())
                {
                    JsonObject message;
                    text(message, L"action", ghost ? L"ghost-error" : L"frame-error");
                    number(message, L"revision", revision);
                    number(message, L"frame", frame);
                    text(message, L"message", localized_error(problem));
                    result = message.Stringify();
                }
                session->web.CoreWebView2().PostWebMessageAsJson(result);
            }
            catch (const hresult_error& error) { session->feedback(error.message(), true); }
        }
    } while (!ghost && (session->timeline_frame != frame || session->context != movie || session->context_version != version || revision != session->revision) && !session->saving);
    if (!ghost) session->rendering = false;
}

fire_and_forget Workspace::load_timeline_symbol(std::shared_ptr<ShapeEdit> session, unsigned character,
    unsigned target, unsigned ratio, unsigned sourceFrame, unsigned sourceDepth)
{
    const auto lifetime = shared_from_this();
    const auto movie = session->context;
    const auto version = session->context_version;
    const auto tag = movie->character(character);
    if (!tag)
        co_return;
    const auto pair = std::pair{character, target};
    const auto symbol = session->context_tag;
    auto morph = session->morph_pair == pair ? session->morph : nullptr;
    const apartment_context ui;
    co_await resume_background();
    JsonObject result;
    number(result, L"character", character);
    number(result, L"target", target);
    number(result, L"ratio", ratio);
    if (sourceFrame)
    {
        number(result, L"sourceFrame", sourceFrame);
        number(result, L"sourceDepth", sourceDepth);
    }
    try
    {
        if (movie->tags()[*tag].code == 14)
        {
            const auto audio = flash::extract(*movie, *tag);
            if (!audio || audio->bytes.size() > 12 * 1024 * 1024)
                throw std::runtime_error("Aperçu de la ressource indisponible.");
            text(result, L"action", L"sound");
            text(result, L"mime", audio->extension == L".mp3" ? L"audio/mpeg" : L"audio/wav");
            text(result, L"data", widen(flash::encode_base64(audio->bytes)));
        }
        else
        {
            const auto code = movie->header().version >= 8 ? 84u : 46u;
            if (target && !morph)
                morph = std::make_shared<flash::Bytes>(flash::encode_morph(*movie, character, target, character));
            const auto image = target ? flash::export_shape_drawing(flash::read_morph_drawing(code, *morph, ratio), movie.get()) :
                sourceFrame ? flash::timeline::copy_preview(*movie, symbol, sourceFrame, sourceDepth, character, true) :
                flash::timeline_symbol_preview(*movie, *tag);
            if (image.bytes.size() > 2 * 1024 * 1024)
                throw std::runtime_error("Aperçu de la ressource indisponible.");
            text(result, L"action", L"symbol");
            text(result, L"svg", widen(std::string_view(reinterpret_cast<const char*>(image.bytes.data()), image.bytes.size())));
        }
    }
    catch (const std::exception&)
    {
        text(result, L"action", L"symbol-error");
        text(result, L"message", tr(L"Aperçu de la ressource indisponible."));
    }
    co_await ui;
    if (!closed_ && !session->closed && session->context == movie && session->context_version == version)
    {
        if (target && morph)
        {
            session->morph_pair = pair;
            session->morph = std::move(morph);
        }
        try { session->web.CoreWebView2().PostWebMessageAsJson(result.Stringify()); }
        catch (const hresult_error&) {}
    }
}

fire_and_forget Workspace::save_shape(std::shared_ptr<ShapeEdit> session, hstring message)
{
    if (closed_ || session->saving || session->closed)
        co_return;
    if (session == shape_session_ && shape_child_)
    {
        session->feedback(tr(L"Fermez l’éditeur de formes avant d’appliquer la timeline."), true);
        if (shape_child_->window) shape_child_->window.Activate();
        co_return;
    }
    if (busy_ || source_session_)
    {
        session->feedback(tr(L"Une autre opération est en cours."), true);
        co_return;
    }
    const auto lifetime = shared_from_this();
    session->saving = true;
    busy_ = true;
    session->feedback(session->timeline_frame ? tr(L"Validation de la timeline…") : tr(L"Validation du dessin…"));
    const apartment_context ui;
    co_await resume_background();
    std::shared_ptr<const flash::Movie> edited;
    std::vector<Row> rows;
    std::vector<std::size_t> tag_positions;
    const auto parent = session->parent.lock();
    unsigned target_frame = 1;
    std::map<unsigned, std::string> designs;
    bool navigating = false;
    SymbolCopies copies;
    std::shared_ptr<const flash::SymbolCopy> changed_copy;
    unsigned focus{};
    hstring destination;
    std::shared_ptr<const flash::Movie> parent_context;
    bool removed_actions = false;
    std::wstring problem;
    try
    {
        if (session->timeline_frame)
        {
            const auto payload = JsonObject::Parse(message);
            const auto root = session->tag ? session->movie->tags()[*session->tag].character_id.value_or(0) : 0u;
            navigating = payload.GetNamedString(L"action") == L"navigate";
            if (navigating)
                focus = static_cast<unsigned>(integer(payload.GetNamedNumber(L"focus"), 0, UINT16_MAX));
            TimelineBatch batch{ session->movie };
            copies = session->copies;
            apply_definitions(batch, payload.GetNamedArray(L"definitions", JsonArray()), copies);
            const auto clips = payload.GetNamedArray(L"clips", JsonArray());
            if (clips.Size() > UINT16_MAX) invalid_drawing();
            std::set<unsigned> seen{ root };
            for (unsigned i = 0; i < clips.Size(); ++i)
            {
                const auto clip = clips.GetObjectAt(i);
                const auto id = static_cast<unsigned>(integer(clip.GetNamedNumber(L"scope"), 1, UINT16_MAX));
                if (!seen.insert(id).second || (navigating && id == focus)) invalid_drawing();
                apply_timeline(batch, clip, id);
            }
            if (!navigating || focus != root) target_frame = apply_timeline(batch, payload, root);
            apply_texts(batch, payload);
            edited = std::move(batch.movie);
            tag_positions = std::move(batch.positions);
            designs = std::move(batch.designs);
            removed_actions = batch.removed_actions;
            if (navigating)
            {
                const auto tag = timeline_scope(*edited, focus);
                if (focus != root && !tag) invalid_drawing();
                JsonObject reply;
                text(reply, L"action", L"scope");
                number(reply, L"scope", focus);
                number(reply, L"count", flash::timeline::edit_count(*edited, tag));
                reply.SetNamedValue(L"button", JsonValue::CreateBooleanValue(tag && flash::is_button_tag(edited->tags()[*tag].code)));
                reply.SetNamedValue(L"tracks", timeline_tracks(*edited, tag));
                if (const auto snapshot = designs.find(focus); snapshot != designs.end())
                    attach_design(reply, session->path, focus, snapshot->second);
                else
                {
                    const auto saved = session->designs.find(focus);
                    attach_design(reply, session->path, focus, saved == session->designs.end() ? std::string{} : saved->second);
                }
                destination = reply.Stringify();
            }
        }
        else
        {
            auto draft = decode_draft(*session->movie, *session->tag, message);
            edited = std::make_shared<flash::Movie>(flash::replace_shape_drawing(*session->movie, *session->tag, draft));
        }
        if (parent)
        {
            parent_context = edited;
            const auto id = edited->tags()[*session->tag].character_id.value();
            if (parent->copies.contains(id))
                changed_copy = flash::copy_symbol(*edited, id);
            else if (parent->context != session->movie)
            {
                parent_context = std::make_shared<flash::Movie>(parent->context->replace_tag(
                    parent->context->character(id).value(), edited->data(*session->tag), edited->tags()[*session->tag].code));
            }
        }
        else if (!navigating) rows = index_rows(*edited);
    }
    catch (const hresult_error&) { problem = tr(L"Les données du dessin sont invalides."); }
    catch (const std::exception& error) { problem = widen(error.what()); }
    co_await ui;
    if (closed_)
        co_return;
    busy_ = false;
    session->saving = false;
    if (!problem.empty())
    {
        session->feedback(localized_error(problem), true);
        co_return;
    }
    if (parent)
    {
        if (parent->closed || (changed_copy ? parent->context : parent->movie) != session->movie)
        {
            session->feedback(tr(L"Le SWF a changé depuis l’ouverture de l’éditeur de formes."), true);
            co_return;
        }
        const auto id = edited->tags()[*session->tag].character_id.value();
        if (changed_copy) parent->copies[id] = std::move(changed_copy);
        else parent->movie = std::move(edited);
        parent->context = std::move(parent_context);
        ++parent->context_version;
        parent->preview.reset();
        parent->morph.reset();
        parent->drawing_changed = true;
        try
        {
            JsonObject update;
            text(update, L"action", L"drawing-updated");
            number(update, L"character", id);
            parent->web.CoreWebView2().PostWebMessageAsJson(update.Stringify());
        }
        catch (const hresult_error&) {}
        session->close();
        co_return;
    }
    if (navigating)
    {
        if (session->closed) co_return;
        session->copies = std::move(copies);
        session->context = std::move(edited);
        session->context_tag = timeline_scope(*session->context, focus);
        ++session->context_version;
        session->revision = 0;
        session->timeline_frame = 1;
        session->preview.reset();
        session->layout.clear();
        try { session->web.CoreWebView2().PostWebMessageAsJson(destination); }
        catch (const hresult_error& error) { session->feedback(error.message(), true); }
        co_return;
    }
    auto selection = session->tag;
    if (selection && !tag_positions.empty())
        selection = tag_positions[*selection];
    const auto document = std::ranges::find(documents_, session->document_movie, &OpenDocument::movie);
    const bool local_only = session->timeline_frame && edited == session->document_movie;
    if (document == documents_.end() || document->read_only || (!local_only &&
        !apply_document_edit(session->document_movie, std::move(edited), std::move(rows), selection, removed_actions, {}, tag_positions)))
    {
        session->feedback(session->timeline_frame ? tr(L"Le SWF a changé depuis l’ouverture de la timeline.") :
            tr(L"Le SWF a changé depuis l’ouverture de l’éditeur de formes."), true);
        co_return;
    }
    if (!designs.empty())
    {
        for (auto& [id, design] : designs) document->timeline_designs[id] = std::move(design);
        if (!document->dirty) save_timeline_designs(*document);
    }
    if (session->timeline_frame && selected_ == selection && playback_)
        seek_frame(target_frame);
    close_shape_editor();
    status(local_only ? (language() == Language::french ? L"Disposition de la timeline mémorisée" : L"Timeline layout saved") :
        tr(L"Modifications appliquées au SWF"));
}
}
