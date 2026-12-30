#include "FlaExport.hpp"
#include "FlaMedia.hpp"
#include "ClassEditing.hpp"
#include "ProjectExport.hpp"
#include "Compression.hpp"
#include "ShapeEditing.hpp"
#include "TimelineData.hpp"

#include <cmath>
#include <format>
#include <fstream>
#include <map>
#include <numbers>
#include <set>

namespace flash
{
namespace
{
using namespace timeline;
constexpr auto xfl = "xmlns=\"http://ns.adobe.com/xfl/2008/\" xmlns:xsi=\"http://www.w3.org/2001/XMLSchema-instance\"";

// FLA is a ZIP of XFL files. Keep only the directory and one compressed entry in memory.
class Archive
{
    std::ofstream out;
    Bytes directory;
    unsigned count{};

    std::uint32_t offset()
    {
        const auto pos = static_cast<std::streamoff>(out.tellp());
        if (pos < 0 || pos > UINT32_MAX)
            throw std::runtime_error("Le projet dépasse la limite ZIP32 de 4 Gio.");
        return static_cast<std::uint32_t>(pos);
    }

    void write(ByteView data)
    {
        out.write(reinterpret_cast<const char*>(data.data()), data.size());
    }

    static std::uint32_t checksum(ByteView data)
    {
        static constexpr auto table = []
        {
            std::array<std::uint32_t, 256> values{};
            for (unsigned i = 0; i < values.size(); ++i)
            {
                auto crc = i;
                for (int j = 0; j < 8; ++j)
                    crc = (crc >> 1) ^ ((crc & 1) ? 0xedb88320u : 0u);
                values[i] = crc;
            }
            return values;
        }();
        std::uint32_t crc = UINT32_MAX;
        for (auto byte : data)
            crc = (crc >> 8) ^ table[(crc ^ byte) & 255];
        return ~crc;
    }

public:
    explicit Archive(const std::filesystem::path& path)
    {
        out.exceptions(std::ios::failbit | std::ios::badbit);
        out.open(path, std::ios::binary);
        add("mimetype", "application/vnd.adobe.xfl");
        add("Document.xfl", "PROXY-CS5");
    }

    void add(std::string_view name, ByteView data, bool compress = false)
    {
        if (count >= 65534 || name.size() > UINT16_MAX || data.size() > UINT32_MAX)
            throw std::runtime_error("Limite du format ZIP32 atteinte.");
        const auto start = offset();
        const auto zipped = compress ? deflate_zlib(data) : Bytes{};
        const auto content = compress ? ByteView(zipped).subspan(2, zipped.size() - 6) : data;
        Bytes common;
        put16(common, 20);
        put16(common, 0x800);
        put16(common, compress ? 8 : 0);
        put16(common, 0);
        put16(common, 33);
        put32(common, checksum(data));
        put32(common, static_cast<std::uint32_t>(content.size()));
        put32(common, static_cast<std::uint32_t>(data.size()));
        put16(common, static_cast<std::uint16_t>(name.size()));
        put16(common, 0);
        Bytes header;
        put32(header, 0x04034b50);
        append(header, common);
        header.insert(header.end(), name.begin(), name.end());
        write(header);
        write(content);
        put32(directory, 0x02014b50);
        put16(directory, 20);
        append(directory, common);
        directory.insert(directory.end(), 10, 0);
        put32(directory, start);
        directory.insert(directory.end(), name.begin(), name.end());
        ++count;
    }

    void add(std::string_view name, std::string_view text)
    {
        add(name, ByteView(reinterpret_cast<const std::uint8_t*>(text.data()), text.size()), text.size() >= 128);
    }

