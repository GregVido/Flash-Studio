#include "WebExport.hpp"
#include "Abc.hpp"
#include "ActionScript.hpp"
#include "Binary.hpp"

#include <format>
#include <set>

namespace flash::web
{
namespace
{
bool is_static(const AbcMember& member) { return member.declaration.find(" static ") != std::string::npos; }
bool is_private(const AbcMember& member) { return member.declaration.starts_with("private "); }

std::string method_key(const AbcMember& member)
{
    if (member.name.starts_with("get ") || member.name.starts_with("set "))
        return member.name.substr(0, 3) + ':' + member.name.substr(4);
    return member.name;
}

std::string function_expression(WebFunction function)
{
    return "(clip" + function.parameters + ") => {\n" + function.body + "}";
}

void find_references(const AbcModule& abc, std::set<std::string>& references)
{
    for (const auto& value : abc.strings())
    {
        const auto address = std::string_view(value).substr(0, value.find_first_of("?#"));
        if (address.size() < 5 || address.size() > 512 || address.find_first_of("\r\n\t<>\"|") != std::string_view::npos)
            continue;
        const auto extension = address.substr(address.size() - 4);
        if (extension[0] == '.' && (extension[1] == 's' || extension[1] == 'S') &&
            (extension[2] == 'w' || extension[2] == 'W') && (extension[3] == 'f' || extension[3] == 'F') &&
            references.size() < 1024)
            references.insert(value.substr(0, 1024));
    }
}

struct ClassInput
{
    std::size_t abc{};
    const AbcClass* type{};
};
using Classes = std::map<std::string, ClassInput, std::less<>>;

WebScope class_scope(const AbcClass& type, const Classes& classes, const std::set<std::string, std::less<>>& names)
{
    WebScope scope;
    scope.owner = type.qualified;
    scope.package = type.package;
    scope.types = names;
    std::set<const AbcClass*> examined;
    for (auto owner = &type; owner && examined.emplace(owner).second;)
    {
        for (const auto& member : owner->members)
        {
            if (member.declaration.empty() || member.name == owner->name || (owner != &type && is_private(member)))
                continue;
            const auto accessor = member.name.starts_with("get ") || member.name.starts_with("set ");
            const auto name = accessor ? member.name.substr(4) : member.name;
            if (is_static(member))
            {
                if (owner == &type) scope.statics.insert(name);
            }
            else if (member.method && !accessor)
                scope.methods.insert(name);
            else
                scope.fields.insert(name);
        }
        const auto base = classes.find(owner->base);
        if (owner->base == "flash.utils.ByteArray")
        {
            scope.fields.insert({"length", "position", "bytesAvailable", "endian", "objectEncoding"});
            scope.methods.insert({"clear", "readBoolean", "readByte", "readUnsignedByte", "readShort", "readUnsignedShort",
                "readInt", "readUnsignedInt", "readFloat", "readDouble", "readUTF", "readUTFBytes", "readMultiByte",
                "readBytes", "writeBoolean", "writeByte", "writeShort", "writeInt", "writeUnsignedInt", "writeFloat",
                "writeDouble", "writeUTF", "writeUTFBytes", "writeMultiByte", "writeBytes", "readObject", "writeObject",
                "compress", "uncompress", "deflate", "inflate"});
        }
        if (owner->base == "flash.events.Event")
            scope.fields.insert({"type", "bubbles", "cancelable", "target", "currentTarget"});
        if (owner->base == "flash.display.Bitmap")
            scope.fields.insert({"bitmapData", "pixelSnapping", "smoothing"});
        if (owner->base == "Error" || owner->base == "TypeError" || owner->base == "RangeError" ||
            owner->base == "ReferenceError" || owner->base == "ArgumentError")
        {
            scope.fields.insert({"name", "message", "errorID"});
            scope.methods.insert("getStackTrace");
        }
        owner = base == classes.end() ? nullptr : base->second.type;
    }
    return scope;
}

WebClass compile_class(const AbcModule& abc, const AbcClass& type, WebScope scope,
    ExportReport& report, std::set<unsigned>& translated, WasmProgram* wasm)
{
    WebClass output;
    scope.wasm = wasm;
    if (wasm && type.base.starts_with("flash."))
        wasm->platform_types.insert(type.base.substr(type.base.find_last_of('.') + 1));
    output.base = type.base;
    output.sealed = type.sealed;
    output.interfaces = type.interfaces;
    for (auto& name : output.interfaces)
    {
        const auto qualified = type.package + '.' + name;
        if (!type.package.empty() && name.find('.') == std::string::npos && scope.types.contains(qualified))
            name = qualified;
    }
    const auto build_method = [&](const AbcMember& member, std::string_view display, bool constructor, bool static_method)
    {
        WebMethod method;
        method.private_access = is_private(member);
        scope.constructor = constructor;
        scope.static_method = static_method;
        try
        {
            // An interface declaration has no executable method body.
            if (!abc.methods().at(*member.method).code_size)
                return method;
            std::set<unsigned> nested_methods;
            WebFunction function;
            try { function = compile_as3(abc.decompile(*member.method, true, &nested_methods), scope); }
            catch (const std::runtime_error& structured)
            {
                try
                {
                    auto lowered = scope;
                    lowered.lowered_flow = true;
                    nested_methods.clear();
                    function = compile_as3(abc.lower_control_flow(*member.method, &nested_methods), lowered);
                }
                catch (const std::runtime_error& fallback)
                {
                    throw std::runtime_error(std::format("{} Conversion du graphe : {}", structured.what(), fallback.what()));
                }
            }
            if (wasm && !constructor && wasm->functions.size() < 16384)
                if (auto native = compile_numeric_method(function))
                {
                    method.wasm = static_cast<unsigned>(wasm->functions.size());
                    method.wasm_math = native->math;
                    wasm->functions.push_back(std::move(*native));
                }
            method.function = function_expression(std::move(function));
            translated.insert(*member.method);
            translated.merge(nested_methods);
        }
        catch (const std::exception& error)
        {
            method.diagnostic = std::format("{}.{} : {}", type.qualified, display, error.what());
            omission(report, method.diagnostic);
        }
        return method;
    };
    for (const auto& member : type.members)
    {
        if (!member.declaration.empty() && member.name != type.name)
        {
            const auto trait = (is_static(member) ? "static:" : "") + method_key(member);
            if (!member.metadata.empty()) output.metadata.emplace(trait, member.metadata);
            if (!is_private(member) && !member.declaration.starts_with("public ") && !type.interface_type)
                output.nonpublic.insert(trait);
        }
        if (member.method)
        {
            if (member.declaration.empty())
                output.initialize = build_method(member, "initialiseur statique", false, true);
            else if (member.name == type.name)
                output.constructor = build_method(member, "constructeur", true, false);
            else
            {
                auto key = method_key(member);
                (is_static(member) ? output.statics : output.methods).emplace(key, build_method(member, key, false, is_static(member)));
            }
            continue;
        }
        const auto colon = member.declaration.find(':');
        if (colon == std::string::npos)
            continue;
        const auto suffix = std::string_view(member.declaration).substr(colon + 1);
        WebSlot slot{std::string(suffix.substr(0, suffix.find_first_of(" ;"))), {}, is_private(member)};
        slot.constant = std::string_view(member.declaration).substr(0, colon).find(" const ") != std::string_view::npos;
        if (const auto equal = suffix.find(" = "); equal != std::string_view::npos)
        {
            try
            {
                scope.static_method = is_static(member);
                scope.constructor = false;
                slot.value = function_expression(compile_as3("function value():* { return " + std::string(suffix.substr(equal + 3)) + "; }", scope));
            }
            catch (const std::exception& error)
            {
                omission(report, std::format("{}.{} : valeur initiale à porter. {}", type.qualified, member.name, error.what()));
            }
        }
        (is_static(member) ? output.static_slots : output.slots).emplace(member.name, std::move(slot));
    }
    optimize_loops(output, wasm);
    return output;
}
}

WebProgram movie_scripts(const Movie& movie, ExportReport& report, std::set<std::string>* references, WasmProgram* wasm,
    const std::function<void(unsigned)>& progress)
{
    WebProgram result;
    std::map<std::size_t, AbcModule> modules;
    Classes classes;
    unsigned frame = 1;
    for (std::size_t tag = 0; tag < movie.tags().size(); ++tag)
    {
        const auto code = movie.tags()[tag].code;
        try
        {
            if (code == 72 || code == 82)
            {
                auto& abc = modules.try_emplace(tag, abc_bytecode(movie, tag)).first->second;
                if (references)
                    find_references(abc, *references);
                // Class references and literal getDefinitionByName arguments live
                // in the ABC string pool. Check all modules, including loaded SWFs.
                if (!result.uses_media_devices)
                    for (std::string_view name : abc.strings())
                    {
                        if (name.starts_with("flash.media::")) name.remove_prefix(13);
                        else if (name.starts_with("flash.media.")) name.remove_prefix(12);
                        if (name == "Camera" || name == "Microphone" || name == "AudioDeviceManager")
                        {
                            result.uses_media_devices = true;
                            break;
                        }
                    }
                for (const auto& type : abc.classes())
                    if (!classes.emplace(type.qualified, ClassInput{tag, &type}).second)
                        omission(report, std::format("ABC {} : classe {} définie plusieurs fois.", tag, type.qualified));
            }
            else if (code == 1 && !movie.tags()[tag].parent)
                ++frame;
            else if (code == 59)
            {
                Reader initialize(movie.data(tag));
                const auto sprite = initialize.u16();
                auto body = frame_action(initialize.take(initialize.remaining()), wasm);
                if (!body.empty())
                {
                    if (movie.tags()[tag].parent)
                        result.clips[sprite].legacy_initializer += body;
                    else
                        result.legacy_initializers.emplace_back(frame, std::move(body));
                }
            }
        }
        catch (const std::exception& error) { omission(report, std::format("Script du tag {} : {}", tag, error.what())); }
    }

    std::set<std::string, std::less<>> names;
    std::map<std::size_t, std::set<unsigned>> translated;
    for (const auto& [name, value] : classes)
        names.insert(name);
    unsigned notified = 0;
    std::size_t done = 0;
    for (const auto& [name, value] : classes)
    {
        const auto& type = *value.type;
        result.classes.emplace(name, compile_class(modules.at(value.abc), type, class_scope(type, classes, names),
            report, translated[value.abc], wasm));
        if (progress)
        {
            const auto percent = static_cast<unsigned>(++done * 100 / classes.size());
            if (percent > notified) progress(notified = percent);
        }
    }
    for (const auto& [tag, abc] : modules)
    {
        const auto& compiled = translated[tag];
        const auto bodies = std::ranges::count_if(abc.methods(), [&](const AbcMethod& method)
        {
            return method.code_size && !abc.declares_classes(method.id);
        });
        if (compiled.size() < static_cast<std::size_t>(bodies))
            omission(report, std::format("ABC {} : {} corps ActionScript 3 convertis sur {}.", tag, compiled.size(), bodies));
    }

    if (movie.document_class())
        result.clips[0].type = *movie.document_class();
    for (const auto& tag : movie.tags())
        if ((tag.code == 39 || tag.code == 14 || tag.code == 7 || tag.code == 34 || tag.code == 87 ||
            tag.category == Category::fonts || tag.category == Category::images) &&
            tag.character_id && result.classes.contains(tag.name))
            result.clips[*tag.character_id].type = tag.name;
    return result;
}
}
