#include "UiStyle.hpp"

#include "Download.hpp"
#include <objbase.h>
#include <algorithm>
#include <format>

namespace studio
{
using namespace ui;
using namespace Windows::Data::Json;

namespace
{
constexpr std::size_t max_tool_size = 8 * 1024 * 1024;
using downloads::sha256;

struct Tool
{
    std::wstring name, url, sha256;
};

std::vector<Tool> tool_manifest(const std::filesystem::path& folder)
{
    const auto bytes = flash::read_file(folder / L"tools" / L"as3-tools.json");
    const auto list = JsonArray::Parse(widen(std::string_view(reinterpret_cast<const char*>(bytes.data()), bytes.size())));
    constexpr std::array<std::wstring_view, 3> names{L"asc.jar", L"builtin.abc", L"playerglobal.swc"};
    std::vector<Tool> result;
    for (unsigned i = 0; i < list.Size(); ++i)
    {
        const auto item = list.GetObjectAt(i);
        Tool tool{std::wstring(item.GetNamedString(L"name")), std::wstring(item.GetNamedString(L"url")),
            std::wstring(item.GetNamedString(L"sha256"))};
        if (std::ranges::find(names, tool.name) == names.end() || tool.sha256.size() != 64 ||
            std::ranges::find(result, tool.name, &Tool::name) != result.end())
            throw std::runtime_error("Le manifeste des outils ActionScript 3 est invalide.");
        result.push_back(std::move(tool));
    }
    if (result.size() != names.size())
        throw std::runtime_error("Le manifeste des outils ActionScript 3 est incomplet.");
    return result;
}

bool verified(const std::filesystem::path& path, const Tool& tool)
{
    std::error_code error;
    const auto size = std::filesystem::file_size(path, error);
    if (error || !size || size > max_tool_size)
        return false;
    try { return sha256(flash::read_file(path)) == tool.sha256; }
    catch (const std::runtime_error&) { return false; }
}

void install_tool(const std::filesystem::path& destination, const Tool& tool)
{
    const auto bytes = downloads::download(tool.url, tool.name, max_tool_size);
    if (sha256(bytes) != tool.sha256)
        throw std::runtime_error(winrt::to_string(format_message(L"Somme SHA-256 incorrecte pour {}.", tool.name)));
    GUID id{};
    wchar_t name[40]{};
    if (FAILED(CoCreateGuid(&id)) || !StringFromGUID2(id, name, 40))
        throw std::runtime_error("Impossible de préparer le dossier des outils ActionScript 3.");
    struct Staging
    {
        std::filesystem::path path;
        ~Staging() { std::error_code ignored; std::filesystem::remove(path, ignored); }
    } staging{destination.parent_path() / (std::wstring(name) + L".download")};
    flash::write_file(staging.path, bytes);
    if (!MoveFileExW(staging.path.c_str(), destination.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH))
        throw std::runtime_error(winrt::to_string(format_message(L"Impossible d’installer {} (code {}).", tool.name, GetLastError())));
}
}

std::filesystem::path Workspace::find_class_compiler(bool install)
{
    std::array<wchar_t, 32768> path{};
    const auto used = GetModuleFileNameW(nullptr, path.data(), static_cast<DWORD>(path.size()));
    if (!used || used >= path.size())
        throw std::runtime_error("Le dossier de Flash Studio est introuvable.");
    const auto folder = std::filesystem::path(path.data()).parent_path();
    for (const auto& directory : {folder / L"tools" / L"as3", folder})
    {
        std::error_code error;
        if (std::filesystem::is_regular_file(directory / L"asc.jar", error) &&
            (std::filesystem::is_regular_file(directory / L"playerglobal.swc", error) ||
                std::filesystem::is_regular_file(directory / L"builtin.abc", error)))
            return directory / L"asc.jar";
    }
    const auto cache = settings_path(L"tools/as3");
    if (!install && !std::filesystem::is_directory(cache))
        return {};
    for (const auto& tool : tool_manifest(folder))
    {
        const auto destination = cache / tool.name;
        if (verified(destination, tool))
            continue;
        if (!install)
            return {};
        std::filesystem::create_directories(cache);
        install_tool(destination, tool);
    }
    return cache / L"asc.jar";
}
}
