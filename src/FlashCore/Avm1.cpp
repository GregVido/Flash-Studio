#include "ActionScript.hpp"
#include "Avm1Code.hpp"

#include <array>
#include <charconv>
#include <map>
#include <set>

namespace flash::script
{
namespace
{
constexpr auto names = []
{
    std::array<std::string_view, 256> result{};
    result[0x04] = "NextFrame";
    result[0x05] = "PreviousFrame";
    result[0x06] = "Play";
    result[0x07] = "Stop";
    result[0x08] = "ToggleQuality";
    result[0x09] = "StopSounds";
    result[0x0A] = "Add";
    result[0x0B] = "Subtract";
    result[0x0C] = "Multiply";
    result[0x0D] = "Divide";
    result[0x0E] = "Equals";
    result[0x0F] = "Less";
    result[0x10] = "And";
    result[0x11] = "Or";
    result[0x12] = "Not";
    result[0x13] = "StringEquals";
    result[0x14] = "StringLength";
    result[0x15] = "StringExtract";
    result[0x17] = "Pop";
    result[0x18] = "ToInteger";
    result[0x1C] = "GetVariable";
    result[0x1D] = "SetVariable";
    result[0x20] = "SetTarget2";
    result[0x21] = "StringAdd";
    result[0x22] = "GetProperty";
    result[0x23] = "SetProperty";
    result[0x24] = "CloneSprite";
    result[0x25] = "RemoveSprite";
    result[0x26] = "Trace";
    result[0x27] = "StartDrag";
    result[0x28] = "EndDrag";
    result[0x29] = "StringLess";
    result[0x2A] = "Throw";
    result[0x2B] = "CastOp";
    result[0x2C] = "ImplementsOp";
    result[0x2D] = "FSCommand2";
    result[0x30] = "RandomNumber";
    result[0x31] = "MBStringLength";
    result[0x32] = "CharToAscii";
    result[0x33] = "AsciiToChar";
    result[0x34] = "GetTime";
    result[0x35] = "MBStringExtract";
    result[0x36] = "MBCharToAscii";
    result[0x37] = "MBAsciiToChar";
    result[0x3A] = "Delete";
    result[0x3B] = "Delete2";
    result[0x3C] = "DefineLocal";
    result[0x3D] = "CallFunction";
    result[0x3E] = "Return";
    result[0x3F] = "Modulo";
    result[0x40] = "NewObject";
    result[0x41] = "DefineLocal2";
    result[0x42] = "InitArray";
    result[0x43] = "InitObject";
    result[0x44] = "TypeOf";
    result[0x45] = "TargetPath";
    result[0x46] = "Enumerate";
    result[0x47] = "Add2";
    result[0x48] = "Less2";
    result[0x49] = "Equals2";
    result[0x4A] = "ToNumber";
    result[0x4B] = "ToString";
    result[0x4C] = "PushDuplicate";
    result[0x4D] = "StackSwap";
    result[0x4E] = "GetMember";
    result[0x4F] = "SetMember";
    result[0x50] = "Increment";
    result[0x51] = "Decrement";
    result[0x52] = "CallMethod";
    result[0x53] = "NewMethod";
    result[0x54] = "InstanceOf";
    result[0x55] = "Enumerate2";
    result[0x60] = "BitAnd";
    result[0x61] = "BitOr";
    result[0x62] = "BitXor";
    result[0x63] = "BitLShift";
    result[0x64] = "BitRShift";
    result[0x65] = "BitURShift";
    result[0x66] = "StrictEquals";
    result[0x67] = "Greater";
    result[0x68] = "StringGreater";
    result[0x69] = "Extends";
    result[0x81] = "GotoFrame";
    result[0x83] = "GetURL";
    result[0x87] = "StoreRegister";
    result[0x88] = "ConstantPool";
    result[0x89] = "StrictMode";
    result[0x8A] = "WaitForFrame";
    result[0x8B] = "SetTarget";
    result[0x8C] = "GotoLabel";
    result[0x8D] = "WaitForFrame2";
    result[0x8E] = "DefineFunction2";
    result[0x8F] = "Try";
    result[0x94] = "With";
    result[0x96] = "Push";
    result[0x99] = "Jump";
    result[0x9A] = "GetURL2";
    result[0x9B] = "DefineFunction";
    result[0x9D] = "If";
    result[0x9E] = "Call";
    result[0x9F] = "GotoFrame2";
    return result;
}();

std::string variable(std::string_view expression)
{
    if (expression == "\"this\"")
        return "this";
    if (expression.starts_with('"') && expression.ends_with('"') && expression.size() >= 2)
    {
        auto name = identifier(expression.substr(1, expression.size() - 2), "");
        if (!name.empty())
            return name;
    }
    return std::format("_root[{}]", expression);
}

std::string member_expression(std::string_view object, std::string_view key)
{
    if (key.starts_with('"') && key.ends_with('"') && key.size() >= 2)
    {
        const auto name = identifier(key.substr(1, key.size() - 2), "");
        if (!name.empty())
            return std::format("{}.{}", object, name);
    }
    return std::format("{}[{}]", object, key);
}

bool parenthesized(std::string_view text)
{
    if (!text.starts_with('(') || !text.ends_with(')'))
        return false;
    char quote_mark = 0;
    bool escaped = false;
    int depth = 0;
    for (std::size_t i = 0; i < text.size(); ++i)
    {
        const auto c = text[i];
        if (quote_mark)
        {
            if (escaped) escaped = false;
            else if (c == '\\') escaped = true;
            else if (c == quote_mark) quote_mark = 0;
        }
        else if (c == '"' || c == '\'') quote_mark = c;
        else if (c == '(') ++depth;
        else if (c == ')' && --depth == 0) return i + 1 == text.size();
    }
    return false;
}

std::string condition(std::string_view test, bool negate)
{
    for (;;)
    {
        if (test.starts_with('!') && parenthesized(test.substr(1)))
        {
            negate = !negate;
            test.remove_prefix(1);
        }
        else if (parenthesized(test))
        {
            test.remove_prefix(1);
            test.remove_suffix(1);
        }
        else break;
    }
    return negate ? std::format("!({})", test) : std::string(test);
}

bool condition_expression(unsigned op)
{
    return op == 0x96 || op == 0x1C || op == 0x22 || op == 0x4E || op == 0x4C ||
        (op >= 0x0A && op <= 0x15) || (op >= 0x47 && op <= 0x4B) || (op >= 0x60 && op <= 0x68);
}

std::string push_value(Reader& input, const std::vector<std::string>& constants)
{
    const auto kind = input.u8();
    switch (kind)
    {
    case 0: return quote(input.cstring());
    case 1: return std::format("{}", std::bit_cast<float>(input.u32()));
    case 2: return "null";
    case 3: return "undefined";
    case 4: return std::format("register{}", input.u8());
    case 5: return input.u8() ? "true" : "false";
    case 6:
    {
        const auto high = input.u32();
        return std::format("{}", std::bit_cast<double>((static_cast<std::uint64_t>(high) << 32) | input.u32()));
    }
    case 7: return std::format("{}", std::bit_cast<std::int32_t>(input.u32()));
    case 8: case 9:
    {
        const auto index = kind == 8 ? input.u8() : input.u16();
        if (static_cast<std::size_t>(index) >= constants.size())
            return std::format("constant_{}", index);
        return quote(constants[index]);
    }
    default: throw std::runtime_error("Type de valeur AVM1 inconnu.");
    }
}

unsigned literal_count(const std::string& text)
{
    unsigned count{};
    const auto end = text.data() + text.size();
    const auto parsed = std::from_chars(text.data(), end, count);
    if (parsed.ec != std::errc{} || parsed.ptr != end || count > 128)
        throw std::runtime_error("Nombre d’arguments ou d’éléments calculé à l’exécution.");
    return count;
}

std::string movie_property(std::string_view index)
{
    constexpr std::string_view properties[]{"_x", "_y", "_xscale", "_yscale", "_currentframe", "_totalframes", "_alpha", "_visible",
        "_width", "_height", "_rotation", "_target", "_framesloaded", "_name", "_droptarget", "_url", "_highquality",
        "_focusrect", "_soundbuftime", "_quality", "_xmouse", "_ymouse"};
    unsigned id{};
    const auto end = index.data() + index.size();
    const auto parsed = std::from_chars(index.data(), end, id);
    if (parsed.ec != std::errc{} || parsed.ptr != end || id >= std::size(properties))
        throw std::runtime_error("Propriété de MovieClip calculée à l’exécution.");
    return std::string(properties[id]);
}

void render(ByteView bytes, bool source, Output& output, unsigned depth,
    std::vector<std::string> constants = {})
{
    if (depth > 32)
        throw std::runtime_error("Trop de blocs AVM1 imbriqués.");
    const auto actions = avm1_actions(bytes);
    constexpr std::size_t expression_limit = 64 * 1024;
    Expressions stack(expression_limit);
    const std::string indent(depth * 4, ' ');
    struct Conditional
    {
        std::size_t end;
        std::optional<std::size_t> otherwise;
        Expressions entry;
        bool in_else{};
        std::optional<std::size_t> loop_back;
        std::string test;
        std::size_t opening{}, body{};
        std::optional<std::string> left;
    };
    std::vector<Conditional> conditionals;
    struct LogicalExpression
    {
        std::size_t end;
        std::string left;
        bool conjunction;
        std::size_t depth;
    };
    std::vector<LogicalExpression> logical;
    std::optional<std::size_t> logical_pop;
    std::size_t skip_until = 0;
    std::set<std::string> declared_registers;
    auto statement = [&](std::string_view text)
    {
        output.add(indent + std::string(conditionals.size() * 4, ' ') + std::string(text) + '\n');
    };
    const auto close = [&](std::size_t at)
    {
        while (!conditionals.empty() && conditionals.back().end <= at)
        {
            auto block = std::move(conditionals.back());
            conditionals.pop_back();
            if (block.left && output.size() == block.body && stack.size() == block.entry.size() + 1)
            {
                const auto right = stack.pop();
                stack = std::move(block.entry);
                stack.as3_conditional(block.test, *block.left, right);
                output.truncate(block.opening);
                continue;
            }
            if (stack.size() != block.entry.size())
                stack = std::move(block.entry);
            statement("}");
        }
    };
    const auto at_offset = [&](std::int64_t offset)
    {
        return std::ranges::lower_bound(actions, offset, {}, [](const Avm1Action& action)
        {
            return static_cast<std::int64_t>(action.offset);
        });
    };
    const auto end = actions.empty() ? 0 : (actions.back().code ? actions.back().next : actions.back().offset);
    std::map<std::size_t, std::size_t> loops;
    if (source)
        for (const auto& action : actions)
            if (action.code == 0x99)
            {
                const auto start = avm1_branch(action);
                if (start < 0 || start >= static_cast<std::int64_t>(action.offset))
                    continue;
                auto test = at_offset(start);
                if (test == actions.end() || static_cast<std::int64_t>(test->offset) != start)
                    continue;
                while (test->offset < action.offset && condition_expression(test->code))
                    ++test;
                if (test->code == 0x9D && avm1_branch(*test) == static_cast<std::int64_t>(action.next))
                    loops.try_emplace(test->offset, action.offset);
            }
    for (const auto& action : actions)
    {
        const auto offset = action.offset;
        const auto op = action.code;
        if (offset < skip_until)
            continue;
        close(offset);
        while (!logical.empty() && logical.back().end == offset)
        {
            auto expression = std::move(logical.back());
            logical.pop_back();
            if (stack.size() == expression.depth + 1)
            {
                auto right = stack.pop();
                stack.push(std::format("({} {} {})", condition(expression.left, false),
                    expression.conjunction ? "&&" : "||", condition(right, false)));
            }
            else
                statement(std::format("// 0x{:04X} : Expression logique incomplète.", offset));
        }
        if (logical_pop == offset)
        {
            logical_pop.reset();
            continue;
        }
        if (!conditionals.empty() && conditionals.back().otherwise == offset)
        {
            auto block = std::move(conditionals.back());
            conditionals.pop_back();
            if (!block.test.empty() && output.size() == block.body && stack.size() == block.entry.size() + 1)
                block.left = stack.pop();
            statement("} else {");
            block.body = output.size();
            stack = block.entry;
            block.in_else = true;
            conditionals.push_back(std::move(block));
        }
        if (!op)
        {
            if (!source)
                statement(std::format("{:04X}  End", offset));
            return;
        }
        Reader args(action.args);
        std::string operands;
        const auto nested = action.nested;
        unsigned flags = 0, scene_bias = 0;
        if (op == 0x88)
        {
            constants.clear();
            const auto count = args.u16();
            for (unsigned i = 0; i < count; ++i)
                constants.push_back(args.cstring());
            operands = std::format("{} chaînes", count);
            if (!source)
                for (unsigned i = 0; i < count && i < 256; ++i)
                    operands += std::format("\n{}      [{}] {}", indent, i, quote(constants[i]));
        }
        else if (op == 0x96)
        {
            while (args.remaining())
            {
                auto value = push_value(args, constants);
                if (source)
                    stack.push(std::move(value));
                else
                {
                    if (operands.size() > 8192)
                    {
                        operands += ", …";
                        break;
                    }
                    operands += (operands.empty() ? "" : ", ") + value;
                }
            }
        }
        else if (action.function)
        {
            const auto& fn = *action.function;
            std::string signature = identifier(fn.name, "fonction_anonyme") + '(';
            for (std::size_t i = 0; i < fn.parameters.size(); ++i)
            {
                if (i)
                    signature += ", ";
                signature += identifier(fn.parameters[i].first, std::format("arg{}", i + 1));
                if (signature.size() > 8192)
                    throw std::runtime_error("Signature AVM1 trop longue.");
            }
            operands = signature + ')';
        }
        else if (op == 0x99 || op == 0x9D)
            operands = std::format("→ {:04X}", avm1_branch(action));
        else if (op == 0x81)
            operands = std::format("{}", args.u16());
        else if (op == 0x87 || op == 0x89)
        {
            if (op == 0x87)
                operands = std::format("register{}", args.u8());
            else
                operands = args.u8() ? "on" : "off";
        }
        else if (op == 0x8B || op == 0x8C)
            operands = quote(args.cstring());
        else if (op == 0x83)
        {
            operands = quote(args.cstring());
            operands += ", " + quote(args.cstring());
        }
        else if (op == 0x9A || op == 0x9F)
        {
            flags = args.u8();
            if (op == 0x9A)
                operands = std::format("méthode {}, cible {}, variables {}", flags >> 6, (flags & 2) != 0, (flags & 1) != 0);
            else
            {
                if (flags & 2)
                    scene_bias = args.u16();
                operands = std::format("{} · décalage de scène {}", flags & 1 ? "lecture" : "arrêt", scene_bias);
            }
        }
        else if (op == 0x8A)
        {
            const auto frame = args.u16();
            operands = std::format("image {}, ignorer {} action(s)", frame, args.u8());
        }
        else if (op == 0x8D)
            operands = std::format("ignorer {} action(s)", args.u8());
        else if (args.remaining())
        {
            const auto raw = args.take((std::min)(args.remaining(), std::size_t{24}));
            for (const auto byte : raw)
                operands += std::format("{:02X} ", byte);
            if (args.remaining())
                operands += "…";
        }
        if (!source)
        {
            const auto name = names[op];
            statement(std::format("{:04X}  {}{}{}", offset, name.empty() ? std::format("0x{:02X}", op) : std::string(name),
                operands.empty() ? "" : "  ", operands));
            if (!nested.empty())
                render(nested, false, output, depth + 1, constants);
            if (action.handler)
            {
                const auto& handler = *action.handler;
                if (handler.caught)
                {
                    statement(handler.reg ? std::format("Catch register{}", *handler.reg) : "Catch " + handler.name);
                    render(*handler.caught, false, output, depth + 1, constants);
                }
                if (handler.cleanup)
                {
                    statement("Finally");
                    render(*handler.cleanup, false, output, depth + 1, constants);
                }
            }
            continue;
        }

        try
        {
        switch (op)
        {
        case 0x04: statement("nextFrame();"); break;
        case 0x05: statement("prevFrame();"); break;
        case 0x06: statement("play();"); break;
        case 0x07: statement("stop();"); break;
        case 0x08: statement("toggleHighQuality();"); break;
        case 0x09: statement("stopAllSounds();"); break;
        case 0x0A: case 0x21: case 0x47: stack.binary("+"); break;
        case 0x0B: stack.binary("-"); break;
        case 0x0C: stack.binary("*"); break;
        case 0x0D: stack.binary("/"); break;
        case 0x0E: case 0x13: case 0x49: stack.binary("=="); break;
        case 0x0F: case 0x29: case 0x48: stack.binary("<"); break;
        case 0x10: stack.binary("&&"); break;
        case 0x11: stack.binary("||"); break;
        case 0x12: stack.push("!(" + stack.pop() + ')'); break;
        case 0x14: case 0x31:
            stack.push(std::string(op == 0x14 ? "length(" : "mblength(") + stack.pop() + ')');
            break;
        case 0x15: case 0x35:
        {
            const auto count = stack.pop(), start = stack.pop(), value = stack.pop();
            stack.push(std::format("{}({}, {}, {})", op == 0x15 ? "substring" : "mbsubstring", value, start, count));
            break;
        }
        case 0x17:
            if (!stack.empty())
            {
                const auto value = stack.pop();
                const auto at = at_offset(offset);
                if (at == actions.begin() || std::prev(at)->code != 0x87 ||
                    value != std::format("register{}", Reader(std::prev(at)->args).u8()))
                    statement(value + ';');
            }
            break;
        case 0x18: stack.push("int(" + stack.pop() + ')'); break;
        case 0x20: statement("setTarget(" + stack.pop() + ");"); break;
        case 0x1C: stack.push(variable(stack.pop())); break;
        case 0x1D: case 0x3C:
        {
            const auto value = stack.pop();
            const auto name = variable(stack.pop());
            statement(std::format("{}{} = {};", op == 0x3C ? "var " : "", name, value));
            break;
        }
        case 0x22: case 0x23:
        {
            const auto value = op == 0x23 ? stack.pop() : std::string{};
            const auto property = movie_property(stack.pop());
            const auto target = stack.pop();
            const auto object = target == "\"\"" ? "this" : target.starts_with('"') ? "eval(" + target + ')' : target;
            if (op == 0x23)
                statement(object + '.' + property + " = " + value + ';');
            else
                stack.push(object + '.' + property);
            break;
        }
        case 0x24:
        {
            const auto level = stack.pop(), name = stack.pop(), target = stack.pop();
            statement(std::format("duplicateMovieClip({}, {}, {});", target, name, level));
            break;
        }
        case 0x25: statement("removeMovieClip(" + stack.pop() + ");"); break;
        case 0x26: statement("trace(" + stack.pop() + ");"); break;
        case 0x27:
        {
            const auto target = stack.pop(), lock = stack.pop(), constrained = stack.pop();
            if (constrained == "false" || constrained == "0")
                statement(std::format("startDrag({}, {});", target, lock));
            else
            {
                const auto bottom = stack.pop(), right = stack.pop(), top = stack.pop(), left = stack.pop();
                if (constrained != "true" && constrained != "1")
                    statement(std::format("if ({}) startDrag({}, {}, {}, {}, {}, {}); else startDrag({}, {});",
                        condition(constrained, false), target, lock, left, top, right, bottom, target, lock));
                else
                    statement(std::format("startDrag({}, {}, {}, {}, {}, {});", target, lock, left, top, right, bottom));
            }
            break;
        }
        case 0x28: statement("stopDrag();"); break;
        case 0x2A: statement("throw " + stack.pop() + ';'); break;
        case 0x2B:
        {
            const auto value = stack.pop(), type = stack.pop();
            stack.push(type + '(' + value + ')');
            break;
        }
        case 0x2C:
        {
            const auto type = stack.pop();
            const auto count = literal_count(stack.pop());
            statement(std::format("// {} implements {}", type, stack.arguments(count, false)));
            break;
        }
        case 0x2D:
            stack.push("fscommand2(" + stack.arguments(literal_count(stack.pop()), false) + ')');
            break;
        case 0x30: stack.push("random(" + stack.pop() + ')'); break;
        case 0x32: case 0x33: case 0x36: case 0x37:
            stack.push(std::string(op == 0x32 ? "ord(" : op == 0x33 ? "chr(" : op == 0x36 ? "mbord(" : "mbchr(") + stack.pop() + ')');
            break;
        case 0x34: stack.push("getTimer()"); break;
        case 0x3A:
        {
            const auto key = stack.pop(), object = stack.pop();
            stack.push("delete " + object + '[' + key + ']');
            break;
        }
        case 0x3B: stack.push("delete " + variable(stack.pop())); break;
        case 0x3D: case 0x40:
        {
            const auto function = variable(stack.pop());
            const auto argument_count = literal_count(stack.pop());
            stack.push(std::format("{}{}({})", op == 0x40 ? "new " : "", function,
                stack.arguments(argument_count, false)));
            break;
        }
        case 0x3E: statement("return " + stack.pop() + ';'); break;
        case 0x3F: stack.binary("%"); break;
        case 0x41: statement("var " + variable(stack.pop()) + ';'); break;
        case 0x42:
        {
            const auto count = literal_count(stack.pop());
            stack.push('[' + stack.arguments(count, false) + ']');
            break;
        }
        case 0x43:
        {
            const auto count = literal_count(stack.pop());
            std::vector<std::string> properties;
            for (unsigned i = 0; i < count; ++i)
            {
                const auto value = stack.pop(), key = stack.pop();
                if (!key.starts_with('"'))
                    throw std::runtime_error("Clé d’objet calculée à l’exécution.");
                properties.push_back(key + ": " + value);
            }
            std::string object = "{";
            for (auto item = properties.rbegin(); item != properties.rend(); ++item)
                object += (item == properties.rbegin() ? "" : ", ") + *item;
            stack.push(object + '}');
            break;
        }
        case 0x44: stack.push("typeof (" + stack.pop() + ')'); break;
        case 0x45: stack.push("targetPath(" + stack.pop() + ')'); break;
        case 0x46: case 0x55:
        {
            auto object = stack.pop();
            if (op == 0x46)
                object = variable(object);
            const auto first = std::next(at_offset(offset));
            if (actions.end() - first < 4 || first[0].code != 0x87 || first[1].code != 0x96 ||
                first[1].args.size() != 1 || first[1].args[0] != 2 || first[2].code != 0x49 || first[3].code != 0x9D)
            {
                statement("// Enumerate " + object + " · voir les instructions.");
                stack.push("undefined");
                break;
            }
            const auto finish = avm1_branch(first[3]);
            const auto destination = at_offset(finish);
            if (destination <= first + 4 || std::prev(destination)->code != 0x99 ||
                avm1_branch(*std::prev(destination)) != static_cast<std::int64_t>(first->offset) ||
                (finish != static_cast<std::int64_t>(end) &&
                    (destination == actions.end() || finish != static_cast<std::int64_t>(destination->offset))))
            {
                statement("// Enumerate " + object + " · voir les instructions.");
                stack.push("undefined");
                break;
            }
            const auto name = std::format("register{}", Reader(first->args).u8());
            const auto declaration = declared_registers.insert(name).second ? "var " : "";
            statement(std::format("for ({}{} in {}) {{", declaration, name, object));
            conditionals.push_back({static_cast<std::size_t>(finish), std::nullopt, stack, false, std::prev(destination)->offset});
            skip_until = first[3].next;
            break;
        }
        case 0x4A: stack.push("Number(" + stack.pop() + ')'); break;
        case 0x4B: stack.push("String(" + stack.pop() + ')'); break;
        case 0x4C: stack.duplicate(); break;
        case 0x4D:
        {
            auto right = stack.pop(), left = stack.pop();
            stack.push(std::move(right));
            stack.push(std::move(left));
            break;
        }
        case 0x50: stack.push("(Number(" + stack.pop() + ") + 1)"); break;
        case 0x51: stack.push("(Number(" + stack.pop() + ") - 1)"); break;
        case 0x52: case 0x53:
        {
            const auto member = stack.pop(), object = stack.pop();
            const auto count = literal_count(stack.pop());
            auto callable = member == "\"\"" || member == "undefined" ? object : member_expression(object, member);
            stack.push(std::format("{}{}({})", op == 0x53 ? "new " : "", callable, stack.arguments(count, false)));
            break;
        }
        case 0x54: stack.binary("instanceof"); break;
        case 0x60: stack.binary("&"); break;
        case 0x61: stack.binary("|"); break;
        case 0x62: stack.binary("^"); break;
        case 0x63: stack.binary("<<"); break;
        case 0x64: stack.binary(">>"); break;
        case 0x65: stack.binary(">>>"); break;
        case 0x4E: case 0x4F:
        {
            const auto value = op == 0x4F ? stack.pop() : std::string{};
            const auto member = stack.pop();
            const auto object = stack.pop();
            auto property = member_expression(object, member);
            if (op == 0x4E)
                stack.push(std::move(property));
            else
                statement(property + " = " + value + ';');
            break;
        }
        case 0x66: stack.binary("==="); break;
        case 0x67: case 0x68: stack.binary(">"); break;
        case 0x69:
        {
            const auto base = stack.pop(), type = stack.pop();
            statement(std::format("{}.prototype = new {}();", type, base));
            break;
        }
        case 0x81: statement(std::format("gotoAndStop({});", std::stoul(operands) + 1)); break;
        case 0x83: statement("getURL(" + operands + ");"); break;
        case 0x87:
        {
            const auto value = stack.pop();
            if (value != operands)
                statement(std::string(declared_registers.insert(operands).second ? "var " : "") + operands + " = " + value + ';');
            stack.push(operands);
            break;
        }
        case 0x88: case 0x96: break;
        case 0x89: statement("// StrictMode " + operands); break;
        case 0x8A: case 0x8D:
        {
            const auto first = at_offset(offset);
            Reader wait(action.args);
            const auto frame = op == 0x8A ? std::to_string(unsigned{wait.u16()} + 1) : stack.pop();
            const auto count = wait.u8();
            const auto remain = static_cast<std::size_t>(actions.end() - first - 1);
            const auto finish = count < remain ? (first + 1 + count)->offset : end;
            if (finish > action.next)
            {
                statement("ifFrameLoaded (" + frame + ") {");
                conditionals.push_back({finish, std::nullopt, stack});
            }
            break;
        }
        case 0x8B: statement("setTarget(" + operands + ");"); break;
        case 0x8C: statement("gotoAndStop(" + operands + ");"); break;
        case 0x8E: case 0x9B:
        {
            const auto body_depth = depth + 1 + static_cast<unsigned>(conditionals.size());
            const auto anonymous = action.function->name.empty();
            Output body;
            try { render(nested, true, body, body_depth, constants); }
            catch (const std::runtime_error& error)
            {
                body.add(std::format("{}// Décompilation interrompue : {}\n", std::string(body_depth * 4, ' '), error.what()));
            }
            const auto heading = anonymous ? "function" + operands.substr(operands.find('(')) : "function " + operands;
            auto function = heading + " {\n" + std::move(body).take() + std::string((body_depth - 1) * 4, ' ') + '}';
            if (anonymous)
                stack.push(std::move(function));
            else
                statement(function);
            break;
        }
        case 0x94:
            statement("with (" + stack.pop() + ") {");
            render(nested, true, output, depth + 1 + static_cast<unsigned>(conditionals.size()), constants);
            statement("}");
            break;
        case 0x8F:
        {
            const auto& handler = *action.handler;
            const auto inner = depth + 1 + static_cast<unsigned>(conditionals.size());
            statement("try {");
            render(nested, true, output, inner, constants);
            statement("}");
            if (handler.caught)
            {
                const auto name = handler.reg ? std::format("register{}", *handler.reg) : identifier(handler.name, "error");
                statement("catch (" + name + ") {");
                render(*handler.caught, true, output, inner, constants);
                statement("}");
            }
            if (handler.cleanup || !handler.caught)
            {
                statement("finally {");
                if (handler.cleanup)
                    render(*handler.cleanup, true, output, inner, constants);
                statement("}");
            }
            break;
        }
        case 0x99:
            if (avm1_branch(action) != static_cast<std::int64_t>(action.next) &&
                (conditionals.empty() || (conditionals.back().loop_back != offset &&
                (conditionals.back().otherwise != action.next || conditionals.back().in_else))))
                statement("// Saut " + operands);
            break;
        case 0x9D:
        {
            const auto test = stack.pop();
            const auto target = avm1_branch(action);
            const auto destination = at_offset(target);
            const auto explicit_target = destination != actions.end() && static_cast<std::int64_t>(destination->offset) == target;
            const auto limit = conditionals.empty() ? end :
                (conditionals.back().in_else ? conditionals.back().end :
                    conditionals.back().otherwise.value_or(conditionals.back().end));
            const auto branch = at_offset(offset);
            const auto fallthrough = std::next(branch);
            const auto conjunction = branch != actions.begin() && std::prev(branch)->code == 0x12;
            const auto duplicate = branch - actions.begin() > static_cast<int>(conjunction) &&
                std::prev(branch, conjunction ? 2 : 1)->code == 0x4C;
            if (duplicate && explicit_target && target <= static_cast<std::int64_t>(limit) &&
                fallthrough != actions.end() && fallthrough->code == 0x17 && std::next(fallthrough) < destination &&
                std::all_of(std::next(fallthrough), destination, [](const auto& expression)
                {
                    return condition_expression(expression.code) || expression.code == 0x3D ||
                        expression.code == 0x52 || expression.code == 0x67;
                }))
            {
                auto left = stack.pop();
                logical.push_back({static_cast<std::size_t>(target), std::move(left), conjunction, stack.size()});
                logical_pop = fallthrough->offset;
                break;
            }
            if (target < static_cast<std::int64_t>(action.next) || target > static_cast<std::int64_t>(limit) ||
                (!explicit_target && target != static_cast<std::int64_t>(end)) || conditionals.size() >= 64)
            {
                statement("if (" + condition(test, false) + ") { /* Saut " + operands + " */ }");
                break;
            }
            auto finish = static_cast<std::size_t>(target);
            std::optional<std::size_t> otherwise;
            const auto loop = loops.find(offset);
            if (loop == loops.end() && destination != actions.begin())
            {
                const auto& tail = *std::prev(destination);
                if (tail.code == 0x99 && tail.offset >= action.next && tail.next == finish)
                {
                    const auto after = avm1_branch(tail);
                    const auto marker = at_offset(after);
                    if (after > target && after <= static_cast<std::int64_t>(limit) &&
                        (after == static_cast<std::int64_t>(end) ||
                            (marker != actions.end() && static_cast<std::int64_t>(marker->offset) == after)))
                    {
                        otherwise = finish;
                        finish = static_cast<std::size_t>(after);
                    }
                }
            }
            const auto opening = output.size();
            auto positive = condition(test, true);
            statement(std::string(loop == loops.end() ? "if (" : "while (") + positive + ") {");
            conditionals.push_back({finish, otherwise, stack, false,
                loop == loops.end() ? std::nullopt : std::optional{loop->second}, std::move(positive), opening, output.size()});
            break;
        }
        case 0x9A:
        {
            const auto target = stack.pop(), url = stack.pop();
            const char* name = flags & 1 ? (flags & 2 ? "loadVariables" : "loadVariablesNum") : flags & 2 ? "loadMovie" : "getURL";
            const auto method = flags >> 6;
            statement(std::format("{}({}, {}{});", name, url, target, method == 1 ? ", \"GET\"" : method == 2 ? ", \"POST\"" : ""));
            break;
        }
        case 0x9E: statement("call(" + stack.pop() + ");"); break;
        case 0x9F:
        {
            auto frame = stack.pop();
            if (scene_bias)
                frame = std::format("(Number({}) + {})", frame, scene_bias);
            statement(std::format("{}({});", flags & 1 ? "gotoAndPlay" : "gotoAndStop", frame));
            break;
        }
        default:
            throw std::runtime_error(std::format("Instruction {} à 0x{:04X}. Voir le désassemblage.",
                names[op].empty() ? std::format("0x{:02X}", op) : std::string(names[op]), offset));
        }
        }
        catch (const std::runtime_error& error)
        {
            statement(std::format("// 0x{:04X} : {}", offset, error.what()));
            stack = Expressions{expression_limit};
        }
    }
    close(end);
}
}

std::string avm1(ByteView bytes, bool source)
{
    Output output;
    output.add(source ? "// ActionScript 1/2 · reconstruction partielle\n\n" : "AVM1 · instructions\n\n");
    try { render(bytes, source, output, 0); }
    catch (const std::runtime_error& error) { output.add(std::format("\n// Lecture interrompue : {}\n", error.what())); }
    return std::move(output).take();
}
}
