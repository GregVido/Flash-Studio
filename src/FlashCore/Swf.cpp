#include "Binary.hpp"
#include "Avm1Editing.hpp"
#include "Compression.hpp"

#include <Windows.h>
#include <algorithm>
#include <array>
#include <atomic>
#include <format>
#include <fstream>
#include <unordered_map>

namespace flash
{
namespace
{
using enum Category;
struct TagType { unsigned code; std::string_view name; Category category; bool character = false; };
constexpr TagType types[]{
    {0,"End",timeline}, {1,"ShowFrame",timeline}, {2,"DefineShape",shapes,true},
    {4,"PlaceObject",timeline}, {5,"RemoveObject",timeline}, {6,"DefineBits",images,true},
    {7,"DefineButton",buttons,true}, {8,"JPEGTables",images}, {9,"SetBackgroundColor",timeline},
    {10,"DefineFont",fonts,true}, {11,"DefineText",text,true}, {12,"DoAction",scripts},
    {13,"DefineFontInfo",fonts}, {14,"DefineSound",sounds,true}, {15,"StartSound",sounds},
    {17,"DefineButtonSound",sounds}, {18,"SoundStreamHead",sounds}, {19,"SoundStreamBlock",sounds},
    {20,"DefineBitsLossless",images,true}, {21,"DefineBitsJPEG2",images,true},
    {22,"DefineShape2",shapes,true}, {23,"DefineButtonCxform",buttons}, {24,"Protect",other},
    {26,"PlaceObject2",timeline}, {28,"RemoveObject2",timeline}, {32,"DefineShape3",shapes,true},
    {33,"DefineText2",text,true}, {34,"DefineButton2",buttons,true}, {35,"DefineBitsJPEG3",images,true},
    {36,"DefineBitsLossless2",images,true}, {37,"DefineEditText",text,true},
    {39,"DefineSprite",sprites,true}, {40,"NameCharacter",other}, {41,"ProductInfo",other},
    {43,"FrameLabel",timeline}, {45,"SoundStreamHead2",sounds},
    {46,"DefineMorphShape",shapes,true}, {48,"DefineFont2",fonts,true}, {56,"ExportAssets",other},
    {57,"ImportAssets",other}, {58,"EnableDebugger",other}, {59,"DoInitAction",scripts},
    {60,"DefineVideoStream",other,true}, {61,"VideoFrame",other}, {62,"DefineFontInfo2",fonts},
    {63,"DebugID",other}, {64,"EnableDebugger2",other}, {65,"ScriptLimits",scripts},
    {66,"SetTabIndex",timeline}, {69,"FileAttributes",other}, {70,"PlaceObject3",timeline},
    {71,"ImportAssets2",other}, {72,"DoABC",scripts}, {73,"DefineFontAlignZones",fonts},
    {74,"CSMTextSettings",text}, {75,"DefineFont3",fonts,true}, {76,"SymbolClass",other},
    {77,"Metadata",other}, {78,"DefineScalingGrid",sprites}, {82,"DoABC2",scripts},
    {83,"DefineShape4",shapes,true}, {84,"DefineMorphShape2",shapes,true},
    {86,"DefineSceneAndFrameLabelData",timeline}, {87,"DefineBinaryData",binary,true},
    {88,"DefineFontName",fonts}, {89,"StartSound2",sounds}, {90,"DefineBitsJPEG4",images,true},
    {91,"DefineFont4",fonts,true}, {93,"EnableTelemetry",other}, {94,"PlaceObject4",timeline}
};
constexpr TagType unknown{0, "Tag inconnu", other};

const TagType& type_for(unsigned code)
{
    static constexpr auto by_code = []
    {
        std::array<const TagType*, 1024> map{};
        map.fill(&unknown);
        for (const auto& type : types)
            map[type.code] = &type;
        return map;
    }();
    return code < by_code.size() ? *by_code[code] : unknown;
}


}

std::wstring_view category_name(Category category)
{
    constexpr std::wstring_view names[]{L"Chronologie", L"Scripts", L"Images", L"Formes", L"Sons",
        L"Textes", L"Polices", L"Sprites", L"Données binaires", L"Autres", L"Boutons"};
    return names[static_cast<std::size_t>(category)];
}

std::string_view tag_name(unsigned code) { return type_for(code).name; }

Bytes read_file(const std::filesystem::path& path)
{
    std::ifstream file(path, std::ios::binary | std::ios::ate);
    if (!file)
        throw std::runtime_error("Impossible d’ouvrir le fichier.");
    const auto size = static_cast<std::streamoff>(file.tellg());
    if (size < 0 || size > static_cast<std::streamoff>(max_file_size))
        throw std::runtime_error("La taille maximale prise en charge est de 256 Mio.");
    Bytes bytes(static_cast<std::size_t>(size));
    file.seekg(0);
    if (!bytes.empty() && !file.read(reinterpret_cast<char*>(bytes.data()), size))
        throw std::runtime_error("Lecture du fichier incomplète.");
    return bytes;
}

void write_file(const std::filesystem::path& path, ByteView bytes)
{
    static std::atomic<unsigned> sequence{0};
    std::filesystem::path temporary;
    HANDLE file = INVALID_HANDLE_VALUE;
    do
    {
        temporary = path.parent_path() / std::format(L".flashstudio-{}-{}.tmp", GetCurrentProcessId(), ++sequence);
        file = CreateFileW(temporary.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr);
        if (file == INVALID_HANDLE_VALUE && GetLastError() != ERROR_FILE_EXISTS)
            throw std::runtime_error("Impossible de créer le fichier de destination.");
    } while (file == INVALID_HANDLE_VALUE);

    DWORD count{};
    const bool saved = bytes.empty() || (bytes.size() <= MAXDWORD &&
        WriteFile(file, bytes.data(), static_cast<DWORD>(bytes.size()), &count, nullptr) && count == bytes.size());
    CloseHandle(file);
    if (!saved || !MoveFileExW(temporary.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH))
    {
        DeleteFileW(temporary.c_str());
        throw std::runtime_error("Impossible d’enregistrer le fichier.");
    }
}

void write_text(const std::filesystem::path& path, std::string_view text)
{
    write_file(path, {reinterpret_cast<const std::uint8_t*>(text.data()), text.size()});
}

Movie Movie::open(const std::filesystem::path& path)
{
    auto bytes = read_file(path);
    return decode(bytes, std::move(bytes));
}

Movie Movie::open_for_conversion(const std::filesystem::path& path)
{
    auto bytes = read_file(path);
    return decode(bytes, std::move(bytes), true);
}

Movie Movie::parse(ByteView bytes) { return decode(bytes); }

Movie Movie::decode(ByteView bytes, Bytes&& owned, bool recover)
{
    if (bytes.size() < 8 || bytes[1] != 'W' || bytes[2] != 'S' ||
        (bytes[0] != 'F' && bytes[0] != 'C' && bytes[0] != 'Z'))
        throw std::runtime_error("Signature SWF invalide. Formats reconnus : FWS, CWS et ZWS.");
    if (bytes.size() > max_file_size)
        throw std::runtime_error("La taille maximale prise en charge est de 256 Mio.");
    Reader input(bytes);
    input.skip(4);
    const auto size = input.u32();
    if (size < 15 || size > max_file_size)
        throw std::runtime_error("Taille SWF déclarée invalide ou supérieure à 256 Mio.");

    Movie movie;
    auto& header = movie.header_;
    header.compression = static_cast<char>(bytes.front());
    header.version = bytes[3];
    header.stored_size = bytes.size();
    header.expanded_size = size;
    std::string inflate_failure;
    if (header.compression == 'F')
    {
        input.take(size - 8);
        if (owned.empty())
            append(movie.bytes_, bytes.first(size));
        else
        {
            owned.resize(size);
            movie.bytes_ = std::move(owned);
        }
    }
    else
    {
        movie.bytes_.resize(size);
        std::ranges::copy(bytes.first(8), movie.bytes_.begin());
        auto body = std::span{movie.bytes_}.subspan(8);
        if (header.compression == 'C')
        {
            const auto compressed = input.take(input.remaining());
            try { inflate_zlib(compressed, body); }
            catch (const std::runtime_error& error)
            {
                if (!recover)
                    throw;
                inflate_failure = error.what();
                try { movie.bytes_.resize(8 + recover_zlib_body(compressed, body)); }
                catch (const std::runtime_error&) { throw std::runtime_error(inflate_failure); }
            }
        }
        else
        {
            const auto packed_size = input.u32();
            const auto props = input.take(5);
            const auto packed = input.take(input.remaining());
            // Both conventions occur in published SWFs.
            if (packed_size != packed.size() && packed_size != packed.size() + props.size())
                throw std::runtime_error("Taille du flux LZMA incorrecte.");
            inflate_lzma(props, packed, body);
        }
        movie.bytes_.front() = 'F';
    }

    Reader fields(ByteView{movie.bytes_}.subspan(8));
    BitReader rect(fields);
    const auto bits = rect.unsigned_bits(5);
    header.left = rect.signed_bits(bits);
    header.right = rect.signed_bits(bits);
    header.top = rect.signed_bits(bits);
    header.bottom = rect.signed_bits(bits);
    header.frames_per_second = fields.u16() / 256.0;
    header.frame_count = fields.u16();
    movie.tag_offset_ = 8 + fields.position();
    const auto decoded_size = movie.bytes_.size();
    const auto usable_size = movie.read_tags(movie.tag_offset_, decoded_size, {}, 0, !inflate_failure.empty());
    if (!inflate_failure.empty())
    {
        const auto frames = std::ranges::count_if(movie.tags_, [](const Tag& tag) { return !tag.parent && tag.code == 1; });
        if (!frames || frames > UINT16_MAX)
            throw std::runtime_error(inflate_failure + " Aucun nombre valide d’images complètes n’a été récupéré.");
        const auto declared_frames = header.frame_count;
        const auto recovered_end = !movie.tags_.empty() && movie.tags_.back().code == 0 && !movie.tags_.back().parent;
        movie.bytes_.resize(usable_size);
        if (!recovered_end)
        {
            if (usable_size > max_file_size - 2 || movie.tags_.size() == 250'000)
                throw std::runtime_error(inflate_failure);
            put16(movie.bytes_, 0);
            movie.tags_.push_back({0, Category::timeline, usable_size, usable_size + 2, 0, {}, {}, {}, movie.tags_.size() + 1});
        }
        header.frame_count = static_cast<unsigned>(frames);
        header.expanded_size = movie.bytes_.size();
        for (unsigned index = 0; index < 4; ++index)
            movie.bytes_[4 + index] = static_cast<std::uint8_t>(header.expanded_size >> (index * 8));
        movie.bytes_[movie.tag_offset_ - 2] = static_cast<std::uint8_t>(frames);
        movie.bytes_[movie.tag_offset_ - 1] = static_cast<std::uint8_t>(frames >> 8);
        movie.recovery_notice_ = std::format(
            "Récupération du SWF CWS : {} {} images complètes récupérées sur {} annoncées, {} octets finaux ignorés.",
            inflate_failure, frames, declared_frames, decoded_size - usable_size);
    }
    movie.resolve_names();
    return movie;
}

std::size_t Movie::read_tags(std::size_t start, std::size_t end, std::optional<std::size_t> parent, unsigned depth,
    bool recover_tail)
{
    if (depth > 64)
        throw std::runtime_error("Trop de niveaux de sprites imbriqués.");
    Reader input(ByteView{bytes_}.subspan(start, end - start));
    while (input.remaining())
    {
        if (tags_.size() == 250'000)
            throw std::runtime_error("Ce SWF dépasse la limite de 250 000 tags.");
        const auto header_offset = start + input.position();
        const auto index = tags_.size();
        try
        {
            const auto record = input.u16();
            const auto code = static_cast<unsigned>(record >> 6);
            const auto short_size = static_cast<unsigned>(record & 63);
            const auto size = short_size == 63 ? input.u32() : short_size;
            const auto offset = start + input.position();
            const auto payload = input.take(size);
            if (code == 0 && size != 0)
                throw std::runtime_error("Tag End invalide.");
            if (recover_tail && code == 1 && size != 0)
                throw std::runtime_error("Tag ShowFrame invalide.");
            const auto& type = type_for(code);
            Tag tag{code, type.category, header_offset, offset, size, parent, {}, {}, index + 1};
            if (type.character && payload.size() >= 2)
                tag.character_id = Reader(payload).u16();
            tags_.push_back(std::move(tag));
            if (code == 0)
                return start + input.position();
            if (code == 39)
            {
                if (size < 4)
                    throw std::runtime_error("En-tête DefineSprite tronqué.");
                read_tags(offset + 4, offset + size, index, depth + 1);
                tags_[index].next_sibling = tags_.size();
            }
        }
        catch (const std::runtime_error&)
        {
            if (!recover_tail)
                throw;
            tags_.resize(index);
            return header_offset;
        }
    }
    if (recover_tail)
        return end;
    throw std::runtime_error("Le flux SWF ne contient pas de tag End.");
}

void Movie::resolve_names()
{
    std::unordered_map<unsigned, std::string> symbols;
    for (std::size_t i = 0; i < tags_.size(); ++i)
    {
        auto& tag = tags_[i];
        Reader input(data(i));
        try
        {
            if (tag.code == 56 || tag.code == 76)
            {
                const auto count = input.u16();
                for (unsigned j = 0; j < count; ++j)
                {
                    const auto id = input.u16();
                    auto name = input.cstring();
                    if (name.size() <= 4096)
                    {
                        if (!id && tag.code == 76 && !tag.parent && !name.empty())
                            document_class_ = name;
                        if (id && tag.code == 76 && !name.empty())
                            resource_scripts_[id].emplace_back(name);
                        symbols[id] = std::move(name);
                    }
                }
            }
            if (tag.code == 40)
            {
                const auto id = input.u16();
                auto name = input.cstring();
                if (!name.empty() && name.size() <= 4096)
                    symbols.try_emplace(id, std::move(name));
            }
            if (tag.code == 59)
            {
                const auto id = input.u16();
                if (id && input.remaining() && input.u8() != 0)
                    resource_scripts_[id].emplace_back(i);
            }
            if (tag.code == 12 && tag.parent && input.remaining() && input.u8() != 0)
                if (const auto& parent = tags_[*tag.parent]; parent.code == 39 && parent.character_id)
                    resource_scripts_[*parent.character_id].emplace_back(i);
            if (tag.code == 82)
                input.skip(4);
            if (tag.code == 82 || tag.code == 43)
            {
                tag.name = input.cstring();
                if (tag.name.size() > 4096)
                    tag.name.clear();
            }
        }
        catch (const std::runtime_error&)
        {
            // Invalid metadata should not prevent the raw tag from being inspected.
        }
    }
    for (std::size_t i = 0; i < tags_.size(); ++i)
    {
        auto& tag = tags_[i];
        if (tag.character_id)
        {
            characters_.try_emplace(*tag.character_id, i);
            if (const auto found = symbols.find(*tag.character_id); found != symbols.end())
                tag.name = found->second;
            if ((tag.code == 7 || tag.code == 34) && has_avm1_actions(*this, i))
                resource_scripts_[*tag.character_id].emplace_back(i);
        }
    }
    if (supports_avm1_classes(*this))
    {
        std::unordered_map<std::string, std::size_t> classes;
        for (std::size_t index = 0; index < tags_.size(); ++index)
            if (const auto name = avm1_class_name(*this, index); !name.empty())
                classes.try_emplace(std::string(name), index);
        for (auto& [id, links] : resource_scripts_)
            if (const auto qualified = avm1_resource_class(*this, id))
                if (const auto found = classes.find(*qualified); found != classes.end())
                    links.emplace_back(found->second);
    }
    for (auto& [id, links] : resource_scripts_)
    {
        std::ranges::sort(links);
        links.erase(std::ranges::unique(links).begin(), links.end());
        if (const auto index = character(id))
            for (const auto& link : links)
                if (const auto name = std::get_if<std::string>(&link))
                    class_resources_[*name].push_back(*index);
                else
                    action_resources_[std::get<std::size_t>(link)].push_back(*index);
    }
    for (auto& [name, resources] : class_resources_)
        std::ranges::sort(resources);
    for (auto& [tag, resources] : action_resources_)
        std::ranges::sort(resources);
}

std::optional<std::size_t> Movie::character(unsigned id) const
{
    const auto found = characters_.find(id);
    return found == characters_.end() ? std::nullopt : std::optional{found->second};
}

std::span<const ResourceScript> Movie::resource_scripts(std::size_t index) const
{
    const auto id = tags_.at(index).character_id;
    if (id)
        if (const auto found = resource_scripts_.find(*id); found != resource_scripts_.end())
            return found->second;
    return {};
}

std::span<const std::size_t> Movie::script_resources(const ResourceScript& script) const
{
    if (const auto name = std::get_if<std::string>(&script))
    {
        const auto found = class_resources_.find(*name);
        if (found != class_resources_.end())
            return found->second;
    }
    else
    {
        const auto found = action_resources_.find(std::get<std::size_t>(script));
        if (found != action_resources_.end())
            return found->second;
    }
    return {};
}

ByteView Movie::data(std::size_t index) const
{
    const auto& tag = tags_.at(index);
    return ByteView{bytes_}.subspan(tag.offset, tag.size);
}

Movie Movie::replace_binary(std::size_t index, ByteView replacement) const
{
    const auto& target = tags_.at(index);
    if (target.code != 87 || target.size < 6)
        throw std::runtime_error("Seul le contenu d’un tag DefineBinaryData peut être remplacé.");
    if (replacement.size() > max_file_size - 6)
        throw std::runtime_error("Le remplacement est trop volumineux.");

    Bytes payload;
    payload.reserve(replacement.size() + 6);
    append(payload, data(index).first(6));
    append(payload, replacement);
    return replace_tag(index, payload);
}

Movie Movie::replace_tag(std::size_t index, ByteView replacement, std::optional<unsigned> new_code) const
{
    const auto& target = tags_.at(index);
    if (replacement.size() > max_file_size || target.code == 0 ||
        (new_code && (!*new_code || *new_code >= 1024 || *new_code == 39 || target.code == 39)))
        throw std::runtime_error("Le contenu de ce tag ne peut pas être remplacé.");
    std::vector<std::pair<std::size_t, std::size_t>> edits;
    std::size_t new_size = replacement.size();
    for (std::optional current{index}; current; current = tags_[*current].parent)
    {
        const auto& tag = tags_[*current];
        edits.emplace_back(*current, new_size);
        const auto new_record_size = new_size + (new_size >= 63 || tag.offset - tag.header_offset == 6 ? 6 : 2);
        const auto old_record_size = tag.offset + tag.size - tag.header_offset;
        const auto parent_size = tag.parent ? tags_[*tag.parent].size : bytes_.size();
        new_size = parent_size - old_record_size + new_record_size;
    }
    if (new_size > max_file_size)
        throw std::runtime_error("Le SWF modifié dépasse 256 Mio.");

    Bytes updated;
    updated.reserve(new_size);
    const ByteView all{bytes_};
    std::size_t cursor = 0;
    for (auto edit = edits.rbegin(); edit != edits.rend(); ++edit)
    {
        const auto& tag = tags_[edit->first];
        append(updated, all.subspan(cursor, tag.header_offset - cursor));
        const auto code = edit->first == index ? new_code.value_or(tag.code) : tag.code;
        put_tag_header(updated, code, edit->second, tag.offset - tag.header_offset == 6);
        cursor = tag.offset;
    }
    append(updated, replacement);
    append(updated, all.subspan(target.offset + target.size));
    for (unsigned i = 0; i < 4; ++i)
        updated[4 + i] = static_cast<std::uint8_t>(updated.size() >> (8 * i));
    return decode(updated, std::move(updated));
}

Movie Movie::insert_root_tag(std::size_t before, unsigned code, ByteView payload) const
{
    const auto& next = tags_.at(before);
    if (next.parent || !code || code > 1023 || max_file_size - bytes_.size() < 6 ||
        payload.size() > max_file_size - bytes_.size() - 6)
        throw std::runtime_error("Invalid root SWF tag insertion.");
    Bytes updated;
    const ByteView all{bytes_};
    updated.reserve(all.size() + payload.size() + 6);
    append(updated, all.first(next.header_offset));
    put_tag_header(updated, code, payload.size(), false);
    append(updated, payload);
    append(updated, all.subspan(next.header_offset));
    for (unsigned i = 0; i < 4; ++i)
        updated[4 + i] = static_cast<std::uint8_t>(updated.size() >> (8 * i));
    return decode(updated, std::move(updated));
}

Movie Movie::insert_timeline_records(std::size_t before, ByteView records, std::optional<unsigned> count) const
{
    const auto& next = tags_.at(before);
    if (records.empty() || (count && (!*count || *count > UINT16_MAX)))
        throw std::runtime_error("Insertion de timeline invalide.");
    const auto patch_count = [count](Bytes& bytes, std::size_t offset)
    {
        if (count)
        {
            bytes[offset] = static_cast<std::uint8_t>(*count);
            bytes[offset + 1] = static_cast<std::uint8_t>(*count >> 8);
        }
    };
    if (next.parent)
    {
        const auto sprite = *next.parent;
        const auto original = data(sprite);
        const auto offset = next.header_offset - tags_[sprite].offset;
        Bytes payload;
        append(payload, original.first(offset));
        append(payload, records);
        append(payload, original.subspan(offset));
        patch_count(payload, 2);
        return replace_tag(sprite, payload);
    }
    const ByteView original = bytes_;
    Bytes updated;
    append(updated, original.first(next.header_offset));
    append(updated, records);
    append(updated, original.subspan(next.header_offset));
    patch_count(updated, tag_offset_ - 2);
    for (unsigned i = 0; i < 4; ++i)
        updated[4 + i] = static_cast<std::uint8_t>(updated.size() >> (8 * i));
    return decode(updated, std::move(updated));
}

namespace
{
void write_stage_header(Bytes& bytes, const StageSettings& stage, unsigned frames)
{
    const std::array bounds{stage.left, stage.right, stage.top, stage.bottom};
    unsigned width = 1;
    for (const auto edge : bounds)
        width = std::max(width, signed_width(edge));
    const auto maximum_rate = static_cast<double>(UINT16_MAX) / 256;
    if (width > 31 || stage.left >= stage.right || stage.top >= stage.bottom ||
        !std::isfinite(stage.fps) || stage.fps < 1.0 / 256 || stage.fps > maximum_rate || frames > UINT16_MAX)
        throw std::runtime_error("Dimensions ou cadence de scène invalides.");
    BitWriter bits(bytes);
    bits.bits(width, 5);
    for (const auto edge : bounds)
        bits.signed_bits(edge, width);
    put16(bytes, static_cast<std::uint16_t>(std::lround(stage.fps * 256)));
    put16(bytes, static_cast<std::uint16_t>(frames));
}

void swf_length(Bytes& bytes)
{
    for (unsigned i = 0; i < 4; ++i)
        bytes[4 + i] = static_cast<std::uint8_t>(bytes.size() >> (8 * i));
}
}

Movie Movie::create(const StageSettings& stage, bool action_script_3)
{
    Bytes bytes{'F', 'W', 'S', 10, 0, 0, 0, 0};
    write_stage_header(bytes, stage, 1);
    put_tag_header(bytes, 69, 4);
    put32(bytes, action_script_3 ? 8u : 0u);
    put_tag_header(bytes, 9, 3);
    append(bytes, stage.background);
    put_tag_header(bytes, 1, 0);
    put_tag_header(bytes, 0, 0);
    swf_length(bytes);
    return decode(bytes, std::move(bytes));
}

StageSettings Movie::stage_settings() const
{
    const auto& h = header();
    StageSettings stage{h.left, h.right, h.top, h.bottom, h.frames_per_second};
    for (std::size_t i = 0; i < tags_.size() && tags_[i].code != 1 && tags_[i].code != 0; i = tags_[i].next_sibling)
        if (tags_[i].code == 9 && tags_[i].size == 3)
            std::ranges::copy(data(i), stage.background.begin());
    return stage;
}

Movie Movie::replace_stage_settings(const StageSettings& stage, std::optional<std::size_t>& insertion) const
{
    insertion.reset();
    const auto original = uncompressed();
    Bytes updated(original.begin(), original.begin() + 8);
    write_stage_header(updated, stage, header_.frame_count);
    if (stage.background == stage_settings().background)
        append(updated, original.subspan(tag_offset_));
    else
    {
        std::optional<std::size_t> background;
        std::size_t first_frame = 0;
        for (; first_frame < tags_.size() && tags_[first_frame].code != 1 && tags_[first_frame].code != 0;
            first_frame = tags_[first_frame].next_sibling)
            if (tags_[first_frame].code == 9 && tags_[first_frame].size == 3)
                background = first_frame;
        if (!background && first_frame == tags_.size())
            throw std::runtime_error("Impossible de localiser la scène principale.");
        const auto& destination = tags_[background.value_or(first_frame)];
        append(updated, original.subspan(tag_offset_, destination.header_offset - tag_offset_));
        put_tag_header(updated, 9, 3);
        append(updated, stage.background);
        append(updated, original.subspan(background ? destination.offset + destination.size : destination.header_offset));
        if (!background)
            insertion = first_frame;
    }
    swf_length(updated);
    return decode(updated, std::move(updated));
}

Movie Movie::replace_root_records(ByteView records) const
{
    const auto original = uncompressed();
    Bytes updated(original.begin(), original.begin() + tag_offset_);
    append(updated, records);
    swf_length(updated);
    return decode(updated, std::move(updated));
}

Bytes Movie::compressed() const
{
    Bytes result;
    const auto header = uncompressed().first(8);
    const auto packed = deflate_zlib(uncompressed().subspan(8));
    result.reserve(packed.size() + header.size());
    append(result, header);
    append(result, packed);
    result[0] = 'C';
    result[3] = (std::max)(std::uint8_t{6}, result[3]);
    return result;
}

std::string hex_dump(ByteView bytes, std::size_t limit)
{
    std::string output;
    const auto count = (std::min)(bytes.size(), limit);
    for (std::size_t offset = 0; offset < count; offset += 16)
    {
        output += std::format("{:08X}  ", offset);
        std::string ascii;
        for (std::size_t i = offset; i < offset + 16; ++i)
        {
            if (i == offset + 8)
                output += ' ';
            if (i >= count)
            {
                output += "   ";
                continue;
            }
            const auto byte = bytes[i];
            output += std::format("{:02X} ", byte);
            ascii += byte >= 32 && byte < 127 ? static_cast<char>(byte) : '.';
        }
        output += " │ " + ascii + '\n';
    }
    if (bytes.size() > limit)
        output += std::format("\n… {} octets supplémentaires.\n", bytes.size() - limit);
    return output;
}

std::string inspect(const Movie& movie, std::size_t index)
{
    const auto& tag = movie.tags().at(index);
    auto detail = std::format("{} ({})\nPosition dans le SWF décompressé : 0x{:X}\nTaille du contenu : {} octets\n",
        tag_name(tag.code), tag.code, tag.offset, tag.size);
    if (tag.character_id)
        detail += std::format("ID du caractère : {}\n", *tag.character_id);
    if (!tag.name.empty())
        detail += std::format("Nom : {}\n", tag.name);
    if (tag.parent)
        detail += std::format("Sprite parent : tag {}\n", *tag.parent);
    try
    {
        Reader input(movie.data(index));
        const auto entries = [&](std::string_view title)
        {
            const auto count = input.v32();
            detail += std::format("{} : {}\n", title, count);
            if (count > input.remaining() / 2)
                throw std::runtime_error("Nombre d’entrées du tag invalide.");
            for (unsigned i = 0; i < count; ++i)
            {
                const auto frame = input.v32();
                const auto label = input.cstring();
                if (i < 128)
                    detail += std::format("  Image {} · {:.200s}\n", static_cast<std::uint64_t>(frame) + 1, label);
            }
            if (count > 128)
                detail += std::format("  … {} autres\n", count - 128);
        };
        switch (tag.code)
        {
        case 4: case 5:
        {
            const auto id = input.u16();
            detail += std::format("Caractère : {} · profondeur : {}\n", id, input.u16());
            break;
        }
        case 9:
        {
            const auto r = input.u8(), g = input.u8(), b = input.u8();
            detail += std::format("Couleur de fond : #{:02X}{:02X}{:02X}\n", r, g, b);
            break;
        }
        case 18: case 45:
        {
            input.skip(1);
            const auto flags = input.u8();
            constexpr unsigned rates[]{5512, 11025, 22050, 44100};
            const auto samples = input.u16();
            detail += std::format("Compression audio : {} · {} Hz · {} canaux\nÉchantillons par bloc : {}\n",
                flags >> 4, rates[(flags >> 2) & 3], 1 + (flags & 1), samples);
            if ((flags >> 4) == 2)
                detail += std::format("Décalage MP3 : {} échantillons\n", std::bit_cast<std::int16_t>(input.u16()));
            break;
        }
        case 26: case 70: case 94:
        {
            const auto flags = input.u8(), extra = tag.code == 26 ? std::uint8_t{0} : input.u8();
            detail += std::format("Profondeur : {} · déplacement : {}\n", input.u16(), flags & 1 ? "oui" : "non");
            if (extra & 8)
                detail += std::format("Classe : {:.200s}\n", input.cstring());
            if (flags & 2)
                detail += std::format("Caractère : {}\n", input.u16());
            break;
        }
        case 28: detail += std::format("Profondeur : {}\n", input.u16()); break;
        case 39:
            input.skip(2);
            detail += std::format("Images du sprite : {}\n", input.u16());
            break;
        case 43:
            input.cstring();
            if (input.remaining())
                detail += std::format("Ancre nommée : {}\n", input.u8() ? "oui" : "non");
            break;
        case 56: case 57: case 71: case 76:
        {
            if (tag.code == 57 || tag.code == 71)
                detail += std::format("Fichier source : {:.200s}\n", input.cstring());
            if (tag.code == 71)
                input.skip(2);
            const auto count = input.u16();
            detail += std::format("Symboles : {}\n", count);
            for (unsigned i = 0; i < count && i < 128; ++i)
            {
                const auto id = input.u16();
                detail += std::format("  #{} · {:.200s}\n", id, input.cstring());
            }
            if (count > 128)
                detail += std::format("  … {} autres\n", count - 128);
            break;
        }
        case 60:
        {
            input.skip(2);
            const auto frames = input.u16(), width = input.u16(), height = input.u16();
            const auto flags = input.u8(), codec = input.u8();
            detail += std::format("Vidéo : {} × {} px · {} images · codec {}\nLissage : {} · filtrage : {}\n",
                width, height, frames, codec, flags & 1 ? "oui" : "non", (flags >> 1) & 7);
            break;
        }
        case 61:
        {
            const auto id = input.u16();
            const auto frame = input.u16();
            detail += std::format("Flux vidéo #{} · image {} · {} octets encodés\n", id, frame, input.remaining());
            break;
        }
        case 65:
        {
            const auto depth = input.u16();
            detail += std::format("Profondeur de récursion : {} · délai maximal : {} s\n", depth, input.u16());
            break;
        }
        case 69:
        {
            const auto flags = input.u32();
            detail += std::format("ActionScript 3 : {} · réseau : {} · métadonnées : {}\n",
                flags & 8 ? "oui" : "non", flags & 1 ? "oui" : "non", flags & 16 ? "oui" : "non");
            break;
        }
        case 86:
            entries("Scènes");
            entries("Étiquettes d’image");
            break;
        default: break;
        }
    }
    catch (const std::runtime_error& error) { detail += std::format("Lecture des champs interrompue : {}\n", error.what()); }
    return detail;
}

std::string summarize(const Movie& movie)
{
    const auto& h = movie.header();
    auto summary = std::format("{}WS • SWF {}\nScène : {:g} × {:g} px, origine ({:g}, {:g})\n"
        "Cadence : {:g} i/s · {} images\nTaille stockée : {} octets\n"
        "Taille décompressée : {} octets\nTags : {}\n", h.compression, h.version,
        (static_cast<double>(h.right) - h.left) / 20.0, (static_cast<double>(h.bottom) - h.top) / 20.0,
        h.left / 20.0, h.top / 20.0,
        h.frames_per_second, h.frame_count, h.stored_size, h.expanded_size, movie.tags().size());
    if (movie.document_class())
        summary += std::format("Classe du document : {}\n", *movie.document_class());
    return summary;
}
}