    void finish()
    {
        const auto start = offset();
        const auto size = static_cast<std::uint32_t>(directory.size());
        put32(directory, 0x06054b50);
        put32(directory, 0);
        put16(directory, static_cast<std::uint16_t>(count));
        put16(directory, static_cast<std::uint16_t>(count));
        put32(directory, size);
        put32(directory, start);
        put16(directory, 0);
        write(directory);
        offset();
        out.close();
    }
};

std::string xml(std::string_view value)
{
    std::string out;
    for (unsigned char c : value)
        switch (c)
        {
        case '<': out += "&lt;"; break;
        case '>': out += "&gt;"; break;
        case '&': out += "&amp;"; break;
        case '"': out += "&quot;"; break;
        case '\n': out += "&#10;"; break;
        case '\r': out += "&#13;"; break;
        case '\t': out += "&#9;"; break;
        default: if (c >= 32) out += static_cast<char>(c);
        }
    return out;
}

std::string matrix(const Position& p)
{
    // Edge geometry and gradient bases stay in twips. Matrix translation is in stage pixels.
    return std::format("<matrix><Matrix a=\"{}\" b=\"{}\" c=\"{}\" d=\"{}\" tx=\"{}\" ty=\"{}\"/></matrix>",
        p.a, p.b, p.c, p.d, p.x / 20, p.y / 20);
}

std::string filter_xml(const Effect& filter)
{
    constexpr auto names = std::array{"DropShadowFilter", "BlurFilter", "GlowFilter", "BevelFilter",
        "GradientGlowFilter", "", "", "GradientBevelFilter"};
    const auto flags = filter.flags;
    const auto quality = filter.kind == 1 ? flags >> 3 : filter.kind >= 3 ? flags & 15 : flags & 31;
    auto result = std::format("<{} blurX=\"{}\" blurY=\"{}\" quality=\"{}\"", names.at(filter.kind),
        filter.x, filter.y, quality);
    if (filter.kind == 1) return result + "/>";
    result += std::format(" strength=\"{}\" knockout=\"{}\"", filter.strength, bool(flags & 64));
    if (filter.kind == 0 || filter.kind >= 3)
        result += std::format(" angle=\"{}\" distance=\"{}\"", filter.angle * 180 / std::numbers::pi, filter.distance);
    if (!filter.colors.empty())
    {
        result += std::format(" type=\"{}\">", flags & 128 ? "inner" : flags & 16 ? "full" : "outer");
        for (std::size_t i = 0; i < filter.colors.size(); ++i)
        {
            const auto& color = filter.colors[i];
            result += std::format("<GradientEntry color=\"#{:02X}{:02X}{:02X}\" alpha=\"{}\" ratio=\"{}\"/>",
                color[0], color[1], color[2], color[3] / 255.0, filter.ratios[i] / 255.0);
        }
        return result + "</" + names[filter.kind] + ">";
    }
    const auto& c = filter.color;
    if (filter.kind == 3)
    {
        const auto& h = filter.highlight;
        result += std::format(" type=\"{}\" shadowColor=\"#{:02X}{:02X}{:02X}\" shadowAlpha=\"{}\""
            " highlightColor=\"#{:02X}{:02X}{:02X}\" highlightAlpha=\"{}\"",
            flags & 128 ? "inner" : flags & 16 ? "full" : "outer", c[0], c[1], c[2], c[3] / 255.0,
            h[0], h[1], h[2], h[3] / 255.0);
    }
    else
    {
        result += std::format(" color=\"#{:02X}{:02X}{:02X}\" alpha=\"{}\" inner=\"{}\"",
            c[0], c[1], c[2], c[3] / 255.0, bool(flags & 128));
        if (filter.kind == 0 && !(flags & 32)) result += " hideObject=\"true\"";
    }
    return result + "/>";
}

std::string paint(const ShapePaint& fill, std::string_view bitmap = {})
{
    const auto rgba = [](ShapeColor color)
    {
        return std::format("color=\"#{:02X}{:02X}{:02X}\" alpha=\"{}\"", color[0], color[1], color[2], color[3] / 255.0);
    };
    if (!fill.type)
        return "<SolidColor " + rgba(fill.color) + "/>";
    const auto& m = fill.matrix;
    const auto transform = matrix({m.scale_x, m.skew_y, m.skew_x, m.scale_y, double(m.x), double(m.y)});
    if (fill.type >= 0x40)
        return std::format("<BitmapFill bitmapPath=\"{}\" bitmapIsClipped=\"{}\">{}</BitmapFill>",
            bitmap, bool(fill.type & 1), transform);
    const auto kind = fill.type == 0x10 ? "LinearGradient" : "RadialGradient";
    const auto spread = fill.gradient_flags >> 6;
    auto result = std::format("<{} spreadMethod=\"{}\"", kind, spread == 1 ? "reflect" : spread == 2 ? "repeat" : "pad");
    if (fill.type == 0x13) result += std::format(" focalPointRatio=\"{}\"", fill.focal / 256.0);
    if (fill.gradient_flags & 0x10) result += " interpolationMethod=\"linearRGB\"";
    result += ">" + transform;
    for (const auto& stop : fill.stops)
        result += std::format("<GradientEntry {} ratio=\"{}\"/>", rgba(stop.color), stop.ratio / 255.0);
    return result + "</" + kind + ">";
}

// An XFL shape has a local, dense style table. SWF NewStyles records can
// retain earlier indices and contain unused placeholder bitmap IDs.
template<class Paint>
std::vector<std::string> vector_art(const ShapeDrawing& shape, Paint color)
{
    std::vector<std::string> drawings;
    std::size_t total = 0;
    std::span<const ShapeEdge> remaining(shape.edges);
    while (!remaining.empty())
    {
        auto& result = drawings.emplace_back();
        const auto layer = remaining.front().layer;
        std::map<unsigned, unsigned> fills, strokes;
        std::size_t count = 0;
        for (const auto& edge : remaining)
        {
            if (edge.layer != layer) break;
            if (edge.fill0) fills.emplace(edge.fill0, 0);
            if (edge.fill1) fills.emplace(edge.fill1, 0);
            if (edge.stroke) strokes.emplace(edge.stroke, 0);
            ++count;
        }
        result += "<DOMShape><fills>";
        unsigned index = 0;
        for (auto& [id, local] : fills)
        {
            local = ++index;
            result += std::format("<FillStyle index=\"{}\">{}</FillStyle>", local, color(shape.fills.at(id)));
        }
        result += "</fills><strokes>";
        index = 0;
        for (auto& [id, local] : strokes)
        {
            local = ++index;
            const auto& line = shape.strokes.at(id);
            constexpr auto caps = std::array{"round", "none", "square", "round"};
            constexpr auto joints = std::array{"round", "bevel", "miter", "round"};
            constexpr auto scales = std::array{"normal", "horizontal", "vertical", "none"};
            // Animate represents one-twip hairlines by a style, not a sub-minimum weight.
            const auto weight = line.width <= 1 ? "weight=\"1\" solidStyle=\"hairline\"" :
                std::format("weight=\"{}\"", line.width / 20.0);
            result += std::format("<StrokeStyle index=\"{}\"><SolidStroke {} scaleMode=\"{}\" caps=\"{}\""
                " joints=\"{}\" miterLimit=\"{}\"><fill>{}</fill></SolidStroke></StrokeStyle>", local, weight,
                scales[(line.flags >> 9) & 3], caps[line.flags >> 14], joints[(line.flags >> 12) & 3],
                line.miter / 256.0, color(line.paint));
        }
        result += "</strokes><edges>";
        const ShapeEdge* previous = nullptr;
        for (const auto& edge : remaining.first(count))
        {
            if (!previous || previous->fill0 != edge.fill0 || previous->fill1 != edge.fill1 ||
                previous->stroke != edge.stroke || previous->to != edge.from)
            {
                if (previous) result += "\"/>";
                result += "<Edge";
                if (edge.fill0) result += std::format(" fillStyle0=\"{}\"", fills.at(edge.fill0));
                if (edge.fill1) result += std::format(" fillStyle1=\"{}\"", fills.at(edge.fill1));
                if (edge.stroke) result += std::format(" strokeStyle=\"{}\"", strokes.at(edge.stroke));
                result += std::format(" edges=\"!{} {}", edge.from.x, edge.from.y);
            }
            if (edge.control) result += std::format("[{} {} ", edge.control->x, edge.control->y);
            else result += '|';
            result += std::format("{} {}", edge.to.x, edge.to.y);
            previous = &edge;
        }
        result += "\"/></edges></DOMShape>";
        total += result.size();
        if (total > max_file_size)
            throw std::runtime_error("Forme XFL trop complexe.");
        remaining = remaining.subspan(count);
    }
    if (drawings.empty()) drawings.emplace_back();
    return drawings;
}

std::string key(unsigned index, unsigned duration, std::string elements, std::string attributes = {}, std::string body = {})
{
    return std::format("<DOMFrame index=\"{}\" duration=\"{}\" keyMode=\"9728\"{}>{}<elements>{}</elements></DOMFrame>",
        index, duration, attributes, body, elements);
}

std::string layer(std::string_view name, const std::string& frames, std::string attributes = {})
{
    return std::format("<DOMLayer name=\"{}\" color=\"#6088D2\"{}><frames>{}</frames></DOMLayer>", name, attributes, frames);
}

std::string track(std::string_view name, const std::string& layers)
{
    return std::format("<DOMTimeline name=\"{}\"><layers>{}</layers></DOMTimeline>", name, layers);
}

class Project
{
    const Movie& movie;
    Archive& archive;
    ExportReport report;
    std::set<std::string> warnings;
    std::string symbols, media, fonts;
    std::map<unsigned, std::set<unsigned>> ratios;

    void warn(std::string reason)
    {
        if (warnings.insert(reason).second)
        {
            ++report.failed;
            report.errors.push_back(std::move(reason));
        }
    }

    static std::string name(unsigned code, unsigned id, unsigned ratio = 0)
    {
        if (code == 39) return std::format("Clip_{}", id);
        if (is_button_tag(code)) return std::format("Button_{}", id);
        if (code == 46 || code == 84) return std::format("Morph_{}_{}", id, ratio);
        return std::format("Shape_{}", id);
    }

    static std::string symbol_type(unsigned code)
    {
        if (code == 39) return {};
        return is_button_tag(code) ? " symbolType=\"button\"" : " symbolType=\"graphic\"";
    }

    void symbol(unsigned code, unsigned id, std::string title, const std::string& timeline)
    {
        const auto filename = title + ".xml";
        archive.add("LIBRARY/" + filename, std::format("<DOMSymbolItem {} name=\"{}\"{}><timeline>{}</timeline></DOMSymbolItem>",
            xfl, title, symbol_type(code) + (id ? linkage(id) : ""), timeline));
        symbols += "<Include href=\"" + filename + "\"/>";
    }

    std::filesystem::path destination;
    std::map<unsigned, std::string> identifiers;
    std::map<std::size_t, std::string> frameScripts;
    bool as3 = false;

