#include "UiStyle.hpp"

#include <bcrypt.h>
#include <objbase.h>
#include <winhttp.h>
#include <algorithm>
#include <format>

#pragma comment(lib, "Bcrypt.lib")
#pragma comment(lib, "Winhttp.lib")

namespace studio
{
using namespace ui;
using namespace Windows::Data::Json;

namespace
{
constexpr std::size_t max_tool_size = 8 * 1024 * 1024;
using InternetHandle = std::unique_ptr<void, decltype(&WinHttpCloseHandle)>;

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

std::wstring sha256(const flash::Bytes& data)
{
    BCRYPT_ALG_HANDLE raw{};
    if (BCryptOpenAlgorithmProvider(&raw, BCRYPT_SHA256_ALGORITHM, nullptr, 0) < 0)
        throw std::runtime_error("Impossible de vérifier l’intégrité des outils ActionScript 3.");
    const auto close = [](void* handle) { BCryptCloseAlgorithmProvider(handle, 0); };
    const std::unique_ptr<void, decltype(close)> algorithm(raw, close);
    std::array<unsigned char, 32> digest{};
    if (BCryptHash(algorithm.get(), nullptr, 0, const_cast<PUCHAR>(data.data()), static_cast<ULONG>(data.size()),
        digest.data(), static_cast<ULONG>(digest.size())) < 0)
        throw std::runtime_error("Impossible de vérifier l’intégrité des outils ActionScript 3.");
    std::wstring hex;
    hex.reserve(64);
    for (const auto byte : digest)
        hex += std::format(L"{:02X}", byte);
    return hex;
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

flash::Bytes download(const Tool& tool)
{
    const auto fail = [&](DWORD code)
    {
        throw std::runtime_error(winrt::to_string(format_message(L"Téléchargement de {} impossible (code {}).", tool.name, code)));
    };
    URL_COMPONENTS parts{};
    parts.dwStructSize = sizeof(parts);
    parts.dwHostNameLength = parts.dwUrlPathLength = parts.dwExtraInfoLength = DWORD(-1);
    if (!WinHttpCrackUrl(tool.url.c_str(), static_cast<DWORD>(tool.url.size()), 0, &parts) ||
        parts.nScheme != INTERNET_SCHEME_HTTPS)
        throw std::runtime_error("Le manifeste des outils ActionScript 3 est invalide.");
    const std::wstring host(parts.lpszHostName, parts.dwHostNameLength);
    std::wstring path(parts.lpszUrlPath, parts.dwUrlPathLength);
    if (parts.dwExtraInfoLength)
        path.append(parts.lpszExtraInfo, parts.dwExtraInfoLength);

    InternetHandle session(WinHttpOpen(L"Flash Studio AS3 tools", WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY,
        WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0), WinHttpCloseHandle);
    if (!session || !WinHttpSetTimeouts(session.get(), 10'000, 10'000, 15'000, 15'000))
        fail(GetLastError());
    InternetHandle server(WinHttpConnect(session.get(), host.c_str(), parts.nPort, 0), WinHttpCloseHandle);
    if (!server)
        fail(GetLastError());
    InternetHandle request(WinHttpOpenRequest(server.get(), L"GET", path.c_str(), nullptr, WINHTTP_NO_REFERER,
        WINHTTP_DEFAULT_ACCEPT_TYPES, WINHTTP_FLAG_SECURE), WinHttpCloseHandle);
    DWORD policy = WINHTTP_OPTION_REDIRECT_POLICY_DISALLOW_HTTPS_TO_HTTP;
    if (!request || !WinHttpSetOption(request.get(), WINHTTP_OPTION_REDIRECT_POLICY, &policy, sizeof(policy)) ||
        !WinHttpSendRequest(request.get(), WINHTTP_NO_ADDITIONAL_HEADERS, 0, WINHTTP_NO_REQUEST_DATA, 0, 0, 0) ||
        !WinHttpReceiveResponse(request.get(), nullptr))
        fail(GetLastError());
    DWORD status = 0, length = sizeof(status);
    if (!WinHttpQueryHeaders(request.get(), WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
        WINHTTP_HEADER_NAME_BY_INDEX, &status, &length, WINHTTP_NO_HEADER_INDEX))
        fail(GetLastError());
    if (status != 200)
        fail(status);

    flash::Bytes data;
    std::array<std::uint8_t, 32768> buffer{};
    const auto deadline = GetTickCount64() + 60'000;
    while (true)
    {
        DWORD received = 0;
        if (GetTickCount64() > deadline)
            fail(ERROR_TIMEOUT);
        if (!WinHttpReadData(request.get(), buffer.data(), static_cast<DWORD>(buffer.size()), &received))
            fail(GetLastError());
        if (!received)
            break;
        if (received > max_tool_size - data.size())
            fail(ERROR_FILE_TOO_LARGE);
        data.insert(data.end(), buffer.begin(), buffer.begin() + received);
    }
    return data;
}

void install_tool(const std::filesystem::path& destination, const Tool& tool)
{
    const auto bytes = download(tool);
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
