#include "ShapeEditing.hpp"
#include "WebExport.hpp"

#include <array>
#include <cmath>
#include <format>
#include <map>
#include <numeric>

namespace flash
{
namespace
{
struct Point
{
    std::int64_t x{}, y{};
    auto operator<=>(const Point&) const = default;
};
struct Edge { Point from, to; std::optional<Point> bezier; };
struct Color { unsigned r, g, b, a; };
struct Texture
{
    unsigned bitmap;
    Matrix matrix;
    bool repeat;
    bool smooth;
};
struct Paint
{
    Color color{};
    std::string id, gradient;
    std::optional<Texture> texture;
};
struct Fill { Paint paint; std::vector<Edge> edges; };
struct Stroke
{
    Paint paint;
    unsigned width;
    unsigned cap = 0, join = 0;
    double miter = 4.0;
    bool no_close = false;
    std::vector<Edge> edges;
};

bool same_fill(const ShapePaint& left, const ShapePaint& right)
{
    if (left.type != right.type)
        return false;
    if (!left.type)
        return left.color == right.color;
    const auto& a = left.matrix;
    const auto& b = right.matrix;
    if (a.scale_x != b.scale_x || a.scale_y != b.scale_y || a.skew_x != b.skew_x ||
        a.skew_y != b.skew_y || a.x != b.x || a.y != b.y)
        return false;
    if (left.type >= 0x40 && left.type <= 0x43)
        return left.bitmap == right.bitmap;
    return left.gradient_flags == right.gradient_flags && left.focal == right.focal &&
        std::ranges::equal(left.stops, right.stops, [](const ShapeStop& first, const ShapeStop& second)
        {
            return first.ratio == second.ratio && first.color == second.color;
        });
}

Color svg_color(const ShapeColor& color)
{
    return {color[0], color[1], color[2], color[3]};
}

Paint svg_paint(const ShapePaint& original, unsigned character, unsigned& serial)
{
    const auto type = original.type;
    Paint paint;
    if (!type)
    {
        paint.color = svg_color(original.color);
        return paint;
    }
    if (type >= 0x40 && type <= 0x43)
    {
        paint.id = std::format("clip-texture-{}-{}", character, ++serial);
        paint.texture = Texture{original.bitmap, original.matrix, (type & 1) == 0, (type & 2) == 0};
        return paint;
    }
    const auto& matrix = original.matrix;
    const auto flags = original.gradient_flags;
    constexpr std::string_view spread[]{"pad", "reflect", "repeat", "pad"};
    const auto element = type == 0x10 ? "linearGradient" : "radialGradient";
    paint.id = std::format("gradient-{}-{}", character, ++serial);
    paint.gradient = std::format("<{} id=\"{}\" gradientUnits=\"userSpaceOnUse\" "
        "gradientTransform=\"matrix({:g} {:g} {:g} {:g} {} {})\" spreadMethod=\"{}\" color-interpolation=\"{}\"",
        element, paint.id, matrix.scale_x, matrix.skew_y, matrix.skew_x, matrix.scale_y, matrix.x, matrix.y,
        spread[flags >> 6], flags & 16 ? "linearRGB" : "sRGB");
    if (type == 0x10)
        paint.gradient += " x1=\"-16384\" y1=\"0\" x2=\"16384\" y2=\"0\"";
    else
        paint.gradient += " cx=\"0\" cy=\"0\" r=\"16384\"";
    std::string stops;
    for (const auto& stop : original.stops)
    {
        const auto color = svg_color(stop.color);
        stops += std::format("<stop offset=\"{:g}\" stop-color=\"#{:02X}{:02X}{:02X}\" stop-opacity=\"{:g}\"/>",
            stop.ratio / 255.0, color.r, color.g, color.b, color.a / 255.0);
    }
    if (type == 0x13)
        paint.gradient += std::format(" fx=\"{:g}\" fy=\"0\"", std::clamp(original.focal / 256.0, -0.999, 0.999) * 16384);
    paint.gradient += std::format(">{}</{}>\n", stops, element);
    return paint;
}

std::string paint_attribute(std::string_view attribute, const Paint& paint)
{
    if (!paint.id.empty())
        return std::format("{}=\"url(#{})\"", attribute, paint.id);
    const auto& color = paint.color;
    return std::format("{}=\"#{:02X}{:02X}{:02X}\" {}-opacity=\"{:g}\"",
        attribute, color.r, color.g, color.b, attribute, color.a / 255.0);
}

std::string coordinates(Point point) { return std::format("{} {}", point.x, point.y); }

std::string texture_id(unsigned shape, unsigned bitmap)
{
    return std::format("texture-{}-{}", shape, bitmap);
}

std::string texture_tiles(const Paint& paint, unsigned shape, const EmbeddedBitmap& bitmap,
    const std::array<std::int32_t, 4>& bounds)
{
    const auto& texture = *paint.texture;
    const auto& matrix = texture.matrix;
    auto output = std::format("<g clip-path=\"url(#{})\"><g transform=\"matrix({:g} {:g} {:g} {:g} {} {})\">\n",
        paint.id, matrix.scale_x, matrix.skew_y, matrix.skew_x, matrix.scale_y, matrix.x, matrix.y);
    int left = 0, top = 0, right = 1, bottom = 1;
    if (texture.repeat)
    {
        const auto determinant = matrix.scale_x * matrix.scale_y - matrix.skew_x * matrix.skew_y;
        if (std::abs(determinant) < 1e-12)
            throw std::runtime_error("La matrice de répétition du bitmap est singulière.");
        auto min_x = std::numeric_limits<double>::infinity(), max_x = -min_x;
        auto min_y = min_x, max_y = -min_y;
        for (const auto px : {bounds[0], bounds[1]})
            for (const auto py : {bounds[2], bounds[3]})
            {
                const auto x = static_cast<double>(px) - matrix.x, y = static_cast<double>(py) - matrix.y;
                const auto tile_x = (matrix.scale_y * x - matrix.skew_x * y) / determinant / bitmap.width;
                const auto tile_y = (-matrix.skew_y * x + matrix.scale_x * y) / determinant / bitmap.height;
                min_x = std::min(min_x, tile_x);
                min_y = std::min(min_y, tile_y);
                max_x = std::max(max_x, tile_x);
                max_y = std::max(max_y, tile_y);
            }
        if (std::max({std::abs(min_x), std::abs(max_x), std::abs(min_y), std::abs(max_y)}) > 1e6)
            throw std::runtime_error("La grille de répétition du bitmap est hors limites.");
        left = static_cast<int>(std::floor(min_x));
        top = static_cast<int>(std::floor(min_y));
        right = static_cast<int>(std::ceil(max_x));
        bottom = static_cast<int>(std::ceil(max_y));
        if (std::int64_t{right - left} * (bottom - top) > 256)
            throw std::runtime_error("Trop de répétitions de la texture pour l’aperçu SVG.");
    }
    const auto image = texture_id(shape, texture.bitmap);
    for (auto y = top; y < bottom; ++y)
        for (auto x = left; x < right; ++x)
            output += std::format("<use xlink:href=\"#{}\" x=\"{}\" y=\"{}\"{}/>\n", image,
                std::int64_t{x} * bitmap.width, std::int64_t{y} * bitmap.height,
                texture.smooth ? "" : " image-rendering=\"pixelated\"");
    return output + "</g></g>\n";
}

void svg_edge(std::string& path, const Edge& edge)
{
    if (edge.bezier)
        path += "Q" + coordinates(*edge.bezier) + ' ' + coordinates(edge.to);
    else
        path += "L" + coordinates(edge.to);
}

std::string fill_path(const std::vector<Edge>& edges)
{
    std::multimap<Point, std::size_t> starts;
    std::vector<bool> consumed(edges.size());
    for (std::size_t i = 0; i < edges.size(); ++i)
        starts.emplace(edges[i].from, i);
    std::string path;
    for (std::size_t i = 0; i < edges.size(); ++i)
    {
        if (consumed[i])
            continue;
        const auto start = edges[i].from;
        auto end = start;
        path += "M" + coordinates(start);
        do
        {
            const auto next = starts.find(end);
            if (next == starts.end())
                break;
            const auto index = next->second;
            starts.erase(next);
            svg_edge(path, edges[index]);
            consumed[index] = true;
            end = edges[index].to;
        } while (start != end);
        path += 'Z';
    }
    return path;
}

std::string stroke_path(const Stroke& line)
{
    std::string path;
    std::optional<Point> start, end;
    for (const auto& edge : line.edges)
    {
        if (end != edge.from)
        {
            if (start && start == end && !line.no_close)
                path += 'Z';
            start = edge.from;
            path += "M" + coordinates(edge.from);
        }
        svg_edge(path, edge);
        end = edge.to;
    }
    if (start == end && start && !line.no_close)
        path += 'Z';
    return path;
}
}

Asset export_shape(unsigned code, ByteView payload, const Movie* movie)
{
    return export_shape_drawing(code == 46 || code == 84 ? read_morph_drawing(code, payload, 0) :
        read_shape_drawing(code, payload), movie);
}

namespace
{
// A browser can antialias both sides of a shared clip independently, exposing
// the backdrop. Assemble full, pixel-aligned bitmap tiles before scaling.
// Keep actual masks, overlaps, strokes, resampling and vector art as SVG.
std::optional<Asset> joined_texture(const Movie& movie, const std::vector<Fill>& fills,
    const std::array<std::int32_t, 4>& bounds, std::vector<BitmapEdge>& borders)
{
    const auto [left, right, top, bottom] = bounds;
    const auto w = std::int64_t{right} - left, h = std::int64_t{bottom} - top;
    if (w <= 0 || h <= 0 || w % 20 || h % 20 || w / 20 > 4096 || h / 20 > 4096 ||
        w / 20 * (h / 20) > 4 * 1024 * 1024) return std::nullopt;
    std::vector<BitmapTile> tiles;
    bool shared = false;
    for (const auto& fill : fills)
    {
        if (fill.edges.empty()) continue;
        const auto& texture = fill.paint.texture;
        if (!texture || texture->repeat || texture->smooth || tiles.size() >= 128 ||
            fill.edges.size() != 4) return std::nullopt;
        const auto& m = texture->matrix;
        if (m.scale_x != 20 || m.scale_y != 20 || m.skew_x || m.skew_y ||
            m.x < left || m.x >= right || m.y < top || m.y >= bottom ||
            (m.x - left) % 20 || (m.y - top) % 20) return std::nullopt;
        const auto index = movie.character(texture->bitmap);
        if (!index) return std::nullopt;
        const auto code = movie.tags().at(*index).code;
        if (code != 6 && code != 20 && code != 21 && code != 35 && code != 36 && code != 90)
            return std::nullopt;
        // Each side must connect the next pair of corners, in either winding.
        std::int64_t x2 = m.x, y2 = m.y;
        for (const auto& edge : fill.edges)
        {
            if (edge.bezier) return std::nullopt;
            x2 = (std::max)({x2, edge.from.x, edge.to.x});
            y2 = (std::max)({y2, edge.from.y, edge.to.y});
        }
        if (x2 <= m.x || y2 <= m.y || x2 > right || y2 > bottom ||
            (x2 - m.x) % 20 || (y2 - m.y) % 20) return std::nullopt;
        const Point corners[]{{m.x, m.y}, {x2, m.y}, {x2, y2}, {m.x, y2}};
        unsigned sides = 0;
        for (const auto& edge : fill.edges)
            for (unsigned i = 0; i < 4; ++i)
            {
                const auto& a = corners[i];
                const auto& b = corners[(i + 1) % 4];
                if (edge.from == a && edge.to == b) sides |= 1u << i;
                if (edge.from == b && edge.to == a) sides |= 16u << i;
            }
        if (sides != 15 && sides != 240) return std::nullopt;
        const BitmapTile tile{*index, static_cast<unsigned>((m.x - left) / 20),
            static_cast<unsigned>((m.y - top) / 20), static_cast<unsigned>((x2 - m.x) / 20),
            static_cast<unsigned>((y2 - m.y) / 20)};
        for (const auto& other : tiles)
        {
            const auto dx = (std::min)(tile.x + tile.width, other.x + other.width);
            const auto dy = (std::min)(tile.y + tile.height, other.y + other.height);
            const auto x = (std::max)(tile.x, other.x), y = (std::max)(tile.y, other.y);
            if (dx > x && dy > y) return std::nullopt;
            if ((dx == x && dy > y) || (dy == y && dx > x)) shared = true;
        }
        tiles.push_back(tile);
    }
    if (!shared && tiles.size() != 1) return std::nullopt;
    return join_bitmap_tiles(movie, static_cast<unsigned>(w / 20), static_cast<unsigned>(h / 20), tiles, borders);
}

Asset render_shape_svg(const ShapeDrawing& drawing, const Movie* movie, bool patterns, std::string* paths = nullptr)
{
    const auto character = drawing.character;
    const auto& bounds = drawing.bounds;
    const bool winding = (drawing.flags & 4) != 0;

    unsigned serial = 0;
    std::vector<Fill> fills(drawing.fills.size());
    std::vector<Stroke> lines(1);
    std::vector<unsigned> fill_index(drawing.fills.size());
    std::iota(fill_index.begin(), fill_index.end(), 0u);
    const auto representative = [&](unsigned index)
    {
        while (index != fill_index[index])
        {
            fill_index[index] = fill_index[fill_index[index]];
            index = fill_index[index];
        }
        return index;
    };
    for (const auto& edge : drawing.edges)
    {
        if (!edge.fill0 || !edge.fill1 || edge.fill0 == edge.fill1)
            continue;
        const auto left = representative(edge.fill0), right = representative(edge.fill1);
        if (left != right && same_fill(drawing.fills[left], drawing.fills[right]))
            fill_index[(std::max)(left, right)] = (std::min)(left, right);
    }
    for (unsigned i = 1; i < drawing.fills.size(); ++i)
    {
        // One outline avoids a hairline from separately antialiasing both sides of a shared edge.
        fill_index[i] = representative(i);
        if (fill_index[i] == i)
            fills[i].paint = svg_paint(drawing.fills[i], character, serial);
    }
    for (std::size_t i = 1; i < drawing.strokes.size(); ++i)
    {
        const auto& stroke = drawing.strokes[i];
        lines.push_back({svg_paint(stroke.paint, character, serial), stroke.width,
            static_cast<unsigned>(stroke.flags >> 14), static_cast<unsigned>((stroke.flags >> 12) & 3),
            stroke.miter / 256.0, (stroke.flags & 4) != 0, {}});
    }
    const auto point = [](ShapePoint value) { return Point{value.x, value.y}; };
    for (const auto& element : drawing.edges)
    {
        Edge edge{point(element.from), point(element.to), {}};
        if (element.control)
            edge.bezier = point(*element.control);
        if (element.stroke)
            lines[element.stroke].edges.push_back(edge);
        const auto fill0 = fill_index[element.fill0], fill1 = fill_index[element.fill1];
        if (fill0 != fill1)
        {
            if (fill0)
                fills[fill0].edges.push_back(edge);
            if (fill1)
                fills[fill1].edges.push_back({edge.to, edge.from, edge.bezier});
        }
    }
    const auto width = (std::max)(std::int64_t{bounds[1]} - bounds[0], std::int64_t{20});
    const auto height = (std::max)(std::int64_t{bounds[3]} - bounds[2], std::int64_t{20});
    auto svg = std::format("<svg xmlns=\"http://www.w3.org/2000/svg\" xmlns:xlink=\"http://www.w3.org/1999/xlink\" "
        "width=\"{:g}\" height=\"{:g}\" "
        "viewBox=\"{} {} {} {}\">\n", static_cast<double>(width) / 20.0, static_cast<double>(height) / 20.0,
        bounds[0], bounds[2], width, height);
    // Keep the editor's size limit while allowing more detailed shapes in the web export.
    const auto svg_limit = paths ? 16 * 1024 * 1024 : max_text_size;
    const auto append_path = [&](std::string path)
    {
        if (path.size() > svg_limit - svg.size())
            throw std::runtime_error(std::format("Le SVG produit dépasse {} Mio.", svg_limit / (1024 * 1024)));
        svg += path;
    };
    std::map<unsigned, EmbeddedBitmap> textures;
    std::string vector = "[";
    const auto append_vector = [&](std::string value)
    {
        if (vector.size() > 1)
            vector += ',';
        vector += value;
    };
    const auto rgb = [](const Paint& paint)
    {
        return (paint.color.r << 16) | (paint.color.g << 8) | paint.color.b;
    };
    if (patterns && movie && serial && lines.size() == 1)
    {
        std::vector<BitmapEdge> borders;
        if (const auto png = joined_texture(*movie, fills, bounds, borders);
            png && png->bytes.size() <= (svg_limit - svg.size() - 256) / 4 * 3)
        {
            if (paths && !borders.empty())
            {
                *paths = ",\"tileEdges\":[";
                for (const auto& edge : borders)
                    *paths += std::format("[{},{},{},{}],", edge.side, edge.position, edge.start, edge.end);
                paths->back() = ']';
            }
            append_path(std::format(R"(<image x="{}" y="{}" width="{}" height="{}" image-rendering="pixelated" xlink:href="data:image/png;base64,{}"/></svg>)",
                bounds[0], bounds[2], width, height, encode_base64(png->bytes)));
            return {L".svg", Bytes(svg.begin(), svg.end())};
        }
    }
    if (serial)
    {
        append_path("<defs>\n");
        for (const auto& fill : fills)
            if (!fill.edges.empty())
            {
                if (const auto& texture = fill.paint.texture)
                {
                    const auto resource = movie ? movie->character(texture->bitmap) : std::nullopt;
                    if (!resource)
                        throw std::runtime_error("Bitmap de remplissage introuvable.");
                    auto [image, inserted] = textures.try_emplace(texture->bitmap);
                    if (inserted)
                    {
                        image->second = embedded_bitmap(*movie, *resource);
                        append_path(std::format("<image id=\"{}\" width=\"{}\" height=\"{}\" xlink:href=\"{}\"/>\n",
                            texture_id(character, texture->bitmap), image->second.width, image->second.height,
                            image->second.data_uri));
                    }
                    if (patterns && texture->repeat)
                    {
                        const auto& bitmap = image->second;
                        const auto& m = texture->matrix;
                        append_path(std::format("<pattern id=\"{}\" patternUnits=\"userSpaceOnUse\" width=\"{}\" height=\"{}\" "
                            "patternTransform=\"matrix({:.15g} {:.15g} {:.15g} {:.15g} {} {})\">"
                            "<use xlink:href=\"#{}\" image-rendering=\"{}\"/></pattern>\n",
                            fill.paint.id, bitmap.width, bitmap.height, m.scale_x, m.skew_y, m.skew_x, m.scale_y, m.x, m.y,
                            texture_id(character, texture->bitmap), texture->smooth ? "auto" : "pixelated"));
                    }
                    else
                        append_path(std::format("<clipPath id=\"{}\"><path clip-rule=\"{}\" d=\"{}\"/></clipPath>\n",
                            fill.paint.id, winding ? "nonzero" : "evenodd", fill_path(fill.edges)));
                }
                append_path(fill.paint.gradient);
            }
        for (const auto& outline : lines)
            if (!outline.edges.empty())
            {
                if (outline.paint.texture)
                    throw std::runtime_error("L’aperçu SVG ne prend pas en charge les contours à texture.");
                append_path(outline.paint.gradient);
            }
        append_path("</defs>\n");
    }
    for (const auto& fill : fills)
        if (!fill.edges.empty())
        {
            if (const auto& texture = fill.paint.texture; texture && !(patterns && texture->repeat))
                append_path(texture_tiles(fill.paint, character, textures.at(texture->bitmap), bounds));
            else
            {
                const auto commands = fill_path(fill.edges);
                append_path(std::format("<path {} fill-rule=\"{}\" d=\"{}\"/>\n",
                    paint_attribute("fill", fill.paint), winding ? "nonzero" : "evenodd", commands));
                if (paths && !serial)
                    append_vector(std::format("[{},{},{}]", web::json_string(commands), rgb(fill.paint), fill.paint.color.a));
            }
        }
    constexpr std::string_view caps[]{"round", "butt", "square", "round"};
    constexpr std::string_view joins[]{"round", "bevel", "miter", "round"};
    for (const auto& stroke : lines)
        if (!stroke.edges.empty())
        {
            const auto commands = stroke_path(stroke);
            const auto hairline = stroke.width ? "" : "vector-effect=\"non-scaling-stroke\" ";
            append_path(std::format("<path fill=\"none\" {} "
                "stroke-width=\"{}\" {}stroke-linecap=\"{}\" stroke-linejoin=\"{}\" stroke-miterlimit=\"{:g}\" d=\"{}\"/>\n",
                paint_attribute("stroke", stroke.paint), (std::max)(1u, stroke.width),
                hairline, caps[stroke.cap], joins[stroke.join], (std::max)(1.0, stroke.miter), commands));
            if (paths && !serial)
                append_vector(std::format("[{},{},{},{},{},{},{:g}]", web::json_string(commands), rgb(stroke.paint),
                    stroke.paint.color.a, stroke.width, web::json_string(caps[stroke.cap]), web::json_string(joins[stroke.join]),
                    (std::max)(1.0, stroke.miter)));
        }
    if (paths && !serial && vector.size() > 1 && vector.size() <= 65536)
        *paths = ",\"paths\":" + vector + ']' + (winding ? ",\"nonzero\":true" : "");
    svg += "</svg>\n";
    return {L".svg", Bytes(svg.begin(), svg.end())};
}
}

Asset export_shape_drawing(const ShapeDrawing& drawing, const Movie* movie)
{
    return render_shape_svg(drawing, movie, false);
}

Asset web::shape_svg(const ShapeDrawing& drawing, const Movie* movie, std::string* paths)
{
    return render_shape_svg(drawing, movie, true, paths);
}
}