    std::string linkage(unsigned id)
    {
        if (const auto i = movie.character(id))
            for (const auto& script : movie.resource_scripts(*i))
                if (const auto type = std::get_if<std::string>(&script); type && valid_as3_class_name(*type))
                    return std::format(" linkageExportForAS=\"true\" linkageExportInFirstFrame=\"true\""
                        " linkageClassName=\"{}\" linkageBaseClass=\"{}\"", xml(*type), as3_resource_base(movie.tags()[*i].code));
        if (const auto it = identifiers.find(id); it != identifiers.end())
            return std::format(" linkageExportForAS=\"true\" linkageIdentifier=\"{}\"", xml(it->second));
        return {};
    }

    void source(const std::filesystem::path& file, std::string_view text)
    {
        const auto path = destination / file;
        std::filesystem::create_directories(path.parent_path());
        if (std::filesystem::exists(path))
            throw std::runtime_error("Nom de fichier de script en conflit.");
        write_text(path, text);
        ++report.files;
    }

    std::set<std::string> memoryFunctions;

    void memory_sources()
    {
        // Animate does not ship ASC's avm2.intrinsics.memory package. Only supply the
        // intrinsics referenced by reconstructed classes, preserving the ByteArray cursor.
        struct Access { std::string_view suffix, read, write; int width; };
        constexpr Access types[]{
            {"i8", "UnsignedByte", "Byte", 1}, {"i16", "UnsignedShort", "Short", 2},
            {"i32", "Int", "Int", 4}, {"f32", "Float", "Float", 4}, {"f64", "Double", "Double", 8}
        };
        for (auto type : types)
            for (const bool load : {false, true})
            {
                const auto op = std::format("{}{}", load ? 'l' : 's', type.suffix);
                if (!memoryFunctions.contains(op)) continue;
                const auto path = std::format("avm2/intrinsics/memory/{}.as", op);
                if (std::filesystem::exists(destination / path)) continue;
                const auto valueType = type.suffix.front() == 'i' ? "int" : "Number";
                const auto signature = load ? "address:int" : std::format("value:{}, address:int", valueType);
                const auto operation = load ? std::format("var result:{} = data.read{}();", valueType, type.read) :
                    std::format("data.write{}(value);", type.write);
                source(path, std::format(R"as(package avm2.intrinsics.memory
{{
    import flash.system.ApplicationDomain;
    import flash.utils.ByteArray;
    import flash.utils.Endian;

    public function {}({}):{}
    {{
        var data:ByteArray = ApplicationDomain.currentDomain.domainMemory;
        if (!data || address < 0 || address > data.length - {}) throw new RangeError();
        var pos:uint = data.position;
        var order:String = data.endian;
        try {{
            data.position = address;
            data.endian = Endian.LITTLE_ENDIAN;
            {}
        }} finally {{
            data.position = pos;
            data.endian = order;
        }}{}
    }}
}}
)as", op, signature, load ? valueType : "void", type.width, operation, load ? "\n        return result;" : ""));
            }
    }

    std::set<std::size_t> restoredData;

    std::optional<std::size_t> embed_bytes(const AbcClass& type, std::string& code)
    {
        const auto tags = movie.script_resources(type.qualified);
        // DefineBinaryData can link to an indirect ByteArray subclass.
        if (tags.size() != 1 || movie.tags()[tags.front()].code != 87) return {};
        auto base = type.base;
        for (std::size_t depth = 0; base != "flash.utils.ByteArray"; ++depth)
        {
            const auto parent = bases.find(base);
            if (parent == bases.end() || depth >= bases.size()) return {};
            base = parent->second;
        }
        const auto tag = tags.front();
        const auto payload = movie.data(tag);
        if (payload.size() < 6 || payload.size() > 8 * 1024 * 1024) return {};
        // Animate doesn't expose DefineBinaryData as a library item. Seed the ByteArray
        // immediately after its base constructor, leaving any subsequent user code intact.
        const auto constructor = code.find(" function " + type.name + "(");
        if (constructor == std::string::npos) return {};
        constexpr std::string_view call = "\n            super();";
        const auto start = code.find(call, constructor);
        if (start == std::string::npos || start >= code.find("\n        }", constructor)) return {};
        const auto compressed = deflate_zlib(payload.subspan(6), true);
        constexpr auto digits = "0123456789abcdef";
        std::string prefix = "__embedded";
        while (code.find(prefix) != std::string::npos) prefix += '_';
        std::string data = "\n            var " + prefix + "Parts:Array = [";
        // Keep individual string constants below the compiler's literal size limit.
        for (std::size_t i = 0; i < compressed.size(); ++i)
        {
            if (i % 2048 == 0) data += i ? "\",\n                \"" : "\n                \"";
            data += digits[compressed[i] >> 4];
            data += digits[compressed[i] & 15];
        }
        data += std::format(R"as("
            ];
            for each (var {0}Part:String in {0}Parts)
                for (var {0}Index:int = 0; {0}Index < {0}Part.length; {0}Index += 2)
                    this.writeByte(parseInt({0}Part.substr({0}Index, 2), 16));
            this.uncompress();
            this.position = 0;)as", prefix);
        code.insert(start + call.size(), data);
        return tag;
    }

    std::map<std::string, std::string> bases;

    void classes(std::size_t tag, const AbcModule& abc)
    {
        if (abc.classes().empty() && !abc.methods().empty())
            warn(std::format("ABC {} : code sans classe de document.", tag));
        for (std::size_t i = 0; i < abc.classes().size(); ++i)
        {
            const auto& type = abc.classes()[i];
            try
            {
                auto code = abc.decompile_class(i, true);
                auto path = project_class_path(type);
                auto qualified = path.generic_string();
                qualified.resize(qualified.size() - 3);
                std::replace(qualified.begin(), qualified.end(), '/', '.');
                if (!valid_as3_class_name(type.qualified) || qualified != type.qualified ||
                    std::filesystem::exists(destination / path))
                {
                    path = std::format("recovered/abc-{}-{}.as", tag, i);
                    warn(std::format("ABC {} : classe {} à renommer dans {}.", tag, type.qualified, path.generic_string()));
                }
                const auto embedded = embed_bytes(type, code.text);
                source(path, code.text);
                if (embedded) restoredData.insert(*embedded);
                constexpr std::string_view prefix = "avm2.intrinsics.memory.";
                std::string_view remaining(code.text);
                for (auto pos = remaining.find(prefix); pos != std::string_view::npos; pos = remaining.find(prefix))
                {
                    remaining.remove_prefix(pos + prefix.size());
                    const auto end = remaining.find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789");
                    if (end <= 4 && (remaining[end] == ';' || remaining[end] == '('))
                        memoryFunctions.emplace(remaining.substr(0, end));
                }
                if (code.text.find("Corps AVM2 non reconstruit") != std::string::npos || !code.display_aliases.empty())
                    warn(std::format("Classe {} : vérifier le code AS3 reconstruit.", type.qualified));
            }
            catch (const std::exception& ex)
            {
                warn(std::format("Classe {} : {}", type.qualified, ex.what()));
            }
        }
    }

    bool xmp = false, persistent = false;
    unsigned rawMetadata = 0;

    void preserve_metadata(ByteView bytes, std::string_view suffix, std::string reason)
    {
        const auto relative = std::format("metadata/raw-{}.{}", ++rawMetadata, suffix);
        std::filesystem::create_directories(destination / "metadata");
        write_file(destination / relative, bytes);
        ++report.files;
        warn(std::move(reason) + " " + relative);
    }

