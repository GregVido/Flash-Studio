#pragma once
#include "Binary.hpp"

namespace flash::script
{
ByteView placement_actions(unsigned code, ByteView payload);

struct Avm1ClipAction
{
    unsigned events, key;
    ByteView actions;
};

inline std::vector<Avm1ClipAction> avm1_clip_actions(ByteView bytes, unsigned version)
{
    Reader input(bytes);
    const auto flags = [&]() -> unsigned { return version >= 6 ? input.u32() : input.u16(); };
    input.skip(2);
    flags();
    std::vector<Avm1ClipAction> result;
    while (const auto events = flags())
    {
        Reader event(input.take(input.u32()));
        const auto key = events & 0x20000 ? event.u8() : 0u;
        result.push_back({events, key, event.take(event.remaining())});
    }
    return result;
}

struct Avm1Function
{
    std::string name;
    std::vector<std::pair<std::string, unsigned>> parameters;
    unsigned flags{};
    ByteView body;
};

inline Avm1Function avm1_function(Reader& args, Reader& stream, bool extended)
{
    Avm1Function result;
    result.name = args.cstring();
    const auto count = args.u16();
    if (extended)
    {
        args.skip(1);
        result.flags = args.u16();
    }
    if (count > args.remaining() / (extended ? 2 : 1))
        throw std::runtime_error("Paramètres de fonction AVM1 tronqués.");
    result.parameters.reserve(count);
    for (unsigned i = 0; i < count; ++i)
    {
        const auto reg = extended ? args.u8() : 0u;
        result.parameters.emplace_back(args.cstring(), reg);
    }
    const auto size = args.u16();
    result.body = args.remaining() >= size ? args.take(size) : stream.take(size);
    return result;
}

struct Avm1Action
{
    std::size_t offset{}, next{};
    unsigned code{};
    bool skipsCatch{};
    ByteView args, nested;
    std::optional<Avm1Function> function;
    struct Handler
    {
        std::string name;
        std::optional<unsigned> reg;
        std::optional<ByteView> caught, cleanup;
    };
    std::optional<Handler> handler;
};

inline std::vector<Avm1Action> avm1_actions(ByteView bytes, std::size_t catchSize = 0)
{
    Reader stream(bytes);
    std::vector<Avm1Action> result;
    while (stream.remaining())
    {
        if (result.size() >= 65536)
            throw std::runtime_error("Trop d’instructions dans un bloc AVM1.");
        Avm1Action action;
        action.offset = stream.position();
        action.code = stream.u8();
        if (action.code >= 0x80)
            action.args = stream.take(stream.u16());
        Reader args(action.args);
        if (action.code == 0x8E || action.code == 0x9B)
        {
            action.function = avm1_function(args, stream, action.code == 0x8E);
            action.nested = action.function->body;
        }
        else if (action.code == 0x94)
        {
            const auto size = args.u16();
            action.nested = args.remaining() >= size ? args.take(size) : stream.take(size);
        }
        else if (action.code == 0x8F)
        {
            const auto flags = args.u8();
            const auto body = args.u16(), caught = args.u16(), cleanup = args.u16();
            auto& handler = action.handler.emplace();
            if (flags & 4)
                handler.reg = args.u8();
            else
                handler.name = args.cstring();
            const auto total = static_cast<std::size_t>(body) + caught + cleanup;
            Reader blocks(args.remaining() >= total ? args.take(total) : stream.take(total));
            action.nested = blocks.take(body);
            const auto catch_body = blocks.take(caught), finally_body = blocks.take(cleanup);
            if (flags & 1)
                handler.caught = catch_body;
            if (flags & 2)
                handler.cleanup = finally_body;
        }
        action.next = stream.position();
        // AVM1 encodes the jump over a catch block relative to the end of
        // the protected range. A structured try already skips this handler.
        if (catchSize && action.code == 0x99 && action.next == bytes.size() && action.args.size() == 2)
        {
            const auto displacement = std::bit_cast<std::int16_t>(Reader(action.args).u16());
            action.skipsCatch = displacement > 0 && static_cast<std::size_t>(displacement) == catchSize;
        }
        result.push_back(std::move(action));
        if (!result.back().code)
            break;
    }
    return result;
}

inline std::int64_t avm1_branch(const Avm1Action& action)
{
    if (action.skipsCatch) return static_cast<std::int64_t>(action.next);
    return static_cast<std::int64_t>(action.next) + std::bit_cast<std::int16_t>(Reader(action.args).u16());
}
}
