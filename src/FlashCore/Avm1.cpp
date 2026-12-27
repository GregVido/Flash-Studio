#include "ActionScript.hpp"
#include "Avm1Code.hpp"

#include <array>
#include <charconv>
#include <map>
#include <set>
#include <utility>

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

// Flash 4 stores targets such as "../panel/" and variables such as
// "/panel/:score" as strings. Only resolve literal, unambiguous segments.
// In particular, never interpret GetMember keys or computed expressions.
std::string clip_path(std::string_view path)
{
    if (path.empty() || path == "." || path == "this")
        return "this";
    if (path == "..")
        return "_parent";
    const auto separator = path.find('/') != path.npos ? '/' : '.';
    std::string object;
    if (path.starts_with('/'))
    {
        object = "_root";
        path.remove_prefix(1);
    }
    while (!path.empty())
    {
        const auto end = path.find(separator);
        const auto part = path.substr(0, end);
        if (part == "..")
            object += object.empty() ? "_parent" : "._parent";
        else if (part == "." && separator == '/')
        {
            if (object.empty()) object = "this";
        }
        else
        {
            if (identifier(part, "").empty()) return {};
            const auto level = part.starts_with("_level") && part.size() > 6 &&
                part.find_first_not_of("0123456789", 6) == part.npos;
            if (object.empty() && part != "_global" && part != "_parent" && part != "_root" && !level)
                object = "this";
            if (!object.empty()) object += '.';
            object += part;
        }
        if (end == path.npos) break;
        path.remove_prefix(end + 1);
    }
    return object;
}