    std::string placement_metadata(const Instance& item)
    {
        if (item.metadata.empty()) return {};
        try
        {
            std::string data = "<persistentData>";
            for (const auto& entry : fla::placement_fields(item.metadata))
            {
                const auto key = xml(entry.key);
                const auto type = entry.type.empty() ? "" : " t=\"" + entry.type + "\"";
                data += std::format("<PD n=\"{}\"{} v=\"{}\"/>", key, type, xml(entry.value));
                data += std::format("<PD n=\"PUB_PRST_DATA_EMBED_SWF_{}\" t=\"i\" v=\"1\"/>", key);
            }
            persistent = true;
            return data + "</persistentData>";
        }
        catch (const std::runtime_error& ex)
        {
            preserve_metadata(item.metadata, "amf", std::format("Symbole #{} : {}", item.id, ex.what()));
            return {};
        }
    }

    void scripts()
    {
        as3 = supports_as3_class_creation(movie);
        bool legacy = false;
        std::vector<std::size_t> binary;
        // Only index inheritance across blocks if binary linkages need it.
        // Never keep a whole movie's parsed ABCs alive at the same time.
        const auto needs_index = std::ranges::any_of(movie.tags(), [](const auto& t) { return t.code == 87; }) &&
            std::ranges::count_if(movie.tags(), [](const auto& t) { return t.code == 72 || t.code == 82; }) > 1;
        if (needs_index)
            for (std::size_t i = 0; i < movie.tags().size(); ++i)
                if (movie.tags()[i].code == 72 || movie.tags()[i].code == 82)
                    try
                    {
                        const AbcModule abc(abc_bytecode(movie, i));
                        for (const auto& type : abc.classes()) bases.try_emplace(type.qualified, type.base);
                    }
                    catch (const std::runtime_error&) {} // Report on the export pass.
        for (std::size_t i = 0; i < movie.tags().size(); ++i)
        {
            const auto code = movie.tags()[i].code;
            try
            {
                if (code == 77)
                {
                    auto data = movie.data(i);
                    if (!data.empty() && data.back() == 0) data = data.first(data.size() - 1);
                    if (!xmp && fla::valid_xmp(data))
                    {
                        archive.add("META-INF/metadata.xml", data, true);
                        xmp = true;
                    }
                    else preserve_metadata(data, "xmp", "Paquet XMP invalide ou supplémentaire.");
                }
                else if (code == 56)
                {
                    Reader names(movie.data(i));
                    const auto count = names.u16();
                    for (unsigned j = 0; j < count; ++j)
                    {
                        const auto id = names.u16();
                        identifiers[id] = names.cstring();
                    }
                }
                else if (code == 72 || code == 82)
                {
                    as3 = true;
                    const AbcModule abc(abc_bytecode(movie, i));
                    if (!needs_index)
                        for (const auto& type : abc.classes()) bases.try_emplace(type.qualified, type.base);
                    classes(i, abc);
                }
                else if (has_avm1_actions(movie, i))
                {
                    legacy = true;
                    const auto text = decompile(movie, i);
                    if (code == 12) frameScripts[i] = text;
                    else source(std::format("avm1/{}-{}.as", tag_name(code), i), text);
                }
                else if (code == 87)
                {
                    const auto data = extract(movie, i);
                    if (data)
                    {
                        std::filesystem::create_directories(destination / "binary");
                        write_file(destination / "binary" / std::format("data-{}.bin", i), data->bytes);
                        ++report.files;
                        binary.push_back(i);
                    }
                }
            }
            catch (const std::exception& ex)
            {
                warn(std::format("Tag {} ({}) : {}", i, tag_name(code), ex.what()));
            }
        }
        for (const auto i : binary)
            if (!restoredData.contains(i))
                warn(std::format("Tag {} : données dans binary, liaison à rétablir.", i));
        memory_sources();
        if (legacy)
            warn("AS1/AS2 : les actions d’image nécessitent Flash Professional compatible. "
                "Les autres actions sont fournies séparément dans avm1 et doivent être rattachées.");
        auto document = movie.document_class().value_or("");
        if (!document.empty() && !valid_as3_class_name(document))
        {
            warn("Nom de classe du document non compilable.");
            document.clear();
        }
        // Decompiled classes already declare timeline fields (including inherited ones).
        // Use the dynamic AS3 dialect for implicit AVM2 coercions (e.g. String to Number).
        // Keep the coach enabled and synchronize both options with the AS3Flags bitfield.
        // Only relative source paths. Never inherit an output path or command from the input.
        archive.add("PublishSettings.xml", std::format(
            "<flash_profiles><flash_profile version=\"1.0\" name=\"Default\" current=\"true\">"
            "<PublishFormatProperties enabled=\"true\"><defaultNames>1</defaultNames><flash>1</flash>"
            "<html>0</html><flashDefaultName>1</flashDefaultName></PublishFormatProperties>"
            "<PublishFlashProperties enabled=\"true\"><Version>{}</Version><ActionScriptVersion>{}</ActionScriptVersion>"
            "<AS3PackagePaths>.</AS3PackagePaths><DocumentClass>{}</DocumentClass><CompressMovie>1</CompressMovie>"
            "<AS3AutoDeclare>0</AS3AutoDeclare><AS3Strict>0</AS3Strict><AS3Flags>4</AS3Flags><AS3ExportFrame>1</AS3ExportFrame><IncludeXMP>{}</IncludeXMP>"
            "</PublishFlashProperties></flash_profile></flash_profiles>", as3 ? 43 : 10, as3 ? 3 : 2, xml(document), int(xmp)));
    }

    static std::string actions(std::string script)
    {
        for (auto pos = script.find("]]>"); pos != std::string::npos; pos = script.find("]]>", pos + 15))
            script.replace(pos, 3, "]]]]><![CDATA[>");
        return "<Actionscript><script><![CDATA[" + script + "]]></script></Actionscript>";
    }

    struct Bitmap
    {
        unsigned width, height;
        std::optional<bool> smoothing;
        bool mixed = false;
    };
    std::map<unsigned, Bitmap> bitmaps;
    std::set<unsigned> sounds;
    std::map<unsigned, std::pair<unsigned, unsigned>> videos;
    std::set<std::string> containers;
    std::map<unsigned, std::string> faces;
    std::set<unsigned> advanced_text;

    void linked_font(unsigned id, std::size_t tag)
    {
        const auto attributes = linkage(id);
        if (attributes.empty()) return;
        const auto face = font_preview(movie, tag);
        if (face.name.empty() || face.characters.empty())
            throw std::runtime_error("Police liée sans nom ou table de caractères exploitable.");
        faces[id] = face.name;
        std::string subset;
        std::set<unsigned> used;
        for (const unsigned c : face.characters)
        {
            // SWF font tables use BMP code points. Ignore placeholders and
            // values which are not characters in an XML 1.0 attribute.
            if (c < 32 || (c >= 0xD800 && c <= 0xDFFF) || c >= 0xFFFD || !used.insert(c).second)
                continue;
            subset += std::format("&#x{:X};", c);
        }
        if (subset.empty()) throw std::runtime_error("Jeu de caractères de la police liée indisponible.");
        fonts += std::format("<DOMFontItem name=\"Typeface_{0}\" itemID=\"00000002-{0:08x}\""
            " id=\"{0}\" font=\"{1}\" size=\"0\" embeddedCharacters=\"{2}\"{3}/>",
            id, xml(face.name), subset, attributes);
    }

