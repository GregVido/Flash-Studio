#include "UiStyle.hpp"
#include "Updates.hpp"
#include "Download.hpp"
#include <shlobj.h>
#include <shellapi.h>
#include <fstream>
#include <array>
#include <optional>
#include <string_view>

#ifndef FLASH_STUDIO_VERSION
#define FLASH_STUDIO_VERSION L"1.2.0"
#endif

namespace studio::updates
{
inline constexpr std::wstring_view current = FLASH_STUDIO_VERSION;
#ifdef _M_ARM64
inline constexpr std::wstring_view architecture = L"ARM64";
#else
inline constexpr std::wstring_view architecture = L"x64";
#endif

using Version = std::array<unsigned, 3>;
constexpr std::optional<Version> version(std::wstring_view input)
{
    if (input.starts_with(L'v') || input.starts_with(L'V')) input.remove_prefix(1);
    Version numbers{};
    for (unsigned i = 0; i != numbers.size(); ++i)
    {
        if (i && !input.empty() && input.front() == L'.') input.remove_prefix(1);
        else if (i) return {};
        const auto count = input.find_first_not_of(L"0123456789");
        const auto digits = input.substr(0, count);
        if (digits.empty() || digits.size() > 9 || (digits.size() > 1 && digits.front() == L'0')) return {};
        for (auto digit : digits) numbers[i] = numbers[i] * 10 + (digit - L'0');
        input.remove_prefix(digits.size());
    }
    if (!input.empty()) return {};
    return numbers;
}
static_assert(version(current).has_value());
static_assert(version(L"v1.10.0") > version(L"1.9.9"));
static_assert(!version(L"1.2") && !version(L"1.2.0-beta") && !version(L"1.2.3/.."));
}

namespace studio::updates
{
using namespace ui;
namespace
{
constexpr auto repository = L"https://github.com/GregVido/Flash-Studio/releases/";
constexpr auto latest_api = L"https://api.github.com/repos/GregVido/Flash-Studio/releases/latest";

struct Asset
{
    std::wstring name, url, hash;
    std::size_t size{};
};

struct Release
{
    std::wstring tag;
    std::array<Asset, 2> assets;
};

Release latest()
{
    const auto json = downloads::download(latest_api, L"GitHub", 2 * 1024 * 1024);
    const auto info = Windows::Data::Json::JsonObject::Parse(widen(
        {reinterpret_cast<const char*>(json.data()), json.size()}));
    Release result;
    result.tag = info.GetNamedString(L"tag_name");
    if (info.GetNamedBoolean(L"draft") || info.GetNamedBoolean(L"prerelease") || !version(result.tag))
        throw std::runtime_error("Invalid release");
    if (version(result.tag) <= version(current)) return result;

    const auto assets = info.GetNamedArray(L"assets");
    for (unsigned i = 0; i < result.assets.size(); ++i)
    {
        auto& asset = result.assets[i];
        asset.name = std::format(L"FlashStudio-Windows-{}{}", architecture, i ? L".zip" : L"-Setup.exe");
        asset.url = std::wstring(repository) + L"download/" + result.tag + L"/" + asset.name;
        for (unsigned j = 0; j < assets.Size(); ++j)
        {
            const auto item = assets.GetObjectAt(j);
            if (item.GetNamedString(L"name") != asset.name || item.GetNamedString(L"browser_download_url") != asset.url)
                continue;
            const auto size = item.GetNamedNumber(L"size");
            if (size < 1 || size > 256 * 1024 * 1024) break;
            auto hash = std::wstring(item.GetNamedString(L"digest", L""));
            if (hash.size() != 71 || !hash.starts_with(L"sha256:") ||
                hash.find_first_not_of(L"0123456789abcdefABCDEF", 7) != std::wstring::npos) break;
            asset.size = static_cast<std::size_t>(size);
            asset.hash = hash.substr(7);
            break;
        }
    }
    return result;
}

void verify(const Asset& asset, const flash::Bytes& data)
{
    if (!asset.size || asset.size != data.size() || _wcsicmp(downloads::sha256(data).c_str(), asset.hash.c_str()))
        throw std::runtime_error("Invalid package");
}

std::filesystem::path download_package(const Release& release, unsigned index, const std::atomic_bool& cancelled)
{
    const auto& asset = release.assets.at(index);
    if (!asset.size) throw std::runtime_error("Missing digest");
    PWSTR downloads{};
    check_hresult(SHGetKnownFolderPath(FOLDERID_Downloads, 0, nullptr, &downloads));
    const std::unique_ptr<wchar_t, decltype(&CoTaskMemFree)> storage(downloads, CoTaskMemFree);
    const auto parent = std::filesystem::path(downloads);
    const auto filename = release.tag + L"-" + asset.name;
    const auto path = parent / filename;
    if (std::filesystem::exists(path))
    {
        if (std::filesystem::file_size(path) != asset.size) throw std::runtime_error("File already exists");
        verify(asset, flash::read_file(path));
        return path;
    }
    const auto bytes = downloads::download(asset.url, asset.name, asset.size, &cancelled);
    verify(asset, bytes);
    if (cancelled.load()) return {};
    GUID id{};
    check_hresult(CoCreateGuid(&id));
    wchar_t name[40]{};
    if (!StringFromGUID2(id, name, 40)) throw std::runtime_error("Invalid file name");
    const auto temporary = parent / (std::wstring(name) + L".download");
    try
    {
        flash::write_file(temporary, bytes);
        // A named stream cannot be created via the atomic file rename in write_text.
        std::ofstream zone;
        zone.exceptions(std::ios::failbit | std::ios::badbit);
        zone.open(std::filesystem::path(temporary.wstring() + L":Zone.Identifier"), std::ios::binary);
        zone << "[ZoneTransfer]\r\nZoneId=3\r\n";
        zone.close();
        if (cancelled.load()) throw std::runtime_error("Cancelled");
        if (!MoveFileExW(temporary.c_str(), path.c_str(), MOVEFILE_WRITE_THROUGH))
            throw_last_error();
    }
    catch (...)
    {
        std::error_code ignored;
        std::filesystem::remove(temporary, ignored);
        throw;
    }
    return path;
}

// The settings dialog owns the actions. A closed dialog cancels work and
// must never trigger a launch when an outstanding request completes.
struct Panel
{
    Button action;
    ComboBox format;
    TextBlock status;
    std::atomic_bool cancelled{};
    Release release;
    std::filesystem::path package;