std::string variable(std::string_view expression)
{
    if (expression == "\"this\"")
        return "this";
    if (expression.starts_with('"') && expression.ends_with('"') && expression.size() >= 2)
    {
        const auto literal = expression.substr(1, expression.size() - 2);
        if (auto name = identifier(literal, ""); !name.empty())
            return name;
        if (const auto colon = literal.find(':'); colon != literal.npos)
        {
            const auto member = identifier(literal.substr(colon + 1), "");
            const auto target = clip_path(literal.substr(0, colon));
            if (!target.empty() && !member.empty())
                return target + '.' + member;
        }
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

// Lay out the finished source, after class recognition and control-flow
// reconstruction. Whitespace must not change the emitter's statement spans.
constexpr std::size_t source_width = 112;
void layout_line(Output& output, std::string_view line)
{
    const auto indent = line.find_first_not_of(' ');
    if (indent == line.npos || line.size() - indent < 60)
    {
        output.add(line);
        return;
    }
    struct List
    {
        std::size_t first{}, last{};
        std::vector<std::size_t> commas;
    };
    List selected;
    std::vector<List> groups;
    std::vector<std::size_t> operators;
    char quote_mark = 0;
    for (auto i = indent; i < line.size(); ++i)
    {
        const auto c = line[i];
        if (quote_mark)
        {
            if (c == '\\') ++i;
            else if (c == quote_mark) quote_mark = 0;
        }
        else if (c == '"' || c == '\'') quote_mark = c;
        else if (c == '/' && (line.substr(i, 2) == "//" || line.substr(i, 2) == "/*"))
        {
            output.add(line);
            return;
        }
        else if (c == '(' || c == '[' || c == '{') groups.push_back({i + 1});
        else if (c == ')' || c == ']' || c == '}')
        {
            if (groups.empty()) continue;
            auto& current = groups.back();
            if (i - current.first >= 54 && current.commas.size() > selected.commas.size())
            {
                selected = std::move(current);
                selected.last = i;
            }
            groups.pop_back();
        }
        else if (c == ',' && !groups.empty() && line.substr(i, 2) == ", ")
            groups.back().commas.push_back(i + 1);
        else if (c == ' ' && i >= 2 && (line.substr(i - 2, 3) == " + " ||
                 (i >= 3 && (line.substr(i - 3, 4) == " && " || line.substr(i - 3, 4) == " || "))))
            operators.push_back(i);
    }
    const auto continuation = '\n' + std::string(indent + 4, ' ');
    if (!selected.commas.empty())
    {
        auto start = selected.first;
        output.add(line.substr(0, start));
        for (const auto comma : selected.commas)
        {
            output.add(continuation);
            output.add(line.substr(start, comma - start));
            start = comma + 1;
        }
        output.add(continuation);
        output.add(line.substr(start, selected.last - start));
        output.add('\n' + std::string(indent, ' '));
        output.add(line.substr(selected.last));
        return;
    }

    std::size_t start = 0;
    for (std::size_t i = 0; i < operators.size(); ++i)
    {
        const auto next = i + 1 < operators.size() ? operators[i + 1] : line.size();
        if (next - start + (start ? indent + 4 : 0) <= source_width) continue;
        output.add(line.substr(start, operators[i] - start));
        output.add(continuation);
        start = operators[i] + 1;
    }
    output.add(line.substr(start));
}

std::string layout_script(std::string text)
{
    if (text.size() <= source_width) return text;
    Output output;
    try
    {
        const auto source = std::string_view(text);
        std::size_t start = 0;
        for (std::size_t pos = 0; pos < source.size();)
        {
            const auto end = source.find('\n', pos);
            const auto line = source.substr(pos, end - pos);
            if (line.size() > source_width)
            {
                output.add(source.substr(start, pos - start));
                layout_line(output, line);
                start = pos + line.size();
            }
            if (end == source.npos) break;
            pos = end + 1;
        }
        if (!start) return text;
        output.add(source.substr(start));
    }
    catch (const std::runtime_error&)
    {
        // Preserve the unwrapped script if indentation exceeds the output limit.
        return text;
    }
    return std::move(output).take();
}

bool condition_expression(unsigned op)
{
    return op == 0x96 || op == 0x1C || op == 0x22 || op == 0x4E || op == 0x4C ||
        (op >= 0x0A && op <= 0x15) || (op >= 0x47 && op <= 0x4B) || (op >= 0x60 && op <= 0x68);
}

using ActionIterator = std::vector<Avm1Action>::const_iterator;

bool short_circuit(ActionIterator begin, ActionIterator branch, ActionIterator end)
{
    if (branch == begin || branch + 1 == end || (branch + 1)->code != 0x17)
        return false;
    const auto test = branch - 1;
    return test->code == 0x4C || (test != begin && test->code == 0x12 && (test - 1)->code == 0x4C);
}

bool logical_operand(ActionIterator begin, ActionIterator first, ActionIterator end)
{
    for (auto action = first; action != end; ++action)
    {
        const auto code = action->code;
        if (condition_expression(code) || code == 0x3D || code == 0x52)
            continue;
        if (code == 0x17 && action != first && (action - 1)->code == 0x9D && short_circuit(begin, action - 1, end))
            continue;
        if (code == 0x9D && short_circuit(begin, action, end) &&
            avm1_branch(*action) > static_cast<std::int64_t>(action->next) &&
            avm1_branch(*action) <= static_cast<std::int64_t>(end->offset))
            continue;
        return false;
    }
    return true;
}

using RegisterNames = std::array<std::string, 256>;

std::string register_name(unsigned reg, const RegisterNames* bindings)
{
    if (bindings && !(*bindings)[reg].empty())
        return (*bindings)[reg];
    return std::format("register{}", reg);
}

std::string parameter_name(const Avm1Function& function, std::size_t index)
{
    return identifier(function.parameters[index].first, std::format("arg{}", index + 1));
}

std::string push_value(Reader& input, const std::vector<std::string>& constants, const RegisterNames* bindings = nullptr)
{
    const auto kind = input.u8();
    switch (kind)
    {
    case 0: return quote(input.cstring());
    case 1: return std::format("{}", std::bit_cast<float>(input.u32()));
    case 2: return "null";
    case 3: return "undefined";
    case 4: return register_name(input.u8(), bindings);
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

struct Loop
{
    std::size_t head, latch;
    bool enumeration{};
};

// DefineFunction2 gives us private registers but usually no local bindings.
// Name a counter or enumeration key only when every store to that register
// is accounted for by a recognized loop. Do this before rendering operands,
// never by replacing occurrences of "registerN" in the generated source.
void name_loop_registers(const Avm1Function& function, const std::vector<Avm1Action>& actions,
    const std::map<std::size_t, Loop>& loops, const std::map<std::size_t, Loop>& setups,
    const std::vector<std::string>& constants, RegisterNames& bindings)
{
    if (loops.empty() && setups.empty()) return;
    struct Usage { unsigned writes{}, counters{}, keys{}; };
    std::map<unsigned, Usage> usage;
    std::vector<unsigned> order;
    for (const auto& action : actions)
    {
        if (action.handler || action.code == 0x94) return; // nested shared register scopes
        if (action.code == 0x87 && action.args.size() == 1)
        {
            const auto reg = action.args[0];
            if (++usage[reg].writes == 1) order.push_back(reg);
        }
    }
    const auto at = [&](std::size_t offset)
    {
        return std::ranges::lower_bound(actions, offset, {}, &Avm1Action::offset);
    };
    for (const auto& [test, loop] : loops)
    {
        const auto head = at(loop.head), latch = at(loop.latch);
        if (head - actions.begin() < 2 || latch - head < 5 ||
            head[-2].code != 0x87 || head[-2].args.size() != 1 || head[-1].code != 0x17 ||
            head->code != 0x96 || head->args.size() < 2 || head->args[0] != 4 ||
            latch[-4].code != 0x96 || latch[-4].args.size() != 2 || latch[-4].args[0] != 4 ||
            (latch[-3].code != 0x50 && latch[-3].code != 0x51) || latch[-2].code != 0x87 ||
            latch[-2].args.size() != 1 || latch[-1].code != 0x17)
            continue;
        const auto reg = head[-2].args[0];
        if (head->args[1] == reg && latch[-4].args[1] == reg && latch[-2].args[0] == reg)
            usage[reg].counters += 2;
    }
    for (const auto& [start, loop] : setups)
    {
        const auto first = at(start);
        if (first != actions.begin() && (first[-1].code == 0x46 || first[-1].code == 0x55) &&
            actions.end() - first >= 4 && first->code == 0x87 && first->args.size() == 1 &&
            first[1].code == 0x96 && first[1].args.size() == 1 && first[1].args[0] == 2 &&
            first[2].code == 0x49 && first[3].code == 0x9D)
            ++usage[first->args[0]].keys;
    }

    // Local names can also occur in pushed strings, nested closures and
    // inherited constant pools. Reserve them even for dynamic lookups.
    const std::string_view bytes(reinterpret_cast<const char*>(function.body.data()), function.body.size());
    unsigned next_index = 0, next_key = 0;
    for (const auto reg : order)
    {
        const auto& use = usage.at(reg);
        if (!bindings[reg].empty() || (use.writes != use.counters && use.writes != use.keys))
            continue;
        auto& next = use.keys ? next_key : next_index;
        while (next < 32)
        {
            std::string candidate = use.keys ? "key" : "index";
            if (++next > 1) candidate += std::to_string(next);
            if (candidate == function.name || bytes.find(candidate) != bytes.npos ||
                std::ranges::find(function.parameters, candidate, &std::pair<std::string, unsigned>::first) != function.parameters.end() ||
                std::ranges::find(constants, candidate) != constants.end())
                continue;
            bindings[reg] = std::move(candidate);
            break;
        }
    }
}

struct Switch
{
    unsigned reg;
    std::size_t end;
    std::map<std::size_t, std::vector<std::string>> labels;
};

bool case_operand(unsigned code)
{
    return code == 0x96 || code == 0x1C || code == 0x4E;
}

std::optional<std::size_t> enumeration_cleanup(ActionIterator first, ActionIterator end)
{
    if (end - first < 5 || first[0].args.size() != 1 || first[0].args.front() != 2 || first[1].code != 0x49 ||
        first[2].code != 0x12 || first[3].code != 0x9D || avm1_branch(first[3]) != static_cast<std::int64_t>(first->offset))
        return {};
    auto exit = first + 4;
    while (exit != end && condition_expression(exit->code))
        ++exit;
    if (exit == end || (exit->code != 0x3E && exit->code != 0x2A))
        return {};
    return first[3].next;
}

std::optional<std::string> switch_case(ActionIterator first, ActionIterator equal, std::string_view selector,
    const std::vector<std::string>& constants, const RegisterNames* bindings, bool first_case)
{
    Expressions stack;
    if (first_case)
        stack.push(std::string(selector));
    for (auto action = first; action != equal; ++action)
    {
        if (action->code == 0x96)
        {
            Reader args(action->args);
            while (args.remaining())
            {
                auto value = push_value(args, constants, bindings);
                if (value.starts_with("constant_") || value == "undefined")
                    return {};
                stack.push(std::move(value));
            }
        }
        else if (action->code == 0x1C && !stack.empty())
            stack.push(variable(stack.pop()));
        else if (action->code == 0x4E && stack.size() >= 2)
        {
            const auto key = stack.pop();
            stack.push(member_expression(stack.pop(), key));
        }
        else
            return {};
    }
    if (stack.size() != 2)
        return {};
    auto key = stack.pop();
    if (stack.pop() != selector)
        return {};
    return key;
}

std::optional<Switch> switch_dispatch(const std::vector<Avm1Action>& actions, std::size_t branch,
    std::size_t limit, const std::vector<std::string>& constants, const RegisterNames* bindings)
{
    constexpr std::ptrdiff_t operand_limit = 32;
    if (branch < 3 || actions[branch - 1].code != 0x66)
        return {};
    const auto equal = actions.begin() + branch - 1;
    auto first = equal;
    while (first != actions.begin() && equal - first < operand_limit && case_operand((first - 1)->code))
        --first;
    if (first == actions.begin() || (first - 1)->code != 0x87)
        return {};
    Switch result{Reader((first - 1)->args).u8(), 0, {}};
    const auto selector = register_name(result.reg, bindings);
    const auto add_case = [&](std::optional<std::string> key, const Avm1Action& jump)
    {
        const auto target = avm1_branch(jump);
        if (!key || target < static_cast<std::int64_t>(jump.next) || target >= static_cast<std::int64_t>(limit) ||
            (!result.labels.empty() && target < static_cast<std::int64_t>(result.labels.rbegin()->first)))
            return false;
        result.labels[static_cast<std::size_t>(target)].push_back("case " + *key + ':');
        return true;
    };
    if (!add_case(switch_case(first, equal, selector, constants, bindings, true), actions[branch]))
        return {};
    auto next = actions.begin() + branch + 1;
    while (next != actions.end() && case_operand(next->code))
    {
        auto compare = next;
        while (compare != actions.end() && compare - next < operand_limit && case_operand(compare->code))
            ++compare;
        if (actions.end() - compare < 2 || compare[0].code != 0x66 || compare[1].code != 0x9D ||
            !add_case(switch_case(next, compare, selector, constants, bindings, false), compare[1]))
            return {};
        next = compare + 2;
    }
    if (result.labels.size() < 2 || next == actions.end() || next->code != 0x99)
        return {};
    const auto fallback = avm1_branch(*next);
    if (fallback < static_cast<std::int64_t>(next->next) || fallback > static_cast<std::int64_t>(limit))
        return {};
    result.labels[static_cast<std::size_t>(fallback)].push_back("default:");
    if (result.labels.begin()->first != next->next)
        return {};

    // Case entries and the common exit must land on action boundaries.
    const auto last_case = result.labels.rbegin()->first;
    for (const auto& [entry, labels] : result.labels)
    {
        const auto action = std::ranges::lower_bound(actions, entry, {}, &Avm1Action::offset);
        if ((action == actions.end() || action->offset != entry) && entry != limit)
            return {};
        if (entry == next->next || action == actions.begin() || std::prev(action)->code != 0x99)
            continue;
        const auto target = avm1_branch(*std::prev(action));
        if (target < static_cast<std::int64_t>(last_case) || target <= static_cast<std::int64_t>(entry) ||
            (target == static_cast<std::int64_t>(last_case) && target != fallback))
            continue;
        if (target > static_cast<std::int64_t>(limit) || (result.end && target != static_cast<std::int64_t>(result.end)))
            return {};
        result.end = static_cast<std::size_t>(target);
    }
    if (!result.end)
        return {};
    const auto join = std::ranges::lower_bound(actions, result.end, {}, &Avm1Action::offset);
    if (result.end != limit && (join == actions.end() || join->offset != result.end))
        return {};
    result.labels.erase(result.end);
    return result;
}

bool writes_register(ByteView bytes, unsigned reg, unsigned depth = 0)
{
    if (depth >= 32)
        return true;
    for (const auto& action : avm1_actions(bytes))
    {
        if (action.code == 0x87 && Reader(action.args).u8() == reg)
            return true;
        if (action.function)
            continue;
        if (!action.nested.empty() && writes_register(action.nested, reg, depth + 1))
            return true;
        if (action.handler && (action.handler->reg == reg ||
            (action.handler->caught && writes_register(*action.handler->caught, reg, depth + 1)) ||
            (action.handler->cleanup && writes_register(*action.handler->cleanup, reg, depth + 1))))
            return true;
    }
    return false;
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

// DoInitAction for a __Packages symbol commonly builds a constructor and
// its prototype under a namespace guard. Keep statement boundaries from
// the emitter: a function literal (including nested functions) is one item.
struct InitStatement
{
    std::size_t offset, size, indentation;
};

bool qualified_identifier(std::string_view path)
{
    while (true)
    {
        const auto dot = path.find('.');
        if (identifier(path.substr(0, dot), "").empty()) return false;
        if (dot == path.npos) return true;
        path.remove_prefix(dot + 1);
    }
}

std::string_view register_declaration(std::string_view line)
{
    if (!line.starts_with("var register")) return {};
    const auto equal = line.find(" = ");
    if (equal == line.npos || equal <= 12 || equal > 15) return {};
    const auto digits = line.substr(12, equal - 12);
    if (digits.find_first_not_of("0123456789") != digits.npos) return {};
    return line.substr(4, equal - 4);
}

std::string_view base_class(std::string_view expression)
{
    if (!expression.starts_with("new ") || !expression.ends_with("();")) return {};
    expression.remove_prefix(4);
    expression.remove_suffix(3);
    if (expression.starts_with("_global.")) expression.remove_prefix(8);
    return qualified_identifier(expression) ? expression : std::string_view{};
}

// An addProperty registration alone does not make its callbacks private.
// Count names (including quoted references) once, so retained or shared
// callbacks stay callable. Rejecting a fold on a string match is safe.
std::map<std::string_view, unsigned> accessor_uses(std::string_view text)
{
    std::map<std::string_view, unsigned> uses;
    for (auto pos = text.find("__"); pos != text.npos; pos = text.find("__", pos))
    {
        const auto token = text.substr(pos);
        pos += 2;
        if (!token.starts_with("__get__") && !token.starts_with("__set__")) continue;
        constexpr auto alphabet = "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_$";
        auto name = token.substr(0, token.find_first_not_of(alphabet));
        ++uses[name];
        pos += name.size() - 2;
    }
    return uses;
}

struct ClassMethod
{
    std::string prefix, name;
    std::string_view body;
    bool needs_closing_brace{};
};

struct ClassProperty
{
    std::string prefix, name;
    bool writable;
};

void render_members(Output& result, std::string_view raw, const std::string& qualified,
    std::vector<ClassMethod>& methods, const std::vector<ClassProperty>& properties)
{
    Output wrappers;
    if (!properties.empty())
    {
        const auto uses = accessor_uses(raw);
        const auto count = [&](std::string_view name)
        {
            const auto entry = uses.find(name);
            return entry == uses.end() ? 0u : entry->second;
        };
        std::map<std::string, ClassMethod*> by_name;
        for (auto& method : methods)
            by_name.emplace(method.prefix + method.name, &method);
        for (const auto& [prefix, property, writable] : properties)
        {
            const auto getter = "__get__" + property;
            const auto setter = "__set__" + property;
            const auto receiver = prefix.empty() ? "this." : qualified + ".";
            const auto read = by_name[prefix + getter];
            const auto write = writable ? by_name[prefix + setter] : nullptr;
            const auto epilogue = "\n        return " + receiver + getter + "();\n    }";
            const auto automatic_return = write && write->body.ends_with(epilogue);
            // Keep the original argument name, and strip only the compiler's
            // final read-back from a setter with no other value returns.
            auto setter_body = write ? write->body : std::string_view{};
            if (automatic_return)
                setter_body.remove_suffix(epilogue.size());
            const auto close = setter_body.find(") {");
            if (read && read->body.starts_with("() {") && count(getter) == 2u + automatic_return &&
                (!writable || (write && count(setter) == 2 && close != setter_body.npos &&
                    !identifier(setter_body.substr(1, close - 1), "").empty() && setter_body.find("return ") == setter_body.npos)))
            {
                read->name = "get " + property;
                if (write)
                {
                    write->name = "set " + property;
                    write->body = setter_body;
                    write->needs_closing_brace = automatic_return;
                }
                continue;
            }

            wrappers.add("\n    " + prefix + "function get " + property + "() {\n        return " + receiver + getter + "();\n    }\n");
            if (writable)
                wrappers.add("\n    " + prefix + "function set " + property + "(value) {\n        " + receiver + setter + "(value);\n    }\n");
        }
    }
    for (const auto& method : methods)
    {
        result.add("\n    " + method.prefix + "function " + method.name);
        result.add(method.body);
        if (method.needs_closing_brace)
            result.add("\n    }");
        result.add("\n");
    }
    result.add(std::move(wrappers).take());
}

std::string reconstruct_class(std::string_view name, std::string_view raw, const std::vector<InitStatement>& spans)
{
    if (name.empty() || name.size() > 512 || !qualified_identifier(name) || spans.empty()) return {};
    // Require complete statement coverage before hiding any scaffolding.
    std::size_t end = 0;
    for (const auto& item : spans)
    {
        if (item.offset != end || item.indentation > 4) return {};
        end += item.indentation + item.size + 1;
    }
    if (end != raw.size()) return {};

    std::size_t pos = 0;
    const auto peek = [&](std::size_t indent = 4) -> std::string_view
    {
        if (pos == spans.size() || spans[pos].indentation != indent) return {};
        return raw.substr(spans[pos].offset + indent, spans[pos].size);
    };
    const auto accept = [&](const std::string& expected, std::size_t indent = 4)
    {
        if (peek(indent) != expected) return false;
        ++pos;
        return true;
    };
    const auto qualified = std::string(name);
    const auto global = "_global." + qualified;
    const auto simple = qualified.substr(qualified.rfind('.') + 1);
    for (auto dot = name.find('.'); dot != name.npos; dot = name.find('.', dot + 1))
    {
        const auto path = "_global." + qualified.substr(0, dot);
        if (!accept("if (!" + path + ") {", 0)) continue;
        if (!accept(path + " = new Object();") || !accept("}", 0)) return {};
    }

    // Some authors emit the constructor and Extends directly, without
    // storing either in a register.
    const std::string header = "class " + qualified;
    const auto direct = global + " = function";
    if (peek(0).starts_with(direct + "(") && peek(0).ends_with("\n};"))
    {
        auto body = peek(0).substr(direct.size());
        body.remove_suffix(1);
        ++pos;
        const auto prefix = global + ".prototype = ";
        std::string base;
        if (peek(0).starts_with(prefix))
        {
            const auto type = base_class(peek(0).substr(prefix.size()));
            if (type.empty()) return {};
            base = " extends " + std::string(type);
            ++pos;
        }
        if (pos != spans.size()) return {};
        std::string result = header + base + " {\n    function " + simple;
        for (const auto c : body)
        {
            result += c;
            if (c == '\n') result += "    ";
        }
        return result + "\n}\n";
    }

    if (!accept("if (!" + global + ") {", 0)) return {};
    const auto ctor = std::string(register_declaration(peek()));
    const auto assignment = "var " + ctor + " = function";
    if (ctor.empty() || !peek().starts_with(assignment + "(") || !peek().ends_with("\n    };")) return {};
    auto constructor = peek().substr(assignment.size());
    constructor.remove_suffix(1);
    ++pos;
    std::string path = global;
    if (!accept(path + " = " + ctor + ";"))
    {
        path = qualified;
        if (!accept(path + " = " + ctor + ";")) return {};
    }

    const auto proto = std::string(register_declaration(peek()));
    if (proto.empty() || proto == ctor) return {};
    const auto initializer = peek().substr(("var " + proto + " = ").size());
    ++pos;
    std::string base;
    if (initializer != ctor + ".prototype;")
    {
        const auto type = base_class(initializer);
        if (type.empty() || !accept(path + ".prototype = " + proto + ";")) return {};
        base = " extends " + std::string(type);
    }

    Output fields;
    std::vector<ClassMethod> methods;
    std::vector<ClassProperty> properties;
    std::set<std::string> seen;
    std::set<std::string> required;
    while (pos < spans.size() && peek() != "ASSetPropFlags(" + path + ".prototype, null, 1);")
    {
        auto line = peek();
        ++pos;
        const bool shared = line.starts_with(ctor + ".");
        if (!shared && !line.starts_with(proto + ".")) return {};
        const auto& owner = shared ? ctor : proto;
        const std::string prefix = shared ? "static " : "";
        line.remove_prefix(owner.size() + 1);
        if (line.starts_with("addProperty(\""))
        {
            const auto stop = line.find('"', 13);
            if (stop == line.npos) return {};
            const auto property = identifier(line.substr(13, stop - 13), "");
            if (property.empty() || !seen.insert(prefix + property).second) return {};
            const auto getter = "__get__" + property;
            const auto setter = "__set__" + property;
            const auto start = "addProperty(\"" + property + "\", " + owner + "." + getter + ", ";
            if (!line.starts_with(start)) return {};
            const auto tail = line.substr(start.size());
            required.insert(prefix + getter);
            const bool writable = tail == owner + "." + setter + ");";
            if (writable) required.insert(prefix + setter);
            else if (tail != "function() {\n    });") return {};
            properties.push_back({prefix, property, writable});
            continue;
        }

        const auto equal = line.find(" = ");
        if (equal == line.npos || !line.ends_with(';')) return {};
        const auto member = identifier(line.substr(0, equal), "");
        if (member.empty() || !seen.insert(prefix + member).second) return {};
        auto value = line.substr(equal + 3);
        if (value.starts_with("function(") && value.ends_with("\n    };"))
        {
            value.remove_prefix(8);
            value.remove_suffix(1);
            methods.push_back({prefix, member, value});
        }
        else
        {
            if (value.find('\n') != value.npos || value.find(proto) != value.npos || value.find(ctor) != value.npos)
                return {};
            fields.add("    " + prefix + "var " + member + " = ");
            fields.add(value);
            fields.add("\n");
        }
    }
    if (!accept("ASSetPropFlags(" + path + ".prototype, null, 1);") || !accept("}", 0) || pos != spans.size())
        return {};
    for (const auto& helper : required)
        if (!seen.contains(helper)) return {};
    Output result;
    result.add(header + base + " {\n");
    if (fields.size())
    {
        result.add(std::move(fields).take());
        result.add("\n");
    }
    result.add("    function " + simple);
    result.add(constructor);
    result.add("\n");
    render_members(result, raw, qualified, methods, properties);
    result.add("}\n");
    return std::move(result).take();
}

void render(ByteView bytes, bool source, Output& output, unsigned depth, bool& partial,
    std::vector<std::string> constants = {}, RegisterNames* bindings = nullptr, bool shared_stack = false, std::size_t catchSize = 0,
    std::vector<InitStatement>* init = nullptr, const Avm1Function* function_scope = nullptr)
{
    if (depth > 32)
        throw std::runtime_error("Trop de blocs AVM1 imbriqués.");
    const auto actions = avm1_actions(bytes, source ? catchSize : 0);
    constexpr std::size_t expression_limit = 64 * 1024;
    Expressions stack(expression_limit);
    const std::string indent(depth * 4, ' ');
    struct CounterWrite
    {
        std::size_t next, begin, end;
        std::string name, text;
        bool step;
    };
    std::optional<CounterWrite> previous_write;
    struct Conditional
    {
        std::size_t end;
        std::optional<std::size_t> otherwise;
        Expressions entry;
        bool in_else{};
        std::optional<Loop> loop;
        std::string test;
        std::size_t opening{}, body{};
        std::optional<std::string> left;
        std::optional<Switch> selection;
        bool in_case{};
        std::size_t else_opening{};
        std::optional<CounterWrite> initializer;
    };
    std::vector<Conditional> conditionals;
    struct LogicalExpression
    {
        std::size_t end;
        bool conjunction;
        std::size_t depth;
    };
    std::vector<LogicalExpression> logical;
    std::optional<std::size_t> logical_pop;
    std::size_t skip_until = 0;
    // A one-field object produces precisely one key and the null sentinel.
    // Keep that fact only through a direct assignment and literal pushes.
    std::optional<std::size_t> single_field;
    std::string single_binding;
    unsigned case_depth = 0;
    struct CallSite { std::size_t position, indentation; };
    std::vector<CallSite> calls;
    std::map<std::size_t, std::string> discarded_calls;
    std::size_t linear_tail = 0;
    if (source && !shared_stack)
        for (const auto& action : actions)
            if (action.code == 0x99 || action.code == 0x9D || action.code == 0x8A || action.code == 0x8D ||
                action.code == 0x8F || action.code == 0x94 || action.code == 0x3E || action.code == 0x2A ||
                action.code == 0x4C || action.code == 0x4D)
                linear_tail = action.next;
    std::set<std::string> declared_registers;
    if (bindings)
        for (const auto& name : *bindings)
            if (!name.empty())
                declared_registers.insert(name);
    auto statement = [&](std::string_view text)
    {
        const auto spaces = (conditionals.size() + case_depth) * 4;
        if (init && init->size() < 16384)
            init->push_back({output.size(), text.size(), spaces});
        output.add(indent + std::string(spaces, ' ') + std::string(text) + '\n');
    };
    // Only fold a write back to the same stable location. Never turn
    // calls, subscripts or chains of getters into a single evaluation.
    const auto assign = [&](const Avm1Action& action, const std::string& target, const std::string& value,
                            std::size_t left_size, bool declare)
    {
        const auto dot = target.find('.');
        const bool stable = dot == target.npos ? !identifier(target, "").empty() :
            ((target.starts_with("this.") || target.starts_with("_root.") || target.starts_with("_global.")) &&
             !identifier(std::string_view(target).substr(dot + 1), "").empty());
        const auto write = [&](const std::string& text, bool step)
        {
            const auto begin = output.size();
            statement(text);
            if (init || shared_stack || !stable || dot != target.npos || !stack.empty() ||
                text.size() > 120 || text.find('\n') != text.npos)
                return;
            auto next = action.next;
            if (action.code == 0x87)
            {
                // StoreRegister leaves the value on the stack. A consumed
                // result would also be part of a surrounding expression.
                const auto pop = &action + 1;
                if (pop == actions.data() + actions.size() || pop->code != 0x17)
                    return;
                next = pop->next;
            }
            previous_write = CounterWrite{next, begin, output.size(), target, text.substr(0, text.size() - 1), step};
        };
        if (!declare && stable && &action != actions.data())
        {
            const auto prior = (&action - 1)->code;
            if ((prior == 0x50 || prior == 0x51) &&
                value == "Number(" + target + (prior == 0x50 ? ") + 1" : ") - 1"))
            {
                write(target + (prior == 0x50 ? "++;" : "--;"), true);
                return;
            }
            // The operator offset comes from the expression tree. A textual
            // prefix alone would wrongly rewrite x = (x + a) + b as x += a + b.
            if (left_size == target.size() && value.starts_with(target) &&
                (prior == 0x47 || (prior >= 0x0B && prior <= 0x0D) || prior == 0x3F ||
                 (prior >= 0x60 && prior <= 0x65)))
            {
                const auto op = left_size + 1;
                const auto space = value.find(' ', op);
                if (space != value.npos)
                {
                    write(value.substr(0, space) + '=' + value.substr(space) + ';', prior == 0x47 || prior == 0x0B);
                    return;
                }
            }
        }
        write(std::string(declare ? "var " : "") + target + " = " + value + ';', false);
    };
    const auto at_offset = [&](std::int64_t offset)
    {
        return std::ranges::lower_bound(actions, offset, {}, [](const Avm1Action& action)
        {
            return static_cast<std::int64_t>(action.offset);
        });
    };
    const auto push_call = [&](std::size_t offset, std::string expression)
    {
        if (shared_stack || offset < linear_tail)
        {
            stack.push(std::move(expression));
            return;
        }
        stack.push(std::move(expression), calls.size());
        calls.push_back({output.size(), conditionals.size() + case_depth + depth});
    };
    // At block exit, unconsumed results disappear. Calls still belong at their original evaluation site.
    const auto consume_terminal_calls = [&]
    {
        while (const auto call = stack.top_origin())
        {
            const auto& site = calls[*call];
            discarded_calls.try_emplace(*call, std::string(site.indentation * 4, ' ') + stack.pop() + ";\n");
        }
    };
    const auto write_terminal_calls = [&]
    {
        // A compiler can leave the result of addProperty and other calls
        // on the stack. Merge them into the initializer in evaluation order.
        if (init && !discarded_calls.empty())
        {
            std::vector<InitStatement> merged;
            std::size_t next = 0, shift = 0;
            const auto append_until = [&](std::size_t position)
            {
                while (next < init->size() && (*init)[next].offset < position)
                {
                    merged.push_back((*init)[next++]);
                    merged.back().offset += shift;
                }
            };
            for (const auto& [id, text] : discarded_calls)
            {
                const auto& site = calls[id];
                append_until(site.position);
                const auto spaces = site.indentation * 4;
                merged.push_back({site.position + shift, text.size() - spaces - 1, spaces});
                shift += text.size();
            }
            append_until(output.size());
            *init = std::move(merged);
        }
        for (auto call = discarded_calls.rbegin(); call != discarded_calls.rend(); ++call)
            output.insert(calls[call->first].position, call->second);
    };
    const auto flush_discarded_expression = [&](const Conditional& block)
    {
        if (!block.loop && !block.selection && block.entry.empty() && !stack.empty())
        {
            const auto join = at_offset(block.end);
            if (join == actions.end() || join->code == 0 || (join->code == 0x17 &&
                (join + 1 == actions.end() || (join + 1)->code == 0)))
                consume_terminal_calls();
            if (stack.size() == 1 && join != actions.end() && join->offset == block.end && join->code == 0x17)
                statement(stack.pop() + ';');
        }
    };
    const auto finish_counted_loop = [&](const Conditional& block)
    {
        if (partial || !block.initializer || !previous_write || !previous_write->step ||
            previous_write->name != block.initializer->name || previous_write->end != output.size() ||
            previous_write->begin < block.body || previous_write->next != block.loop->latch)
            return;
        // A continue targeting the test skips the increment in a while,
        // but executes it in a for. The same applies to a jump to the latch.
        const auto& loop = *block.loop;
        const auto latch = at_offset(loop.latch);
        for (auto it = at_offset(loop.head); it != latch; ++it)
            if (it->code == 0x99 || it->code == 0x9D)
            {
                const auto target = avm1_branch(*it);
                if (target == static_cast<std::int64_t>(loop.head) || target == static_cast<std::int64_t>(loop.latch))
                    return;
            }
        const auto& start = *block.initializer;
        auto header = indent + std::string((conditionals.size() + case_depth) * 4, ' ') +
            "for (" + start.text + "; " + block.test + "; " + previous_write->text + ") {\n";
        // Only rewrite a pair of adjacent, complete statements. Deferred
        // calls can only occur after the last jump, outside this loop.
        output.truncate(previous_write->begin);
        // Keep the body at its existing indentation.
        output.replace(start.begin, block.body - start.begin, header);
        previous_write.reset();
    };
    const auto close = [&](std::size_t at)
    {
        while (!conditionals.empty() && conditionals.back().end <= at)
        {
            flush_discarded_expression(conditionals.back());
            auto block = std::move(conditionals.back());
            conditionals.pop_back();
            case_depth -= block.in_case;
            if (block.left && output.size() == block.body && stack.size() == block.entry.size() + 1)
            {
                const auto right = stack.pop_value();
                stack = std::move(block.entry);
                stack.as3_conditional(block.test, *block.left, right);
                output.truncate(block.opening);
                continue;
            }
            if (stack.size() != block.entry.size())
            {
                partial = true;
                output.add(indent + std::string((conditionals.size() + case_depth + 1) * 4, ' ') +
                    "// Les branches produisent des piles d’expressions différentes.\n");
                stack = std::move(block.entry);
            }
            finish_counted_loop(block);
            statement("}");
        }
    };
    const auto end = actions.empty() ? 0 : (actions.back().code ? actions.back().next : actions.back().offset);
    // Record entry points including the action-count branches of both
    // WaitForFrame variants. Crossing one could hide a live statement.
    std::map<std::size_t, unsigned> entries;
    std::map<std::size_t, Loop> post_tests;
    if (source)
        for (auto it = actions.begin(); it != actions.end(); ++it)
        {
            if (it->code == 0x8A || it->code == 0x8D)
            {
                Reader args(it->args);
                if (it->code == 0x8A) args.skip(2);
                const auto count = args.u8();
                if (actions.end() - it > 1 + count)
                    ++entries[it[1 + count].offset];
            }
            if (it->code != 0x99 && it->code != 0x9D) continue;
            const auto target = avm1_branch(*it);
            if (target < 0 || target > static_cast<std::int64_t>(end)) continue;
            const auto start = static_cast<std::size_t>(target);
            ++entries[start];
            if (it->code == 0x9D && start < it->offset)
                post_tests.emplace(start, Loop{start, it->offset});
        }
    const auto has_entry = [&](std::size_t start, std::size_t finish)
    {
        const auto first = entries.lower_bound(start);
        return first != entries.end() && first->first < finish;
    };
    const auto block_limit = [&]
    {
        return conditionals.empty() ? end : conditionals.back().in_else ? conditionals.back().end :
            conditionals.back().otherwise.value_or(conditionals.back().end);
    };
    std::map<std::size_t, Loop> loops;
    std::map<std::size_t, Loop> loop_setups;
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
                bool setup = false;
                while (test->offset < action.offset)
                {
                    const auto code = test->code;
                    if (!(condition_expression(code) || code == 0x3D || code == 0x52 || code == 0x87 || code == 0x17))
                        break;
                    setup |= code == 0x87 || code == 0x17;
                    ++test;
                }
                if (test->code == 0x9D && avm1_branch(*test) == static_cast<std::int64_t>(action.next))
                {
                    auto& destinations = setup ? loop_setups : loops;
                    destinations.try_emplace(setup ? static_cast<std::size_t>(start) : test->offset,
                        Loop{static_cast<std::size_t>(start), action.offset});
                }
            }
    if (function_scope && bindings)
        name_loop_registers(*function_scope, actions, loops, loop_setups, constants, *bindings);
    const auto transfer = [&](std::int64_t target) -> std::string_view
    {
        bool inner_selection = false;
        for (auto block = conditionals.rbegin(); block != conditionals.rend(); ++block)
        {
            if (!inner_selection && (block->selection || block->loop) && target == static_cast<std::int64_t>(block->end))
                return "break;";
            if (block->loop)
                return target == static_cast<std::int64_t>(block->loop->head) ? "continue;" : "";
            inner_selection |= block->selection.has_value();
        }
        return "";
    };
    for (const auto& action : actions)
    {
        const auto offset = action.offset;
        const auto op = action.code;
        if (offset < skip_until)
            continue;
        close(offset);
        if (single_field && (entries.contains(offset) || (single_binding.empty()
            ? offset != *single_field || (op != 0x55 && op != 0x1D && op != 0x3C)
            : op != 0x96 && op != 0x46)))
            single_field.reset();
        if (!conditionals.empty() && conditionals.back().selection)
        {
            auto& block = conditionals.back();
            if (const auto label = block.selection->labels.find(offset); label != block.selection->labels.end())
            {
                case_depth -= block.in_case;
                for (const auto& text : label->second)
                    statement(text);
                ++case_depth;
                block.in_case = true;
                stack = block.entry;
            }
        }
        while (!logical.empty() && logical.back().end == offset)
        {
            auto expression = std::move(logical.back());
            logical.pop_back();
            if (stack.size() == expression.depth + 1)
            {
                stack.binary(expression.conjunction ? "&&" : "||");
            }
            else
            {
                partial = true;
                statement(std::format("// 0x{:04X} : Expression logique incomplète.", offset));
            }
        }
        if (logical_pop == offset)
        {
            logical_pop.reset();
            continue;
        }
        if (!conditionals.empty() && conditionals.back().otherwise == offset)
        {
            flush_discarded_expression(conditionals.back());
            auto block = std::move(conditionals.back());
            conditionals.pop_back();
            if (!block.test.empty() && output.size() == block.body && stack.size() == block.entry.size() + 1)
                block.left = stack.pop_value();
            block.else_opening = output.size();
            statement("} else {");
            block.body = output.size();
            stack = block.entry;
            block.in_else = true;
            conditionals.push_back(std::move(block));
        }
        // An enumeration drains unused keys before a return or throw.
        if (source && op == 0x96 && action.args.size() == 1 && action.args.front() == 2 &&
            std::ranges::any_of(conditionals, [](const Conditional& block) { return block.loop && block.loop->enumeration; }))
            if (const auto next = enumeration_cleanup(at_offset(offset), actions.end()))
            {
                skip_until = *next;
                continue;
            }
        if (const auto post = post_tests.find(offset); post != post_tests.end() && entries.at(offset) == 1 &&
            stack.empty() && conditionals.size() < 64 && !loop_setups.contains(offset))
        {
            const auto latch = at_offset(post->second.latch);
            if (latch->next <= block_limit())
            {
                statement("do {");
                conditionals.push_back({latch->next, std::nullopt, stack, false, post->second});
            }
        }
        if (const auto setup = loop_setups.find(offset); setup != loop_setups.end())
        {
            const auto finish = at_offset(setup->second.latch)->next;
            const auto boundary = conditionals.empty() ? end :
                (conditionals.back().in_else ? conditionals.back().end : conditionals.back().otherwise.value_or(conditionals.back().end));
            if (finish <= boundary && conditionals.size() < 64)
            {
                statement("while (true) {");
                conditionals.push_back({finish, std::nullopt, stack, false, setup->second});
            }
        }
        if (!op)
        {
            if (!source)
                statement(std::format("{:04X}  End", offset));
            consume_terminal_calls();
            write_terminal_calls();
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
                auto value = push_value(args, constants, source ? bindings : nullptr);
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
                signature += parameter_name(fn, i);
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
                operands = register_name(args.u8(), source ? bindings : nullptr);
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
                render(nested, false, output, depth + 1, partial, constants);
            if (action.handler)
            {
                const auto& handler = *action.handler;
                if (handler.caught)
                {
                    statement(handler.reg ? std::format("Catch register{}", *handler.reg) : "Catch " + handler.name);
                    render(*handler.caught, false, output, depth + 1, partial, constants);
                }
                if (handler.cleanup)
                {
                    statement("Finally");
                    render(*handler.cleanup, false, output, depth + 1, partial, constants);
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
        case 0x12: stack.negate(); break;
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
                const auto at = at_offset(offset);
                if (stack.top_origin() && (at + 1 == actions.end() || (at + 1)->code == 0))
                {
                    consume_terminal_calls();
                    break;
                }
                const auto value = stack.pop();
                if (at == actions.begin() || std::prev(at)->code != 0x87 ||
                    value != register_name(Reader(std::prev(at)->args).u8(), bindings))
                    statement(value + ';');
            }
            break;
        case 0x18: stack.push("int(" + stack.pop_value() + ')'); break;
        case 0x20: statement("setTarget(" + stack.pop() + ");"); break;
        case 0x1C: stack.push(variable(stack.pop())); break;
        case 0x1D: case 0x3C:
        {
            const auto left = stack.left_operand_size();
            const auto value = stack.pop_value();
            const auto name = variable(stack.pop());
            if (single_field == offset && single_binding.empty() && stack.empty() && !identifier(name, "").empty())
            {
                single_binding = name;
                single_field = action.next;
            }
            else single_field.reset();
            assign(action, name, value, left, op == 0x3C);
            break;
        }
        case 0x22: case 0x23:
        {
            const auto value = op == 0x23 ? stack.pop_value() : std::string{};
            const auto property = movie_property(stack.pop());
            const auto target = stack.pop();
            auto object = target;
            if (target.size() >= 2 && target.starts_with('"') && target.ends_with('"'))
            {
                object = clip_path(std::string_view(target).substr(1, target.size() - 2));
                if (object.empty()) object = "eval(" + target + ')';
            }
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
        case 0x26: statement("trace(" + stack.pop_value() + ");"); break;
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
                        constrained, target, lock, left, top, right, bottom, target, lock));
                else
                    statement(std::format("startDrag({}, {}, {}, {}, {}, {});", target, lock, left, top, right, bottom));
            }
            break;
        }
        case 0x28: statement("stopDrag();"); break;
        case 0x2A: statement("throw " + stack.pop_value() + ';'); break;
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
            statement(std::format("// {} implements {}", type, stack.arguments(count, false, true)));
            break;
        }
        case 0x2D:
            stack.push("fscommand2(" + stack.arguments(literal_count(stack.pop()), false, true) + ')');
            break;
        case 0x30: stack.push("random(" + stack.pop_value() + ')'); break;
        case 0x32: case 0x33: case 0x36: case 0x37:
            stack.push(std::string(op == 0x32 ? "ord(" : op == 0x33 ? "chr(" : op == 0x36 ? "mbord(" : "mbchr(") + stack.pop() + ')');
            break;
        case 0x34: stack.push("getTimer()"); break;
        case 0x3A:
        {
            const auto key = stack.pop(), object = stack.pop();
            stack.push("delete " + member_expression(object, key));
            break;
        }
        case 0x3B: stack.push("delete " + variable(stack.pop())); break;
        case 0x3D: case 0x40:
        {
            const auto function = variable(stack.pop());
            const auto argument_count = literal_count(stack.pop());
            push_call(offset, std::format("{}{}({})", op == 0x40 ? "new " : "", function,
                stack.arguments(argument_count, false, true)));
            break;
        }
        case 0x3E: statement("return " + stack.pop_value() + ';'); break;
        case 0x3F: stack.binary("%"); break;
        case 0x41: statement("var " + variable(stack.pop()) + ';'); break;
        case 0x42:
        {
            const auto count = literal_count(stack.pop());
            stack.push('[' + stack.arguments(count, false, true) + ']');
            break;
        }
        case 0x43:
        {
            const auto count = literal_count(stack.pop());
            std::vector<std::string> properties;
            for (unsigned i = 0; i < count; ++i)
            {
                const auto value = stack.pop_value(), key = stack.pop();
                if (!key.starts_with('"'))
                    throw std::runtime_error("Clé d’objet calculée à l’exécution.");
                properties.push_back(key + ": " + value);
            }
            std::string object = "{";
            for (auto item = properties.rbegin(); item != properties.rend(); ++item)
                object += (item == properties.rbegin() ? "" : ", ") + *item;
            stack.push(object + '}');
            single_binding.clear();
            single_field.reset();
            if (count == 1 && !properties.front().starts_with("\"__proto__\":"))
                single_field = action.next;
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
            // Swap/pop may discard just the sentinel instead of testing it
            // in a loop. Unknown key counts have a different stack effect.
            const bool one_key = single_field && (op == 0x55 ? *single_field == offset && single_binding.empty() :
                !single_binding.empty() && object == single_binding);
            single_field.reset();
            if (one_key && stack.size() == 1 && actions.end() - first >= 3 &&
                first[0].code == 0x4D && first[1].code == 0x17 && (first[2].code == 0x1D || first[2].code == 0x3C) &&
                first[2].next <= block_limit() && !has_entry(action.next, first[2].next))
            {
                const auto target = variable(stack.as3_top_value());
                if (!identifier(target, "").empty())
                {
                    stack.pop();
                    statement(std::format("for ({}{} in {}) {{", first[2].code == 0x3C ? "var " : "", target, object));
                    statement("    break;");
                    statement("}");
                    skip_until = first[2].next;
                    break;
                }
            }
            if (actions.end() - first < 4 || first[0].code != 0x87 || first[1].code != 0x96 ||
                first[1].args.size() != 1 || first[1].args[0] != 2 || first[2].code != 0x49 || first[3].code != 0x9D)
            {
                partial = true;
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
                partial = true;
                statement("// Enumerate " + object + " · voir les instructions.");
                stack.push("undefined");
                break;
            }
            const auto name = register_name(Reader(first->args).u8(), bindings);
            const auto declaration = declared_registers.insert(name).second ? "var " : "";
            statement(std::format("for ({}{} in {}) {{", declaration, name, object));
            conditionals.push_back({static_cast<std::size_t>(finish), std::nullopt, stack, false,
                Loop{first->offset, std::prev(destination)->offset, true}});
            skip_until = first[3].next;
            break;
        }
        case 0x4A: stack.push("Number(" + stack.pop_value() + ')'); break;
        case 0x4B: stack.push("String(" + stack.pop_value() + ')'); break;
        case 0x4C: stack.duplicate(); break;
        case 0x4D:
        {
            auto right = stack.pop(), left = stack.pop();
            stack.push(std::move(right));
            stack.push(std::move(left));
            break;
        }
        case 0x50: case 0x51:
            stack.push("Number(" + stack.pop_value() + ')');
            stack.push("1");
            stack.binary(op == 0x50 ? "+" : "-");
            break;
        case 0x52: case 0x53:
        {
            const auto member = stack.pop(), object = stack.pop();
            const auto count = literal_count(stack.pop());
            auto callable = member == "\"\"" || member == "undefined" ? object : member_expression(object, member);
            push_call(offset, std::format("{}{}({})", op == 0x53 ? "new " : "", callable, stack.arguments(count, false, true)));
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
            const auto left = stack.left_operand_size();
            const auto value = op == 0x4F ? stack.pop_value() : std::string{};
            const auto member = stack.pop_value();
            const auto object = stack.pop();
            auto property = member_expression(object, member);
            if (op == 0x4E)
                stack.push(std::move(property));
            else
                assign(action, property, value, left, false);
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
            const auto left = stack.left_operand_size();
            const auto value = stack.pop_value();
            if (value != operands)
                assign(action, operands, value, left, declared_registers.insert(operands).second);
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
            auto finish = count < remain ? (first + 1 + count)->offset : end;
            // A short skip can fall in the middle of a literal assignment.
            // If the skipped pushes are the only possible source of its
            // operands, keep the complete write inside the frame guard.
            if (count && count < remain && stack.empty())
            {
                auto cursor = first + 1;
                unsigned values = 0;
                while (cursor != actions.end() && cursor->code == 0x96 && values <= 3)
                {
                    Reader pushed(cursor->args);
                    while (pushed.remaining() && values <= 3)
                    {
                        push_value(pushed, constants, bindings);
                        ++values;
                    }
                    ++cursor;
                }
                if (cursor != actions.end() && cursor->offset >= finish && cursor->next <= block_limit() &&
                    entries.at(finish) == 1 && !has_entry(action.next, finish) && !has_entry(finish + 1, cursor->next) &&
                    ((values == 2 && (cursor->code == 0x1D || cursor->code == 0x3C)) ||
                     (values == 3 && (cursor->code == 0x4F || cursor->code == 0x23))))
                    finish = cursor->next;
            }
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
            const auto body_depth = depth + 1 + case_depth + static_cast<unsigned>(conditionals.size());
            const auto& function_info = *action.function;
            const auto anonymous = function_info.name.empty();
            Output body;
            try
            {
                RegisterNames locals;
                if (op == 0x8E)
                {
                    constexpr std::pair<unsigned, std::string_view> preloads[]{
                        {1, "this"}, {4, "arguments"}, {16, "super"}, {64, "_root"}, {128, "_parent"}, {256, "_global"}};
                    unsigned reg = 0;
                    for (const auto& [flag, name] : preloads)
                    {
                        if (!(function_info.flags & flag))
                            continue;
                        ++reg;
                        if (writes_register(nested, reg))
                        {
                            locals[reg] = register_name(reg, nullptr);
                            body.add(std::format("{}var {} = {};\n", std::string(body_depth * 4, ' '), locals[reg], name));
                        }
                        else
                            locals[reg] = name;
                    }
                    for (std::size_t i = 0; i < function_info.parameters.size(); ++i)
                        if (const auto parameter = function_info.parameters[i].second)
                            locals[parameter] = parameter_name(function_info, i);
                }
                render(nested, true, body, body_depth, partial, constants, &locals, false, 0, nullptr,
                    op == 0x8E ? &function_info : nullptr);
            }
            catch (const std::runtime_error& error)
            {
                partial = true;
                body.add(std::format("{}// Décompilation interrompue : {}\n", std::string(body_depth * 4, ' '), error.what()));
            }
            const auto heading = anonymous ? "function" + operands.substr(operands.find('(')) : "function " + operands;
            auto function = heading + " {\n" + std::move(body).take() + std::string((body_depth - 1) * 4, ' ') + '}';
            if (anonymous)
                stack.push(std::move(function));
            else
                statement(function + '\n');
            break;
        }
        case 0x94:
            statement("with (" + stack.pop() + ") {");
            render(nested, true, output, depth + 1 + case_depth + static_cast<unsigned>(conditionals.size()), partial, constants, bindings, true);
            statement("}");
            break;
        case 0x8F:
        {
            const auto& handler = *action.handler;
            const auto inner = depth + 1 + case_depth + static_cast<unsigned>(conditionals.size());
            statement("try {");
            render(nested, true, output, inner, partial, constants, bindings, true,
                handler.caught ? handler.caught->size() : 0);
            statement("}");
            if (handler.caught)
            {
                const auto name = handler.reg ? register_name(*handler.reg, bindings) : identifier(handler.name, "error");
                statement("catch (" + name + ") {");
                render(*handler.caught, true, output, inner, partial, constants, bindings, true);
                statement("}");
            }
            if (handler.cleanup || !handler.caught)
            {
                statement("finally {");
                if (handler.cleanup)
                    render(*handler.cleanup, true, output, inner, partial, constants, bindings, true);
                statement("}");
            }
            break;
        }
        case 0x99:
        {
            const auto target = avm1_branch(action);
            if (target == static_cast<std::int64_t>(action.next))
                break;
            if (!conditionals.empty())
            {
                const auto& block = conditionals.back();
                if ((block.loop && block.loop->latch == offset) ||
                    (block.otherwise == action.next && !block.in_else && target == static_cast<std::int64_t>(block.end)))
                    break;
            }
            if (const auto jump = transfer(target); !jump.empty())
                statement(jump);
            else if (target > static_cast<std::int64_t>(action.next) &&
                     target <= static_cast<std::int64_t>(block_limit()) &&
                     (target == static_cast<std::int64_t>(end) ||
                      (at_offset(target) != actions.end() && at_offset(target)->offset == static_cast<std::size_t>(target))) &&
                     !has_entry(action.next, static_cast<std::size_t>(target)))
                skip_until = static_cast<std::size_t>(target);
            else
            {
                partial = true;
                statement("// Saut " + operands);
            }
            break;
        }
        case 0x9D:
        {
            const auto target = avm1_branch(action);
            if (!conditionals.empty() && conditionals.back().loop &&
                conditionals.back().loop->latch == offset && stack.size() == conditionals.back().entry.size() + 1)
            {
                const auto test = stack.pop_condition(false);
                conditionals.pop_back();
                statement("} while (" + test + ");");
                break;
            }
            const auto destination = at_offset(target);
            const auto explicit_target = destination != actions.end() && static_cast<std::int64_t>(destination->offset) == target;
            const auto limit = conditionals.empty() ? end :
                (conditionals.back().in_else ? conditionals.back().end :
                    conditionals.back().otherwise.value_or(conditionals.back().end));
            const auto branch = at_offset(offset);
            const auto fallthrough = std::next(branch);
            if (explicit_target && short_circuit(actions.begin(), branch, actions.end()) &&
                target <= static_cast<std::int64_t>(limit) && std::next(fallthrough) < destination &&
                logical_operand(actions.begin(), std::next(fallthrough), destination))
            {
                stack.pop(); // The duplicate is tested. Keep the original with its precedence.
                if (stack.empty()) throw std::runtime_error("Opérande logique manquant.");
                logical.push_back({static_cast<std::size_t>(target), std::prev(branch)->code == 0x12, stack.size()});
                logical_pop = fallthrough->offset;
                break;
            }
            if (const auto jump = transfer(target); !jump.empty())
            {
                statement("if (" + stack.pop_condition(false) + ") {");
                output.add(indent + std::string((conditionals.size() + case_depth + 1) * 4, ' ') + std::string(jump) + '\n');
                statement("}");
                break;
            }
            if (conditionals.size() < 64)
                if (auto selection = switch_dispatch(actions, static_cast<std::size_t>(branch - actions.begin()), limit, constants, bindings))
                {
                    stack.pop();
                    skip_until = selection->labels.begin()->first;
                    statement("switch (" + register_name(selection->reg, bindings) + ") {");
                    conditionals.push_back({selection->end, std::nullopt, stack});
                    conditionals.back().selection = std::move(selection);
                    break;
                }
            if (target < static_cast<std::int64_t>(action.next) || target > static_cast<std::int64_t>(limit) ||
                (!explicit_target && target != static_cast<std::int64_t>(end)) || conditionals.size() >= 64)
            {
                partial = true;
                statement("if (" + stack.pop_condition(false) + ") { /* Saut " + operands + " */ }");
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
                    if (after > target && after <= static_cast<std::int64_t>(limit) && transfer(after).empty() &&
                        (after == static_cast<std::int64_t>(end) ||
                            (marker != actions.end() && static_cast<std::int64_t>(marker->offset) == after)))
                    {
                        otherwise = finish;
                        finish = static_cast<std::size_t>(after);
                    }
                }
            }
            auto positive = stack.pop_condition(true);
            bool chained = false;
            if (loop == loops.end() && !conditionals.empty())
            {
                const auto& parent = conditionals.back();
                // The whole else arm must be this one branch, with a matching stack.
                if (parent.in_else && !parent.left && parent.body == output.size() &&
                    parent.end == finish && parent.entry.size() == stack.size())
                {
                    output.truncate(parent.else_opening);
                    conditionals.pop_back();
                    chained = true;
                }
            }
            const auto opening = output.size();
            statement(std::string(chained ? "} else if (" : loop == loops.end() ? "if (" : "while (") +
                positive + ") {");
            if (chained) positive.clear(); // A chain cannot be folded into just its final ternary.
            conditionals.push_back({finish, otherwise, stack, false,
                loop == loops.end() ? std::nullopt : std::optional{loop->second}, std::move(positive), opening, output.size()});
            if (loop != loops.end() && previous_write && !previous_write->step && stack.empty() &&
                previous_write->end == opening && previous_write->next == loop->second.head)
            {
                auto& block = conditionals.back();
                auto test = std::string_view(block.test);
                if (test.starts_with("!(")) test.remove_prefix(2);
                const auto& name = previous_write->name;
                if (test.starts_with(name + " ") || test.starts_with("Number(" + name + ") "))
                    block.initializer = std::exchange(previous_write, std::nullopt);
            }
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
            partial = true;
            statement(std::format("// 0x{:04X} : {}", offset, error.what()));
            stack = Expressions{expression_limit};
        }
    }
    close(end);
    consume_terminal_calls();
    write_terminal_calls();
}
}

std::string avm1(ByteView bytes, bool source, std::string_view class_name)
{
    Output output;
    bool partial = false;
    std::vector<InitStatement> init;
    try { render(bytes, source, output, 0, partial, {}, nullptr, false, 0, class_name.empty() ? nullptr : &init); }
    catch (const std::runtime_error& error)
    {
        partial = true;
        output.add(std::format("\n// Lecture interrompue : {}\n", error.what()));
    }
    const auto heading = !source ? "AVM1 · instructions\n\n" : partial ?
        "// ActionScript 1/2 · reconstruction partielle\n\n" : "// ActionScript 1/2\n\n";
    auto text = std::move(output).take();
    if (!partial && !init.empty())
    {
        try
        {
            auto type = reconstruct_class(class_name, text, init);
            if (!type.empty()) text = std::move(type);
        }
        catch (const std::runtime_error&) { /* Preserve the procedural form on output overflow. */ }
    }
    if (source && !partial) text = layout_script(std::move(text));
    return heading + text;
}
}