    void video_streams(double fps)
    {
        std::map<unsigned, std::vector<ByteView>> frames;
        std::map<unsigned, ByteView> definitions;
        for (std::size_t i = 0; i < movie.tags().size(); ++i)
        {
            const auto code = movie.tags()[i].code;
            if (code != 60 && code != 61) continue;
            const auto data = movie.data(i);
            if (data.size() < 2)
            {
                warn(std::format("Tag vidéo {} tronqué.", i));
                continue;
            }
            const auto id = Reader(data).u16();
            if (code == 60) definitions.emplace(id, data);
            else frames[id].push_back(data);
        }
        for (const auto& [id, _] : definitions) frames.try_emplace(id);
        for (const auto& [id, packets] : frames)
        {
            try
            {
                const auto stream = fla::embedded_video(definitions[id], packets, fps);
                const auto file = std::format("M {} 1.dat", id);
                archive.add("bin/" + file, stream.cache);
                media += std::format("<DOMVideoItem name=\"Video_{0}.flv\" itemID=\"00000001-{0:08x}\""
                    " channels=\"0\" videoType=\"{1}\" fps=\"{2}\" width=\"{3}\" height=\"{4}\""
                    " length=\"{5}\" videoDataHRef=\"{6}\"{7}/>", id, stream.type, fps,
                    stream.width, stream.height, stream.duration, file, linkage(id));
                videos.emplace(id, std::pair{stream.width, stream.height});
            }
            catch (const std::ios_base::failure&) { throw; }
            catch (const std::runtime_error& ex)
            {
                // Keep unrepresentable streams out of the native cache but recoverable.
                Bytes raw;
                if (const auto data = definitions[id]; !data.empty())
                {
                    put_tag_header(raw, 60, data.size());
                    append(raw, data);
                }
                for (auto packet : packets)
                {
                    put_tag_header(raw, 61, packet.size());
                    append(raw, packet);
                }
                const auto file = std::format("video/stream-{}.tags", id);
                std::filesystem::create_directories(destination / "video");
                write_file(destination / file, raw);
                ++report.files;
                warn(std::format("Vidéo #{} : {} {}", id, ex.what(), file));
            }
        }
    }

    void bitmap(unsigned id, std::size_t tag)
    {
        const auto image = convert_image(visual_asset(movie, tag), L".png");
        const auto cache = fla::bitmap_cache(image.bytes);
        Reader header(cache);
        header.skip(4);
        const auto width = header.u16(), height = header.u16();
        const auto title = std::format("Bitmap_{}.png", id);
        // Animate rewrites non-numeric cache names on load and silently drops their data on publish.
        const auto file = std::format("M {} 1.dat", id);
        archive.add("LIBRARY/" + title, image.bytes);
        archive.add("bin/" + file, cache);
        bitmaps.emplace(id, Bitmap{width, height, std::nullopt});
    }

    // SWF stores the sampling mode per fill, Animate per library item.
    // When both modes occur, share the cached pixels but link the class only once.
    std::string bitmap_name(unsigned id, bool smooth)
    {
        auto& image = bitmaps.at(id);
        if (!image.smoothing) image.smoothing = smooth;
        const bool alternate = *image.smoothing != smooth;
        image.mixed |= alternate;
        return std::format("Bitmap_{}{}.png", id, alternate ? "_alt" : "");
    }

    void bitmap_items()
    {
        for (const auto& [id, image] : bitmaps)
        {
            const auto title = std::format("Bitmap_{}.png", id);
            const auto add = [&](bool alternate)
            {
                media += std::format("<DOMBitmapItem name=\"{}\" href=\"{}\" bitmapDataHRef=\"M {} 1.dat\""
                    " frameRight=\"{}\" frameBottom=\"{}\" allowSmoothing=\"{}\" useImportedJPEGData=\"false\""
                    " compressionType=\"lossless\" originalCompressionType=\"lossless\"{}/>",
                    alternate ? std::format("Bitmap_{}_alt.png", id) : title, title, id, image.width * 20, image.height * 20,
                    image.smoothing.value_or(true) != alternate, alternate ? "" : linkage(id));
            };
            add(false);
            if (image.mixed) add(true);
        }
    }

    void sound(unsigned id, std::optional<Asset> audio)
    {
        if (!audio) throw std::runtime_error("Codec audio non pris en charge.");
        if (audio->extension == L".mp3")
        {
            const auto temp = destination / "decode.mp3";
            struct Cleanup
            {
                std::filesystem::path path;
                ~Cleanup() { std::error_code ec; std::filesystem::remove(path, ec); }
            } cleanup{temp};
            write_file(temp, audio->bytes);
            audio = fla::wave_audio(temp);
        }
        // extract() and wave_audio() both generate canonical PCM RIFF headers.
        Reader header(audio->bytes);
        header.skip(22);
        const auto channels = header.u16();
        const auto rate = header.u32();
        header.skip(6);
        const auto bits = header.u16();
        header.skip(4);
        const auto size = header.u32();
        const auto samples = header.take(size);
        const auto title = std::format("Sound_{}.wav", id), file = std::format("M {} 1.dat", id);
        archive.add("LIBRARY/" + title, audio->bytes, true);
        archive.add("bin/" + file, samples, true);
        media += std::format("<DOMSoundItem name=\"{0}\" href=\"{0}\" soundDataHRef=\"{1}\""
            " format=\"{2}kHz {3}bit {4}\" sampleCount=\"{5}\" dataLength=\"{6}\"{7}/>", title, file,
            rate / 1000, bits, channels == 1 ? "Mono" : "Stereo", size / (channels * bits / 8), size, linkage(id));
        sounds.insert(id);
    }

    std::string field(std::size_t tag, Position p, const std::string& attributes, const std::string& filters)
    {
        const auto data = fla::text_field(movie, tag);
        const auto [left, right, top, bottom] = data.bounds;
        // Animate measures its text rectangle from inside the two-pixel TextField gutter.
        p.x += p.a * (left + 40.0) + p.c * (top + 40.0);
        p.y += p.b * (left + 40.0) + p.d * (top + 40.0);
        auto face = data.font_class;
        if (const auto index = movie.character(data.font_id))
        {
            auto [entry, inserted] = faces.try_emplace(data.font_id);
            if (inserted)
            {
                try { entry->second = font_preview(movie, *index).name; }
                catch (const std::runtime_error& ex) { warn(ex.what()); }
            }
            if (!entry->second.empty()) face = entry->second;
        }
        constexpr auto align = std::array{"left", "right", "center", "justify"};
        const auto kind = data.flags & 8 ? "DOMDynamicText" : "DOMInputText";
        // Animate defaults to advanced smoothing even when the SWF had no
        // CSMTextSettings. The bitmap grid changes at small font sizes.
        const auto rendering = !(data.layout & 1) ? "device" :
            advanced_text.contains(*movie.tags()[tag].character_id) ? "advanced" : "standard";
        const auto type = data.flags & 16 ? "password" : data.flags & 32 ?
            (data.flags & 64 ? "multiline" : "multiline no wrap") : "single line";
        std::string runs;
        for (const auto& run : fla::text_runs(data, face))
        {
            const auto& s = run.style;
            runs += std::format("<DOMTextRun><characters>{}</characters><textAttrs>"
                "<DOMTextAttrs face=\"{}\" size=\"{}\" bitmapSize=\"{}\" fillColor=\"#{:06X}\" alpha=\"{}\""
                " alignment=\"{}\" leftMargin=\"{}\" rightMargin=\"{}\" indent=\"{}\" lineSpacing=\"{}\""
                " letterSpacing=\"{}\" autoKern=\"{}\" bold=\"{}\" italic=\"{}\" underline=\"{}\"/>"
                "</textAttrs></DOMTextRun>", xml(run.characters), xml(s.face), s.height / 20.0, s.height,
                s.rgb, data.color[3] / 255.0, align[s.alignment & 3], data.left_margin / 20.0,
                data.right_margin / 20.0, data.indent / 20.0, data.leading / 20.0,
                s.spacing, s.kerning, s.bold, s.italic, s.underline);
        }
        return std::format("<{}{} width=\"{}\" height=\"{}\" lineType=\"{}\" isSelectable=\"{}\" border=\"{}\""
            " renderAsHTML=\"{}\" maxCharacters=\"{}\" variableName=\"{}\" fontRenderingMode=\"{}\">{}"
            "<textRuns>{}</textRuns>{}</{}>", kind, attributes,
            std::max(1.0, (double(right) - left) / 20 - 4), std::max(1.0, (double(bottom) - top) / 20 - 4),
            type, !(data.layout & 16), bool(data.layout & 8), bool(data.layout & 2), data.maximum,
            xml(data.variable), rendering, matrix(p), runs, filters, kind);
    }

