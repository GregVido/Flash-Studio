#include "Download.hpp"
#include "UiStyle.hpp"
#include <bcrypt.h>
#include <winhttp.h>

#pragma comment(lib, "Bcrypt.lib")
#pragma comment(lib, "Winhttp.lib")

namespace studio::downloads
{
using namespace ui;
using InternetHandle = std::unique_ptr<void, decltype(&WinHttpCloseHandle)>;

std::wstring sha256(const flash::Bytes& data)
{
    BCRYPT_ALG_HANDLE raw{};
    if (BCryptOpenAlgorithmProvider(&raw, BCRYPT_SHA256_ALGORITHM, nullptr, 0) < 0)
        throw std::runtime_error("Vérification SHA-256 impossible.");
    const auto close = [](void* handle) { BCryptCloseAlgorithmProvider(handle, 0); };
    const std::unique_ptr<void, decltype(close)> algorithm(raw, close);
    std::array<unsigned char, 32> digest{};
    if (BCryptHash(algorithm.get(), nullptr, 0, const_cast<PUCHAR>(data.data()), static_cast<ULONG>(data.size()),
        digest.data(), static_cast<ULONG>(digest.size())) < 0)
        throw std::runtime_error("Vérification SHA-256 impossible.");
    std::wstring hex;
    hex.reserve(64);
    for (const auto byte : digest)
        hex += std::format(L"{:02X}", byte);
    return hex;
}

flash::Bytes download(const std::wstring& url, const std::wstring& name, std::size_t limit, const std::atomic_bool* cancelled)
{
    const auto fail = [&](DWORD code)
    {
        throw std::runtime_error(winrt::to_string(format_message(L"Téléchargement de {} impossible (code {}).", name, code)));
    };
    URL_COMPONENTS parts{};
    parts.dwStructSize = sizeof(parts);
    parts.dwHostNameLength = parts.dwUrlPathLength = parts.dwExtraInfoLength = DWORD(-1);
    if (!WinHttpCrackUrl(url.c_str(), static_cast<DWORD>(url.size()), 0, &parts) ||
        parts.nScheme != INTERNET_SCHEME_HTTPS)
        throw std::runtime_error("Adresse de téléchargement invalide.");
    const std::wstring host(parts.lpszHostName, parts.dwHostNameLength);
    std::wstring path(parts.lpszUrlPath, parts.dwUrlPathLength);
    if (parts.dwExtraInfoLength)
        path.append(parts.lpszExtraInfo, parts.dwExtraInfoLength);

    InternetHandle session(WinHttpOpen(L"FlashStudio", WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY,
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
    const auto deadline = GetTickCount64() + (cancelled ? 300'000 : 60'000);
    while (true)
    {
        if (cancelled && cancelled->load()) fail(ERROR_CANCELLED);
        DWORD received = 0;
        if (GetTickCount64() > deadline)
            fail(ERROR_TIMEOUT);
        if (!WinHttpReadData(request.get(), buffer.data(), static_cast<DWORD>(buffer.size()), &received))
            fail(GetLastError());
        if (!received)
            break;
        if (received > limit - data.size())
            fail(ERROR_FILE_TOO_LARGE);
        data.insert(data.end(), buffer.begin(), buffer.begin() + received);
    }
    return data;
}
}
