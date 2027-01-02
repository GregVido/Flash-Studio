#pragma once

#include "Swf.hpp"
#include "WebWasm.hpp"
#include "Abc.hpp"

#include <map>
#include <set>
#include <functional>

namespace flash::web
{
std::string json_string(std::string_view value);
void omission(ExportReport& report, std::string message);
std::string frame_action(ByteView input, WasmProgram* wasm = nullptr);

struct ScriptAsset
{
    std::string legacy_initializer;
    std::string type;
};

struct WebSlot
{
    std::string type, value;
    bool private_access{};
    bool constant{};
};

struct WebMethod
{
    std::string function, diagnostic;
    bool private_access{};
    std::optional<unsigned> wasm;
    unsigned wasm_math{};
};

struct WebClass
{
    std::string base;
    bool sealed{};
    std::vector<std::string> interfaces;
    WebMethod constructor, initialize;
    std::map<std::string, WebMethod> methods, statics;
    std::map<std::string, WebSlot> slots, static_slots;
    std::map<std::string, std::vector<AbcMetadata>> metadata;
    std::set<std::string> nonpublic;
};

struct WebProgram
{
    std::map<unsigned, ScriptAsset> clips;
    std::map<std::string, WebClass, std::less<>> classes;
    std::vector<std::pair<unsigned, std::string>> legacy_initializers;
    bool uses_media_devices{};
};

struct WebFunction
{
    std::string parameters, body;
};

struct WebScope
{
    WasmProgram* wasm{};
    std::set<std::string, std::less<>> fields, methods, statics, types;
    std::string owner, package;
    bool constructor{}, static_method{}, lowered_flow{};
};

WebFunction compile_as3(std::string_view source, const WebScope& scope);
std::optional<WasmFunction> compile_numeric_method(const WebFunction& function);
void optimize_loops(WebClass& definition, WasmProgram* wasm);
struct FontAsset
{
    Asset file;
    std::string name, style;
};
std::optional<FontAsset> web_font(const Movie& movie, std::size_t index);
Asset web_static_text(const Movie& movie, std::size_t index, std::map<unsigned, FontPreview>& fonts, std::string& layout);
struct FontMetrics
{
    std::vector<wchar_t> codes;
    std::vector<int> advances;
    int ascent{}, descent{}, leading{};
};
FontMetrics font_metrics(const Movie& movie, unsigned id);
std::string text_field_json(const Movie& movie, std::size_t index);
WebProgram movie_scripts(const Movie& movie, ExportReport& report, std::set<std::string>* references,
    WasmProgram* wasm = nullptr, const std::function<void(unsigned)>& progress = {});
std::string export_timeline(const Movie& movie, const std::filesystem::path& destination, ExportReport& report,
    std::vector<std::string>& actions, const std::map<unsigned, ScriptAsset>& scripts,
    const std::function<std::string(const Asset&)>& share_visual = {},
    const std::function<void(unsigned)>& progress = {}, WasmProgram* wasm = nullptr);
}