    struct Cue
    {
        std::string attributes, body;
    };

    using Channels = std::map<unsigned, std::map<unsigned, Cue>>;

    Channels sound_tracks(std::optional<std::size_t> index, unsigned count)
    {
        Channels channels;
        // A StreamHead alone is common even in silent clips. Materialize a track only on real blocks.
        Bytes samples;
        unsigned trackId = 0, settings = 0, first = 0, last = 0, offset = 0;
        const auto flush = [&]
        {
            if (samples.empty()) return;
            try
            {
                if (settings >> 4 == 2) sound(trackId, Asset{L".mp3", std::move(samples)});
                else sound(trackId, pcm_audio(settings, samples));
                auto& cue = channels[trackId][first];
                cue.attributes = std::format(" soundName=\"Sound_{}.wav\" soundSync=\"stream\" inPoint44=\"{}\"",
                    trackId, offset);
                cue.body = "<SoundEnvelope><SoundEnvelopePoint level0=\"32768\" level1=\"32768\"/></SoundEnvelope>";
                if (last + 1 < count) channels[trackId].try_emplace(last + 1);
            }
            catch (const std::ios_base::failure&) { throw; }
            catch (const std::runtime_error& ex)
            {
                warn(std::format("Piste audio {} : {}", trackId, ex.what()));
            }
            samples.clear();
        };
        unsigned frame = 0;
        for (auto i = index ? *index + 1 : 0; i < movie.tags().size() && frame < count; i = movie.tags()[i].next_sibling)
        {
            const auto code = movie.tags()[i].code;
            if (!code) break;
            if (code == 1) ++frame;
            if (code == 18 || code == 45)
            {
                flush();
                Reader head(movie.data(i));
                head.skip(1);
                settings = head.u8();
                trackId = static_cast<unsigned>(65536 + i);
                offset = 0;
            }
            if (code == 19 && trackId)
            {
                Reader block(movie.data(i));
                const auto codec = settings >> 4;
                if (codec == 2)
                {
                    block.skip(2);
                    const auto skip = std::bit_cast<std::int16_t>(block.u16());
                    if (samples.empty() && skip > 0) offset = static_cast<unsigned>(skip) << (3 - ((settings >> 2) & 3));
                }
                else if (codec != 0 && codec != 3)
                {
                    warn(std::format("Codec audio en flux {} non pris en charge.", codec));
                    continue;
                }
                if (!block.remaining()) continue;
                if (samples.empty()) first = frame;
                last = frame;
                append(samples, block.take(block.remaining()));
            }
            if (code != 15) continue;
            Reader input(movie.data(i));
            const auto id = input.u16();
            if (!sounds.contains(id)) { warn(std::format("Son #{} absent.", id)); continue; }
            auto& cue = channels[id][frame];
            const auto flags = input.u8();
            cue.attributes = std::format(" soundName=\"Sound_{}.wav\" soundSync=\"{}\"", id,
                flags & 32 ? "stop" : flags & 16 ? "start" : "event");
            if (flags & 1) cue.attributes += std::format(" inPoint44=\"{}\"", input.u32());
            if (flags & 2) cue.attributes += std::format(" outPoint44=\"{}\"", input.u32());
            if (flags & 4) cue.attributes += std::format(" soundLoop=\"{}\"", input.u16());
            cue.body = "<SoundEnvelope>";
            const auto points = flags & 8 ? input.u8() : 0;
            if (!points) cue.body += "<SoundEnvelopePoint level0=\"32768\" level1=\"32768\"/>";
            for (int j = 0; j < points; ++j)
            {
                const auto mark = input.u32();
                const auto l = input.u16(), r = input.u16();
                cue.body += std::format("<SoundEnvelopePoint mark44=\"{}\" level0=\"{}\" level1=\"{}\"/>", mark, l, r);
            }
            cue.body += "</SoundEnvelope>";
        }
        flush();
        return channels;
    }

    std::string element(const Instance& item, bool root)
    {
        if (!item.id) return {};
        const auto index = movie.character(item.id);
        if (!index)
        {
            warn(std::format("Symbole #{} introuvable.", item.id));
            return {};
        }
        const auto code = movie.tags()[*index].code;
        auto p = item.transform;
        if (root)
        {
            p.x -= movie.header().left;
            p.y -= movie.header().top;
        }
        std::string attributes;
        if (!item.name.empty()) attributes += " name=\"" + xml(item.name) + "\"";
        if (!item.visible) attributes += " isVisible=\"false\"";
        constexpr auto modes = std::array{"normal", "normal", "layer", "multiply", "screen", "lighten", "darken",
            "difference", "add", "subtract", "invert", "alpha", "erase", "overlay", "hardlight"};
        if (item.blend > 1 && item.blend < modes.size())
            attributes += std::format(" blendMode=\"{}\"", modes[item.blend]);
        if (item.unsupported || item.blend >= modes.size())
            warn(std::format("Symbole #{} : vérifier les effets de placement.", item.id));
        std::string body = matrix(p);
        auto color = item.color;
        if (item.filter_color)
        {
            const auto& tint = *item.filter_color;
            for (unsigned i = 0; i < 4; ++i)
            {
                const auto scale = tint.multiplier[i] / 256.0;
                const auto offset = color.addition[i] * scale + tint.addition[i];
                const auto gain = color.multiplier[i] * scale;
                if (std::abs(offset) > 255 || std::abs(gain) > 256)
                {
                    warn(std::format("Symbole #{} : transformation de couleur hors limites.", item.id));
                    continue;
                }
                color.addition[i] = static_cast<int>(std::lround(offset));
                color.multiplier[i] = static_cast<int>(std::lround(gain));
            }
        }
        if (color != ColorTransform{})
        {
            constexpr auto channels = std::array{"red", "green", "blue", "alpha"};
            body += "<color><Color";
            for (unsigned i = 0; i < channels.size(); ++i)
                body += std::format(" {}Multiplier=\"{}\" {}Offset=\"{}\"", channels[i], color.multiplier[i] / 256.0,
                    channels[i], color.addition[i]);
            body += "/></color>";
        }
        const auto filters = item.filters.empty() ? "" : "<filters>" + item.filters + "</filters>";
        const auto data = placement_metadata(item);
        body += filters + data;
        if (code == 37) return field(*index, p, attributes, filters + data);
        if (code == 60)
        {
            const auto stream = videos.find(item.id);
            if (stream == videos.end()) return {};
            const auto [width, height] = stream->second;
            return std::format("<DOMVideoInstance libraryItemName=\"Video_{}.flv\" frameRight=\"{}\""
                " frameBottom=\"{}\"{}>{}</DOMVideoInstance>", item.id, width * 20, height * 20, attributes, body);
        }
        if (is_bitmap_tag(code))
        {
            if (!bitmaps.contains(item.id)) return {};
            return std::format("<DOMBitmapInstance libraryItemName=\"{}\"{}>{}</DOMBitmapInstance>",
                bitmap_name(item.id, true), attributes, body);
        }
        if (code == 46 || code == 84)
            ratios[item.id].insert(item.ratio);
        else if (!is_editable_shape(code) && code != 11 && code != 33 && code != 39 && !is_button_tag(code))
        {
            warn(std::format("Symbole #{} ({}) non représenté.", item.id, tag_name(code)));
            return {};
        }
        auto title = name(code, item.id, item.ratio);
        auto type = symbol_type(code);
        if (code != 39 && !is_button_tag(code))
        {
            // Animate flattens graphic symbols on publish. A one-frame clip is needed
            // for filters, blend modes, instance names and runtime visibility to survive.
            if (!item.filters.empty() || item.blend > 1 || !item.name.empty() || !item.visible || !data.empty())
            {
                const auto wrapper = "Instance_" + title;
                if (containers.insert(wrapper).second)
                {
                    const auto art = std::format("<DOMSymbolInstance libraryItemName=\"{}\"{} loop=\"single frame\"/>", title, type);
                    symbol(39, 0, wrapper, track(wrapper, layer("Art", key(0, 1, art))));
                }
                title = wrapper;
                type.clear();
            }
            else attributes += " loop=\"single frame\"";
        }
        return std::format("<DOMSymbolInstance libraryItemName=\"{}\"{}{}>{}</DOMSymbolInstance>",
            title, type, attributes, body);
    }

