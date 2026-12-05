#include "Avm1Editing.hpp"
#include "Avm1Code.hpp"
#include "ClassEditing.hpp"

#include <map>
#include <ranges>

namespace flash
{
namespace
{
constexpr std::string_view package_prefix = "__Packages.";
using script::avm1_actions;
using script::Avm1Action;

void raw_action(Bytes& out, unsigned code, ByteView payload)
{
    if (payload.size() > UINT16_MAX)
        throw std::runtime_error("Instruction ActionScript 2 trop longue.");
    out.push_back(static_cast<std::uint8_t>(code));
    put16(out, static_cast<std::uint16_t>(payload.size()));
    append(out, payload);
}

void cstring(Bytes& out, std::string_view value)
{
    out.insert(out.end(), value.begin(), value.end());
    out.push_back(0);
}

void push(Bytes& out, std::string_view value)
{
    Bytes item{0};
    cstring(item, value);
    raw_action(out, 0x96, item);
}

void object_path(Bytes& out, std::string_view path)
{
    push(out, "_global");
    out.push_back(0x1C);
    while (!path.empty())
    {
        const auto dot = path.find('.');
        push(out, path.substr(0, dot));
        out.push_back(0x4E);
        path = dot == std::string_view::npos ? std::string_view{} : path.substr(dot + 1);
    }
}

Bytes namespace_guard(std::string_view parent, std::string_view name)
{
    Bytes code, missing;
    object_path(code, parent);
    push(code, name);
    code.push_back(0x4E);
    object_path(missing, parent);
    push(missing, name);
    constexpr std::array zero{std::uint8_t{7}, std::uint8_t{0}, std::uint8_t{0}, std::uint8_t{0}, std::uint8_t{0}};
    raw_action(missing, 0x96, zero);
    push(missing, "Object");
    missing.insert(missing.end(), {0x40, 0x4F});
    Bytes skip;
    put16(skip, static_cast<std::uint16_t>(missing.size()));
    raw_action(code, 0x9D, skip);
    append(code, missing);
    return code;
}

Bytes registration(std::string_view name, std::string_view alias)
{
    Bytes out, args;
    push(out, name);
    out.push_back(0x1C);
    args.push_back(0);
    cstring(args, alias);
    args.push_back(7);
    put32(args, 2);
    args.push_back(0);
    cstring(args, "Object");
    raw_action(out, 0x96, args);
    out.push_back(0x1C);
    push(out, "registerClass");
    out.insert(out.end(), {0x52, 0x17});
    return out;
}

struct Binding { std::string name, alias; std::size_t first, past; };

std::optional<Binding> find_binding(const std::vector<Avm1Action>& actions)
{
    constexpr std::array<unsigned, 7> pattern{0x96, 0x1C, 0x96, 0x1C, 0x96, 0x52, 0x17};
    const auto codes = actions | std::views::transform(&Avm1Action::code);
    for (auto cursor = codes.begin(); cursor != codes.end();)
    {
        const auto found = std::ranges::search(std::ranges::subrange(cursor, codes.end()), pattern);
        if (found.empty())
            break;
        const auto offset = static_cast<std::size_t>(found.begin() - codes.begin());
        cursor = found.end();
        try
        {
            Reader name(actions[offset].args), params(actions[offset + 2].args), method(actions[offset + 4].args);
            if (name.u8() != 0 || params.u8() != 0 || method.u8() != 0)
                continue;
            auto qualified = name.cstring();
            auto alias = params.cstring();
            if (method.cstring() == "registerClass" && params.u8() == 7 && params.u32() == 2 &&
                params.u8() == 0 && params.cstring() == "Object" &&
                !name.remaining() && !params.remaining() && !method.remaining())
                return Binding{std::move(qualified), std::move(alias), actions[offset].offset, actions[offset + 6].next};
        }
        catch (const std::runtime_error&) {}
    }
    return {};
}

Bytes symbol(unsigned id, std::string_view alias)
{
    Bytes bytes;
    put16(bytes, 1);
    put16(bytes, static_cast<std::uint16_t>(id));
    cstring(bytes, alias);
    return bytes;
}
}

bool supports_avm1_classes(const Movie& movie)
{
    return movie.header().version >= 6 && !supports_as3_class_creation(movie);
}

std::string_view avm1_class_name(const Movie& movie, std::size_t index)
{
    const auto& tag = movie.tags().at(index);
    if (tag.code != 59 || tag.size < 3)
        return {};
    const auto sprite = movie.character(Reader(movie.data(index)).u16());
    if (!sprite)
        return {};
    const auto& name = movie.tags()[*sprite].name;
    return name.starts_with(package_prefix) ? std::string_view(name).substr(package_prefix.size()) : std::string_view{};
}

std::optional<std::string> avm1_resource_class(const Movie& movie, unsigned id)
{
    const auto sprite = movie.character(id);
    if (!sprite)
        return {};
    for (const auto& link : movie.resource_scripts(*sprite))
        if (const auto tag = std::get_if<std::size_t>(&link); tag && movie.tags()[*tag].code == 59)
            try
            {
                if (Reader(movie.data(*tag)).u16() == id)
                    if (const auto binding = find_binding(avm1_actions(movie.data(*tag).subspan(2))))
                        return binding->name;
            }
            catch (const std::runtime_error&) {}
    return {};
}

Movie add_avm1_class(const Movie& movie, std::string_view name, std::vector<std::size_t>& insertions)
{
    if (!supports_avm1_classes(movie) || !valid_as3_class_name(name))
        throw std::runtime_error("La classe AS2 nécessite un nom valide et un SWF AVM1 de version 6 ou supérieure.");
    const auto& tags = movie.tags();
    const auto alias = std::string(package_prefix) + std::string(name);
    for (const auto& tag : tags)
        if (tag.character_id && tag.name == alias)
            throw std::runtime_error("Cette classe existe déjà dans le SWF.");
    unsigned id = 1;
    while (id <= UINT16_MAX && movie.character(id))
        ++id;
    if (id > UINT16_MAX)
        throw std::runtime_error("Aucun identifiant de symbole disponible.");
    const auto first = std::ranges::find_if(tags, [](const Tag& tag)
    {
        return !tag.parent && (tag.code == 59 || tag.code == 12 || tag.code == 1 || tag.code == 0);
    });
    if (first == tags.end())
        throw std::runtime_error("Aucune image principale pour la classe ActionScript 2.");
    const auto before = static_cast<std::size_t>(first - tags.begin());

    Bytes init;
    put16(init, static_cast<std::uint16_t>(id));
    std::string_view parent;
    for (std::size_t dot = name.find('.'); dot != std::string_view::npos; dot = name.find('.', dot + 1))
    {
        const auto offset = parent.empty() ? 0 : parent.size() + 1;
        append(init, namespace_guard(parent, name.substr(offset, dot - offset)));
        parent = name.substr(0, dot);
    }
    object_path(init, parent);
    push(init, name.substr(parent.empty() ? 0 : parent.size() + 1));
    constexpr std::array empty_function{std::uint8_t{0}, std::uint8_t{0}, std::uint8_t{0}, std::uint8_t{0}, std::uint8_t{0}};
    raw_action(init, 0x9B, empty_function);
    init.push_back(0x4F);
    object_path(init, name);
    if (movie.header().version >= 7)
    {
        object_path(init, "MovieClip");
        init.push_back(0x69);
    }
    else
    {
        // SWF 6 uses a prototype instance instead of the SWF 7 Extends opcode.
        push(init, "prototype");
        constexpr std::array zero{std::uint8_t{7}, std::uint8_t{0}, std::uint8_t{0}, std::uint8_t{0}, std::uint8_t{0}};
        raw_action(init, 0x96, zero);
        push(init, "MovieClip");
        init.insert(init.end(), {0x40, 0x4F});
    }
    init.push_back(0);
    Bytes sprite;
    put16(sprite, static_cast<std::uint16_t>(id));
    put16(sprite, 1);
    put_tag_header(sprite, 1, 0);
    put_tag_header(sprite, 0, 0);
    auto updated = movie.insert_root_tag(before, 39, sprite);
    updated = updated.insert_root_tag(before + 3, 56, symbol(id, alias));
    updated = updated.insert_root_tag(before + 4, 59, init);
    insertions.insert(insertions.end(), 5, before);
    return updated;
}

std::optional<Movie> set_avm1_resource_class(const Movie& movie, unsigned id, std::optional<std::string_view> name,
    std::vector<std::size_t>& insertions)
{
    const auto sprite = movie.character(id);
    const auto& tags = movie.tags();
    if (!supports_avm1_classes(movie) || !sprite || tags[*sprite].parent || tags[*sprite].code != 39 ||
        tags[*sprite].name.starts_with(package_prefix))
        throw std::runtime_error("Une liaison AS2 nécessite un sprite de bibliothèque AVM1.");
    std::size_t after = tags[*sprite].next_sibling;
    std::optional<std::size_t> init_tag;
    std::map<std::string, unsigned> exported;
    bool known_class = false;
    for (std::size_t index = 0; index < tags.size(); index = tags[index].next_sibling)
    {
        if (tags[index].code == 56)
        {
            Reader data(movie.data(index));
            const auto count = data.u16();
            for (unsigned i = 0; i < count; ++i)
            {
                const auto character = data.u16();
                exported.try_emplace(data.cstring(), character);
            }
        }
        if (tags[index].code != 59)
            continue;
        if (Reader(movie.data(index)).u16() == id)
        {
            if (init_tag)
                throw std::runtime_error("Ce sprite contient plusieurs initialisateurs AVM1.");
            init_tag = index;
        }
        if (name && avm1_class_name(movie, index) == *name)
        {
            after = std::max(after, tags[index].next_sibling);
            known_class = true;
        }
    }
    if (name && !known_class)
        throw std::runtime_error("Choisissez une classe ActionScript 2 définie dans le SWF.");
    if (name && init_tag && *init_tag < after)
        throw std::runtime_error("La classe AS2 doit être initialisée avant le script du sprite.");

    ByteView original;
    std::optional<Binding> old;
    std::size_t end = 0;
    if (init_tag)
    {
        original = movie.data(*init_tag).subspan(2);
        const auto actions = avm1_actions(original);
        if (!actions.empty())
            end = actions.back().code ? actions.back().next : actions.back().offset;
        old = find_binding(actions);
        if (old)
        {
            if (name && old->name == *name)
                return {};
            if (old->past != end || std::ranges::any_of(actions, [&](const Avm1Action& action)
            {
                return action.offset < old->first && (action.code == 0x99 || action.code == 0x9D) &&
                    script::avm1_branch(action) > static_cast<std::int64_t>(old->first);
            }))
                throw std::runtime_error("Cette liaison AS2 fait partie d’un initialisateur complexe.");
            end = old->first;
        }
    }
    if (!name && !old)
        return {};
    auto alias = old ? old->alias : std::string{};
    if (alias.empty())
        for (const auto& [key, character] : exported)
            if (character == id)
            {
                alias = key;
                break;
            }
    const bool add_alias = alias.empty() && name.has_value();
    if (add_alias)
    {
        alias = std::format("FlashStudioSymbol_{}", id);
        while (exported.contains(alias))
            alias += '_';
    }
    Bytes payload;
    put16(payload, static_cast<std::uint16_t>(id));
    append(payload, original.first(end));
    if (name)
        append(payload, registration(*name, alias));
    payload.push_back(0);
    auto updated = init_tag ? movie.replace_tag(*init_tag, payload) : movie.insert_root_tag(after, 59, payload);
    if (!init_tag)
        insertions.push_back(after);
    if (add_alias)
    {
        const auto before = init_tag.value_or(after);
        updated = updated.insert_root_tag(before, 56, symbol(id, alias));
        insertions.push_back(before);
    }
    return updated;
}
}