    fire_and_forget run(std::shared_ptr<Panel> lifetime)
    {
        if (lifetime->cancelled || !action.IsEnabled()) co_return;
        action.IsEnabled(false);
        format.IsEnabled(false);
        const apartment_context ui_thread;
        const auto index = static_cast<unsigned>(format.SelectedIndex());
        const auto check = release.tag.empty();
        const auto launch = !package.empty();
        status.Text(tr(check ? L"Recherche sur GitHub…" : launch ? L"Vérification…" : L"Téléchargement et vérification…"));
        bool failed = false;
        // Hold the verified file against writes and replacement until Windows opens it.
        winrt::handle package_lock;
        co_await resume_background();
        try
        {
            if (check) release = latest();
            else if (!launch) package = download_package(release, index, cancelled);
            else
            {
                const auto handle = CreateFileW(package.c_str(), GENERIC_READ, FILE_SHARE_READ,
                    nullptr, OPEN_EXISTING, FILE_FLAG_OPEN_REPARSE_POINT, nullptr);
                if (handle == INVALID_HANDLE_VALUE) throw_last_error();
                package_lock.attach(handle);
                BY_HANDLE_FILE_INFORMATION file_info{};
                if (!GetFileInformationByHandle(package_lock.get(), &file_info) ||
                    (file_info.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT)) throw std::runtime_error("Invalid file");
                const auto& asset = release.assets.at(index);
                if (std::filesystem::file_size(package) != asset.size) throw std::runtime_error("File changed");
                verify(asset, flash::read_file(package));
            }
        }
        catch (...) { failed = true; }
        co_await ui_thread;
        if (cancelled) co_return;
        if (failed)
        {
            status.Text(tr(check ? L"Vérification impossible. Consultez les versions sur GitHub." :
                L"Échec du téléchargement ou de la vérification. Aucun fichier lancé."));
            package.clear();
            release = {};
            format.Visibility(Visibility::Collapsed);
            action.Content(box_value(tr(L"Réessayer")));
        }
        else if (version(release.tag) <= version(current))
        {
            status.Text(tr(L"Flash Studio est à jour."));
            release = {};
        }
        else if (check)
        {
            status.Text(format_message(L"Version {} disponible. Enregistrez votre travail avant l’installation.", release.tag));
            format.Visibility(Visibility::Visible);
            format.IsEnabled(true);
            action.Content(box_value(tr(L"Télécharger")));
        }
        else if (!launch)
        {
            status.Text(format_message(L"SHA-256 vérifié. Fichier dans Téléchargements · {}", package.filename().wstring()));
            action.Content(box_value(tr(index ? L"Ouvrir le ZIP" : L"Lancer l’installation…")));
        }
        else
        {
            const auto code = reinterpret_cast<INT_PTR>(ShellExecuteW(nullptr, L"open", package.c_str(), nullptr,
                package.parent_path().c_str(), SW_SHOWNORMAL));
            if (code <= 32) status.Text(tr(L"Ouverture annulée ou impossible. Le fichier se trouve dans Téléchargements."));
        }
        action.IsEnabled(true);
    }
};
}

void add_settings(const StackPanel& preferences, const ContentDialog& dialog)
{
    auto state = std::make_shared<Panel>();
    preferences.Children().Append(divider());
    auto group = StackPanel();
    group.Spacing(8);
    group.Children().Append(label(std::format(L"Flash Studio {} · {}", current, architecture), 14, primary, true));
    CheckBox automatic;
    automatic.Content(box_value(tr(L"Vérifier au démarrage")));
    std::error_code error;
    automatic.IsChecked(std::filesystem::is_regular_file(settings_path(L"check-updates"), error));
    group.Children().Append(automatic);
    state->status = label(tr(L"Versions stables publiées sur GitHub."), 12, secondary);
    state->status.TextWrapping(TextWrapping::Wrap);
    state->status.TextTrimming(TextTrimming::None);
    group.Children().Append(state->status);
    state->format.Items().Append(box_value(tr(L"Installateur Windows")));
    state->format.Items().Append(box_value(tr(L"Archive ZIP portable")));
    state->format.SelectedIndex(0);
    state->format.HorizontalAlignment(HorizontalAlignment::Stretch);
    state->format.Visibility(Visibility::Collapsed);
    group.Children().Append(state->format);
    state->action.Content(box_value(tr(L"Rechercher des mises à jour")));
    state->action.HorizontalAlignment(HorizontalAlignment::Stretch);
    group.Children().Append(state->action);
    HyperlinkButton notes;
    notes.Content(box_value(tr(L"Notes de version")));
    notes.NavigateUri(Windows::Foundation::Uri(repository));
    notes.Padding(pad(0));
    group.Children().Append(notes);
    preferences.Children().Append(group);

    automatic.Click([state](const auto& sender, auto&&)
    {
        const auto check = sender.template as<CheckBox>();
        const bool enabled = check.IsChecked().Value();
        try
        {
            const auto path = settings_path(L"check-updates");
            if (enabled)
            {
                std::filesystem::create_directories(path.parent_path());
                flash::write_text(path, "1");
            }
            else std::filesystem::remove(path);
        }
        catch (...)
        {
            check.IsChecked(!enabled);
            state->status.Text(tr(L"Impossible d’enregistrer ce réglage."));
        }
    });
    state->action.Click([weak = std::weak_ptr(state)](auto&&, auto&&)
    {
        if (auto controls = weak.lock()) controls->run(controls);
    });
    dialog.Closed([state](auto&&, auto&&) { state->cancelled = true; });
}

fire_and_forget check_on_launch(Button notice)
{
    const apartment_context ui_thread;
    co_await resume_background();
    try
    {
        if (!std::filesystem::is_regular_file(settings_path(L"check-updates"))) co_return;
        const auto update = latest();
        if (version(update.tag) <= version(current)) co_return;
        co_await ui_thread;
        notice.Content(box_value(format_message(L"Mise à jour {}", update.tag)));
        notice.Visibility(Visibility::Visible);
    }
    catch (...) {} // Manual checks show errors. Startup stays offline-friendly.
}
}