    using Changes = std::map<unsigned, Instance>;
    using Depths = std::map<unsigned, Changes, std::greater<>>;

    struct Sequence
    {
        std::map<unsigned, std::string> scenes, labels, actions;
        Channels sounds;
        Depths depths;
    };

    static void scene_info(ByteView data, Sequence& sequence, unsigned count)
    {
        Reader input(data);
        for (auto target : {&sequence.scenes, &sequence.labels})
        {
            const auto entries = input.v32();
            if (entries > input.remaining() / 2)
                throw std::runtime_error("Nombre de scènes ou d’étiquettes invalide.");
            for (unsigned i = 0; i < entries; ++i)
            {
                const auto offset = input.v32();
                const auto name = input.cstring();
                if (offset < count && !name.empty()) target->try_emplace(offset, xml(name));
            }
        }
    }

    std::string timelines(std::optional<std::size_t> index, const std::string& title)
    {
        const auto button = index && is_button_tag(movie.tags()[*index].code);
        const auto count = button ? 4u : std::max(1u, frame_count(movie, index));
        Sequence sequence;
        visit_placements(movie, index, [&](unsigned frame, unsigned depth, const Instance& item)
        {
            if (frame >= count) return;
            auto& changes = sequence.depths[depth];
            if (!videos.contains(item.id))
            {
                changes[frame] = item;
                return;
            }
            // SWF advances video using the ratio. An extra XFL keyframe
            // would restart playback, so retain only actual placement changes.
            auto placement = item;
            placement.ratio = 0;
            if (changes.empty() || changes.rbegin()->second != placement)
                changes[frame] = std::move(placement);
        }, filter_xml);
        if (!button)
        {
            sequence.sounds = sound_tracks(index, count);
            unsigned frame = 0;
            for (auto i = index ? *index + 1 : 0; i < movie.tags().size() && frame < count; i = movie.tags()[i].next_sibling)
            {
                const auto code = movie.tags()[i].code;
                if (!code) break;
                if (code == 1) ++frame;
                if (const auto script = frameScripts.find(i); script != frameScripts.end())
                    sequence.actions[frame] += script->second + '\n';
                if (code == 43) sequence.labels[frame] = xml(Reader(movie.data(i)).cstring());
                if (code == 86 && !index) scene_info(movie.data(i), sequence, count);
            }
        }
        sequence.scenes.try_emplace(0, title);
        std::string result;
        if (sequence.scenes.size() * sequence.depths.size() > 2'000'000)
            throw std::runtime_error("Trop de calques à répartir entre les scènes.");
        for (auto it = sequence.scenes.begin(); it != sequence.scenes.end(); ++it)
        {
            const auto next = std::next(it);
            const auto start = it->first, end = next == sequence.scenes.end() ? count : next->first;
            result += track(it->second, layers(sequence, start, end, !index));
            if (result.size() > max_file_size) throw std::runtime_error("Timeline XFL trop volumineuse.");
        }
        return result;
    }

    std::string layers(const Sequence& sequence, unsigned start, unsigned end, bool root)
    {
        const auto count = end - start;
        std::string output;
        unsigned layerIndex = 0;
        // Actions, labels and sound triggers fire only once. Never replay a previous scene's cue.
        const auto addCues = [&](std::string title, const auto& events, auto describe)
        {
            auto it = events.lower_bound(start);
            if (it == events.end() || it->first >= end) return;
            std::string frames;
            if (it->first > start) frames = key(0, it->first - start, {});
            for (; it != events.end() && it->first < end; ++it)
            {
                const auto next = std::next(it);
                const auto duration = (next == events.end() ? end : std::min(end, next->first)) - it->first;
                const auto& cue = describe(it->second);
                frames += key(it->first - start, duration, {}, cue.attributes, cue.body);
            }
            output += layer(title, frames);
            ++layerIndex;
        };
        for (const auto& [id, cues] : sequence.sounds)
            addCues(std::format("Sound_{}", id), cues, [](const Cue& cue) -> const Cue& { return cue; });
        addCues("Actions", sequence.actions, [](const auto& code) { return Cue{{}, actions(code)}; });
        addCues("Labels", sequence.labels, [](const auto& label)
        {
            return Cue{" name=\"" + label + "\" labelType=\"name\"", {}};
        });

        // A display object is persistent. Recreate active placements at the start of each scene
        // even if its first SWF tag is only a move or a ShowFrame.
        Depths depths;
        for (const auto& [depth, changes] : sequence.depths)
        {
            auto it = changes.lower_bound(start);
            if (it != changes.begin() && (it == changes.end() || it->first > start) && std::prev(it)->second.id)
                depths[depth][0] = std::prev(it)->second;
            for (; it != changes.end() && it->first < end; ++it)
                depths[depth][it->first - start] = it->second;
        }
        // SWF stores a mask below the depths it clips. Animate requires a parent layer above them.
        std::map<unsigned, unsigned> masks;
        std::set<unsigned> emitted;
        for (const auto& [depth, frames] : depths)
            for (const auto& [frame, item] : frames)
                if (item.clip_end > depth)
                {
                    if (masks.contains(depth) && masks[depth] != item.clip_end)
                        warn(std::format("Masque de profondeur {} : plage variable.", depth));
                    masks[depth] = item.clip_end;
                }
        const auto emit = [&](unsigned depth, std::string properties)
        {
            auto& changes = depths.at(depth);
            changes.try_emplace(0);
            std::string frames;
            for (auto it = changes.begin(); it != changes.end(); ++it)
            {
                const auto next = std::next(it);
                const auto end = next == changes.end() ? count : next->first;
                frames += key(it->first, end - it->first, element(it->second, root));
            }
            output += layer(std::format("Depth_{}", depth), frames, properties);
            emitted.insert(depth);
            ++layerIndex;
        };
        std::map<unsigned, unsigned> parents;
        for (const auto& [depth, changes] : depths)
        {
            if (emitted.contains(depth)) continue;
            const auto upper = masks.lower_bound(depth);
            if (upper != masks.begin() && std::prev(upper)->second >= depth)
            {
                const auto mask = std::prev(upper)->first;
                if (!emitted.contains(mask))
                {
                    parents[mask] = layerIndex;
                    emit(mask, " layerType=\"mask\" locked=\"true\"");
                }
                emit(depth, std::format(" parentLayerIndex=\"{}\" locked=\"true\"", parents.at(mask)));
            }
            else emit(depth, {});
        }
        if (depths.empty()) output += layer("Layer_1", key(0, count, {}));
        return output;
    }

public:
    Project(const Movie& input, Archive& file, const std::filesystem::path& folder)
        : movie(input), archive(file), destination(folder) {}

