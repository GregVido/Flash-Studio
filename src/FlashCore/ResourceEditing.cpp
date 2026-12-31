#include "ResourceEditing.hpp"

#include "Binary.hpp"
#include "ClassEditing.hpp"
#include "Abc.hpp"
#include "ShapeEditing.hpp"

#include <bitset>
#include <charconv>

namespace flash
{
namespace
{
template<typename Read>
void symbol_names(const Movie& movie, Read read)
{
    for (std::size_t index = 0; index < movie.tags().size(); index = movie.tags()[index].next_sibling)
    {
        const auto code = movie.tags()[index].code;
        if (code != 56 && code != 57 && code != 71 && code != 76)
            continue;
        Reader input(movie.data(index));
        if (code == 57 || code == 71)
            input.cstring();
        if (code == 71)
            input.skip(2);
        const auto count = input.u16();
        for (unsigned j = 0; j < count; ++j)
        {
            const auto id = input.u16();
            read(code, id, input.cstring());
        }
    }
}

std::string fold_export_name(std::string_view text, unsigned version)
{
    std::string result(text);
    if (version <= 6)
        for (auto& ch : result)
            if (ch >= 'A' && ch <= 'Z')
                ch += 'a' - 'A';
    return result;
}

std::string_view trim(std::string_view line)
{
    const auto start = line.find_first_not_of(" \t\r");
    return start == std::string_view::npos ? std::string_view{} :
        line.substr(start, line.find_last_not_of(" \t\r") - start + 1);
}

void action(Bytes& bytes, unsigned opcode, ByteView payload)
{
    if (payload.size() > UINT16_MAX)
        throw std::runtime_error("Opérande AVM1 trop longue.");
    bytes.push_back(static_cast<std::uint8_t>(opcode));
    put16(bytes, static_cast<std::uint16_t>(payload.size()));
    append(bytes, payload);
}

std::optional<std::string> string_argument(std::string_view input)
{
    if (input.size() < 2 || (input.front() != '"' && input.front() != '\'') || input.front() != input.back())
        return {};
    const auto quote = input.front();
    input = input.substr(1, input.size() - 2);
    std::string value;
    for (std::size_t i = 0; i < input.size(); ++i)
    {
        auto ch = input[i];
        if (ch == quote || ch == '\0')
            return {};
        if (ch == '\\')
        {
            if (++i == input.size())
                return {};
            ch = input[i];
            switch (ch)
            {
            case 'n': ch = '\n'; break;
            case 'r': ch = '\r'; break;
            case 't': ch = '\t'; break;
            case '\\': case '"': case '\'': break;
            default: return {};
            }
        }
        value.push_back(ch);
    }
    return value;
}
}

static std::bitset<65536> occupied_characters(const Movie& movie)
{
    std::bitset<65536> occupied;
    occupied.set(0);
    for (const auto& tag : movie.tags())
        if (tag.character_id)
            occupied.set(*tag.character_id);
    symbol_names(movie, [&](unsigned, unsigned id, const std::string&) { occupied.set(id); });
    for (std::size_t i = 0; i < movie.tags().size(); i = movie.tags()[i].next_sibling)
        if (movie.tags()[i].code == 40 && movie.tags()[i].size >= 2)
            occupied.set(Reader(movie.data(i)).u16());
    return occupied;
}

unsigned available_character_id(const Movie& movie)
{
    const auto occupied = occupied_characters(movie);
    for (unsigned id = 1; id <= UINT16_MAX; ++id)
        if (!occupied.test(id))
            return id;
    throw std::runtime_error("Aucun identifiant de symbole disponible.");
}

std::vector<std::pair<unsigned, unsigned>> available_character_ranges(const Movie& movie)
{
    const auto occupied = occupied_characters(movie);
    std::vector<std::pair<unsigned, unsigned>> result;
    for (unsigned id = 1; id <= UINT16_MAX; ++id)
    {
        if (occupied.test(id)) continue;
        const auto first = id;
        while (id < UINT16_MAX && !occupied.test(id + 1)) ++id;
        result.emplace_back(first, id);
    }
    return result;
}

std::shared_ptr<const SymbolCopy> copy_symbol(const Movie& movie, unsigned id)
{
    const auto index = movie.character(id);
    const auto& tags = movie.tags();
    if (!index || tags[*index].parent || !can_place_character(tags[*index].code) ||
        tags[*index].code == 60 || tags[*index].size < 2)
        throw std::runtime_error("Impossible de dupliquer ce symbole.");
    auto copy = std::make_shared<SymbolCopy>();
    const auto add = [&](std::size_t tag)
    {
        const auto data = movie.data(tag);
        copy->records.emplace_back(tags[tag].code, Bytes(data.begin(), data.end()));
    };
    add(*index);
    // Button sounds and colors, text rendering and 9-slice scaling are
    // external to the definition. Do not copy linkage or initialization tags.
    for (std::size_t i = 0; i < tags.size(); i = tags[i].next_sibling)
    {
        const auto code = tags[i].code;
        if ((code == 17 || code == 23 || code == 74 || code == 78) &&
            tags[i].size >= 2 && Reader(movie.data(i)).u16() == id)
            add(i);
    }
    return copy;
}

Movie declare_symbols(const Movie& movie, std::span<const SymbolDraft> drafts)
{
    if (movie.header().version < 3 || drafts.empty() || movie.tags().empty() || movie.tags().back().code != 0)
        throw std::runtime_error("Impossible de créer les symboles dans ce SWF.");
    auto occupied = occupied_characters(movie);
    Bytes records;
    for (const auto& draft : drafts)
    {
        if (draft.id > UINT16_MAX || occupied.test(draft.id) || draft.name.empty() ||
            draft.name.size() > 1024 || draft.name.find('\0') != std::string::npos)
            throw std::runtime_error("Identifiant ou nom du symbole invalide.");
        occupied.set(draft.id);
        const auto id = static_cast<std::uint16_t>(draft.id);
        if (draft.copy)
        {
            for (const auto& [code, data] : draft.copy->records)
            {
                if (data.size() < 2 || records.size() + data.size() > 256u * 1024 * 1024)
                    throw std::runtime_error("Copie de symbole invalide ou trop volumineuse.");
                put_tag_header(records, code, data.size());
                put16(records, id);
                records.insert(records.end(), data.begin() + 2, data.end());
            }
        }
        else if (draft.button)
        {
            put_tag_header(records, 34, 6);
            put16(records, id);
            records.insert(records.end(), 4, 0); // flags, ActionOffset, end of button records
        }
        else
        {
            put_tag_header(records, 39, 8);
            put16(records, id);
            put16(records, 1);
            put_tag_header(records, 1, 0);
            put_tag_header(records, 0, 0);
        }
        // NameCharacter labels the library entry without binding a script or
        // exposing an unwanted ExportAssets identifier to ActionScript.
        put_tag_header(records, 40, draft.name.size() + 3);
        put16(records, id);
        records.insert(records.end(), draft.name.begin(), draft.name.end());
        records.push_back(0);
    }
    // Keep existing indices stable. The placement pass moves declarations
    // and their dependencies ahead of the first frame that needs them.
    return movie.insert_timeline_records(movie.tags().size() - 1, records);
}

ResourceEdit insert_symbol(const Movie& movie, unsigned code, ByteView payload, std::optional<std::size_t> before)
{
    const auto& tags = movie.tags();
    if (!before)
        for (std::size_t i = 0; i < tags.size(); i = tags[i].next_sibling)
            if (tags[i].code == 1 || tags[i].code == 0 || (code != 39 && tags[i].character_id))
            {
                before = i;
                break;
            }
    if (!before)
        throw std::runtime_error("Impossible de localiser la bibliothèque du SWF.");
    auto updated = movie.insert_root_tag(*before, code, payload);
    const auto added = updated.tags().at(*before).next_sibling - *before;
    return {std::move(updated), *before, std::vector<std::size_t>(added, *before)};
}

ResourceEdit create_sprite(const Movie& movie)
{
    if (movie.header().version < 3)
        throw std::runtime_error("Les symboles MovieClip nécessitent un SWF de version 3 ou supérieure.");
    Bytes payload;
    put16(payload, static_cast<std::uint16_t>(available_character_id(movie)));
    put16(payload, 1);
    put_tag_header(payload, 1, 0);
    put_tag_header(payload, 0, 0);
    return insert_symbol(movie, 39, payload);
}

ResourceEdit create_binary(const Movie& movie, ByteView bytes)
{
    if (movie.header().version < 9)
        throw std::runtime_error("Les ressources binaires nécessitent un SWF de version 9 ou supérieure.");
    Bytes payload;
    put16(payload, static_cast<std::uint16_t>(available_character_id(movie)));
    put32(payload, 0);
    append(payload, bytes);
    return insert_symbol(movie, 87, payload);
}

bool can_replace_raw_data(unsigned code) noexcept
{
    switch (code)
    {
    case 0: case 1: case 39: case 56: case 57: case 69: case 71: case 76: case 86:
        return false;
    default:
        return true;
    }
}

ResourceEdit replace_raw_data(const Movie& movie, std::size_t index, ByteView bytes)
{
    const auto& tag = movie.tags().at(index);
    if (!can_replace_raw_data(tag.code))
        throw std::runtime_error("Ce tag doit être modifié avec son éditeur dédié.");
    if (tag.character_id && (bytes.size() < 2 || Reader(bytes).u16() != *tag.character_id))
        throw std::runtime_error("Conservez l’identifiant du symbole dans le contenu importé.");
    if (tag.code == 87 && bytes.size() < 6)
        throw std::runtime_error("En-tête de ressource binaire tronqué.");
    if (tag.code == 9 && bytes.size() != 3)
        throw std::runtime_error("Une couleur de fond SWF contient exactement trois octets.");
    auto updated = movie.replace_tag(index, bytes);
    if (tag.code == 72 || tag.code == 82)
        (void)AbcModule(abc_bytecode(updated, index));
    else if (is_editable_shape(tag.code))
        (void)read_shape_drawing(tag.code, bytes);
    else if (tag.code == 37 || tag.code == 11 || tag.code == 33)
        (void)extract_text(updated, index);
    return {std::move(updated), index, {}};
}

std::optional<std::string> export_identifier(const Movie& movie, unsigned character)
{
    std::optional<std::string> result;
    symbol_names(movie, [&](unsigned code, unsigned id, const std::string& name)
    {
        if (code == 56 && id == character)
            result = name;
    });
    return result;
}

ResourceEdit assign_export_identifier(const Movie& movie, unsigned character, std::string_view name)
{
    const auto index = movie.character(character);
    if (!index || movie.tags()[*index].parent || movie.header().version < 5 || supports_as3_class_creation(movie))
        throw std::runtime_error("Cet identifiant nécessite un symbole de bibliothèque AVM1 et un SWF de version 5 ou supérieure.");
    if (name.empty() || name.size() > 255 || name.starts_with("__Packages.") ||
        std::ranges::any_of(name, [](unsigned char ch) { return ch <= 32 || ch >= 127; }))
        throw std::runtime_error("Saisissez un identifiant sans espaces ni caractères non ASCII.");
    const auto version = movie.header().version;
    const auto key = fold_export_name(name, version);
    symbol_names(movie, [&](unsigned code, unsigned id, const std::string& current)
    {
        if (code == 56 && id == character)
            throw std::runtime_error("Ce symbole possède déjà un identifiant d’export.");
        if (code != 76 && fold_export_name(current, version) == key)
            throw std::runtime_error("Cet identifiant d’export est déjà utilisé.");
    });
    const auto before = movie.tags()[*index].next_sibling;
    Bytes payload;
    put16(payload, 1);
    put16(payload, static_cast<std::uint16_t>(character));
    payload.insert(payload.end(), name.begin(), name.end());
    payload.push_back(0);
    return {movie.insert_root_tag(before, 56, payload), *index, {before}};
}

Bytes compile_frame_commands(std::string_view source, unsigned swf_version)
{
    if (source.size() > UINT16_MAX)
        throw std::runtime_error("Le script d’image est trop long.");
    Bytes bytes;
    for (unsigned number = 1; !source.empty(); ++number)
    {
        const auto newline = source.find('\n');
        auto line = trim(source.substr(0, newline));
        source = newline == std::string_view::npos ? std::string_view{} : source.substr(newline + 1);
        if (line.empty() || line.starts_with("//"))
            continue;
        if (line.ends_with(';'))
            line = trim(line.substr(0, line.size() - 1));
        const auto begin = line.find('(');
        const auto invalid = [number]
        {
            return std::runtime_error(std::format("Commande AVM1 ou argument invalide à la ligne {}.", number));
        };
        if (begin == std::string_view::npos || !line.ends_with(')'))
            throw invalid();
        const auto command = trim(line.substr(0, begin));
        const auto argument = trim(line.substr(begin + 1, line.size() - begin - 2));
        if (argument.empty())
        {
            if (command == "nextFrame") bytes.push_back(4);
            else if (command == "prevFrame") bytes.push_back(5);
            else if (command == "play") bytes.push_back(6);
            else if (command == "stop") bytes.push_back(7);
            else if (command == "stopAllSounds") bytes.push_back(9);
            else throw invalid();
            continue;
        }
        Bytes payload;
        if (command == "gotoAndStop" || command == "gotoAndPlay")
        {
            unsigned frame = 0;
            const auto parsed = std::from_chars(argument.data(), argument.data() + argument.size(), frame);
            if (parsed.ec == std::errc{} && parsed.ptr == argument.data() + argument.size() && frame && frame <= UINT16_MAX)
            {
                put16(payload, static_cast<std::uint16_t>(frame - 1));
                action(bytes, 0x81, payload);
            }
            else if (const auto label = string_argument(argument); label && !label->empty() &&
                (swf_version >= 6 || std::ranges::none_of(*label, [](unsigned char ch) { return ch >= 128; })))
            {
                payload.insert(payload.end(), label->begin(), label->end());
                payload.push_back(0);
                action(bytes, 0x8C, payload);
            }
            else throw invalid();
            bytes.push_back(command == "gotoAndPlay" ? 6 : 7);
        }
        else if (const auto text = string_argument(argument); command == "trace" && text && swf_version >= 4 &&
            (swf_version >= 6 || std::ranges::none_of(*text, [](unsigned char ch) { return ch >= 128; })))
        {
            payload.push_back(0);
            payload.insert(payload.end(), text->begin(), text->end());
            payload.push_back(0);
            action(bytes, 0x96, payload);
            bytes.push_back(0x26);
        }
        else throw invalid();
    }
    if (bytes.empty())
        throw std::runtime_error("Ajoutez au moins une commande ActionScript.");
    bytes.push_back(0);
    return bytes;
}
}