    ExportReport build()
    {
        const auto stage = movie.stage_settings();
        scripts();
        video_streams(stage.fps);
        for (std::size_t i = 0; i < movie.tags().size(); ++i)
        {
            const auto& tag = movie.tags()[i];
            if (tag.code == 74)
            {
                Reader settings(movie.data(i));
                if (settings.remaining() < 12)
                    warn("Paramètres de lissage du texte tronqués.");
                else
                {
                    const auto id = settings.u16();
                    if ((settings.u8() >> 6) == 1) advanced_text.insert(id);
                    else advanced_text.erase(id);
                }
            }
            if (!tag.character_id) continue;
            try
            {
                if (tag.code == 10 || tag.code == 48 || tag.code == 75 || tag.code == 91)
                    linked_font(*tag.character_id, i);
                if (is_bitmap_tag(tag.code)) bitmap(*tag.character_id, i);
                if (tag.code == 14) sound(*tag.character_id, extract(movie, i));
            }
            catch (const std::ios_base::failure&) { throw; }
            catch (const std::runtime_error& ex)
            {
                warn(std::format("Média #{} : {}", *tag.character_id, ex.what()));
            }
        }
        const auto root = timelines({}, "Scene 1");
        for (std::size_t i = 0; i < movie.tags().size(); ++i)
        {
            const auto& tag = movie.tags()[i];
            if (tag.character_id && (tag.code == 39 || is_button_tag(tag.code)))
                symbol(tag.code, *tag.character_id, name(tag.code, *tag.character_id), timelines(i, name(tag.code, *tag.character_id)));
        }
        for (std::size_t i = 0; i < movie.tags().size(); ++i)
        {
            const auto& tag = movie.tags()[i];
            if (!tag.character_id) continue;
            const auto id = *tag.character_id;
            const auto draw = [&](const ShapeDrawing& shape, unsigned ratio)
            {
                const auto title = name(tag.code, id, ratio);
                auto art = vector_art(shape, [&](const ShapePaint& fill)
                {
                    if (fill.type < 0x40) return paint(fill);
                    if (bitmaps.contains(fill.bitmap)) return paint(fill, bitmap_name(fill.bitmap, !(fill.type & 2)));
                    warn(std::format("Forme #{} : image de remplissage #{} absente.", id, fill.bitmap));
                    return paint(ShapePaint{});
                });
                // Animate merges sibling DOMShapes in one frame, aliasing their local
                // palettes. Keep NewStyles runs separate, topmost layer first in XFL.
                std::string layers;
                for (auto n = art.size(); n; --n)
                    layers += layer(art.size() == 1 ? "Art" : std::format("Art_{}", n),
                                    key(0, 1, std::move(art[n - 1])));
                symbol(tag.code, id, title, track(title, layers));
            };
            if (is_editable_shape(tag.code))
                draw(read_shape_drawing(tag.code, movie.data(i)), 0);
            else if (tag.code == 11 || tag.code == 33)
                draw(fla::outlined_text(movie, i), 0);
            else if (tag.code == 46 || tag.code == 84)
            {
                auto& used = ratios[id];
                if (used.empty()) used.insert(0);
                for (const auto ratio : used)
                    draw(read_morph_drawing(tag.code, movie.data(i), ratio), ratio);
            }
        }
        bitmap_items();
        const auto& bg = stage.background;
        archive.add("DOMDocument.xml", std::format("<DOMDocument {} width=\"{}\" height=\"{}\" frameRate=\"{}\""
            " backgroundColor=\"#{:02X}{:02X}{:02X}\" currentTimeline=\"1\" xflVersion=\"2.3\">"
            "<fonts>{}</fonts><media>{}</media><symbols>{}</symbols><timelines>{}</timelines>{}</DOMDocument>", xfl,
            (double(stage.right) - stage.left) / 20, (double(stage.bottom) - stage.top) / 20,
            stage.fps, bg[0], bg[1], bg[2], fonts, media, symbols, root,
            persistent ? "<persistentData><PD n=\"PUB_PRST_DATA_EMBED_SWF_\" t=\"i\" v=\"1\"/></persistentData>" : ""));
        archive.finish();
        ++report.files;
        return report;
    }
};
}

ExportReport export_fla(const Movie& movie, const std::filesystem::path& destination, const std::filesystem::path& source)
{
    namespace fs = std::filesystem;
    if (fs::exists(destination) && (!fs::is_directory(destination) || !fs::is_empty(destination)))
        throw std::runtime_error("Choisissez un dossier vide pour le projet Adobe Animate.");
    fs::create_directories(destination);
    auto filename = source.stem();
    if (filename.empty()) filename = L"Document";
    const auto target = destination / (filename += L".fla");
    const auto temporary = destination / L"archive.part";
    try
    {
        Archive archive(temporary);
        // Apply the same static recovery passes as the editor on a private copy.
        // Rename before resolving paths and linkages, across all ABC blocks together.
        std::optional<Movie> recovered;
        const auto input = [&]() -> const Movie& { return recovered ? *recovered : movie; };
        const auto apply = [&](SwfDeobfuscation result)
        {
            if (result.movie) recovered = std::move(result.movie);
        };
        std::string issue;
        try
        {
            const auto detected = detect_as3_obfuscation(movie);
            if (detected.methods) apply(deobfuscate_as3(input()));
            if (detected.methods || detected.identifiers) apply(simplify_as3_strings(input()));
            if (detected.identifiers) apply(rename_as3_identifiers(input()));
        }
        catch (const std::runtime_error& ex)
        {
            issue = std::format("Désobfuscation AS3 incomplète : {}", ex.what());
        }
        auto report = Project(input(), archive, destination).build();
        if (!issue.empty())
        {
            ++report.failed;
            report.errors.push_back(std::move(issue));
        }
        if (report.failed)
        {
            std::string messages;
            for (const auto& error : report.errors) messages += error + '\n';
            report.log_file = destination / "export-fla.log";
            write_text(report.log_file, messages);
            ++report.files;
        }
        fs::rename(temporary, target);
        return report;
    }
    catch (...)
    {
        std::error_code ignored;
        fs::remove(temporary, ignored);
        throw;
    }
}
}
