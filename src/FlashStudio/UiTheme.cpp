#include "UiStyle.hpp"
#include "Updates.hpp"

#include <winrt/Microsoft.Web.WebView2.Core.h>
#include <winrt/Windows.Data.Json.h>
#include <winrt/Windows.UI.ViewManagement.h>
#include <map>

namespace studio::ui
{
namespace
{
bool light = false;
thread_local std::map<unsigned, SolidColorBrush> brushes;
}

bool light_theme() { return light; }
ElementTheme element_theme() { return light ? ElementTheme::Light : ElementTheme::Dark; }

Windows::UI::Color color(unsigned rgb)
{
    if (light)
    {
        switch (rgb)
        {
        case base: rgb = 0xF7F5F3; break;
        case panel: rgb = 0xFFFEFC; break;
        case surface: rgb = 0xF2EEEB; break;
        case stroke: rgb = 0xDED6CF; break;
        case primary: rgb = 0x251E1A; break;
        case secondary: rgb = 0x685C55; break;
        case accent: rgb = 0xB34208; break;
        case danger: rgb = 0xAB273D; break;
        case selected_surface: rgb = 0xFFE4CE; break;
        case on_accent: rgb = 0xFFFFFF; break;
        case 0xFFB767: rgb = 0x93400C; break;
        case 0x79CEBF: rgb = 0x08776A; break;
        case 0x9CBBFF: rgb = 0x325DAC; break;
        case 0xE2A3DD: rgb = 0x934287; break;
        case 0xB9CC82: rgb = 0x606F23; break;
        case 0xFFCA8D: rgb = 0x854A15; break;
        case 0xFF8F47: rgb = 0xB2410B; break;
        case 0x292629: rgb = 0xF1EAE3; break;
        case 0x99501fu: rgb = 0xFFD3AA; break;
        }
    }
    return {255, static_cast<std::uint8_t>(rgb >> 16), static_cast<std::uint8_t>(rgb >> 8),
        static_cast<std::uint8_t>(rgb)};
}

SolidColorBrush brush(unsigned rgb)
{
    if (const auto found = brushes.find(rgb); found != brushes.end())
        return found->second;
    return brushes.emplace(rgb, SolidColorBrush(color(rgb))).first->second;
}

void set_light_theme(bool value)
{
    light = value;
    for (const auto& [rgb, paint] : brushes)
        paint.Color(color(rgb));
}

void initialize_theme()
{
    try
    {
        const auto file = settings_path(L"theme.txt");
        std::error_code error;
        if (std::filesystem::file_size(file, error) == 5)
        {
            const auto bytes = flash::read_file(file);
            set_light_theme(std::string_view(reinterpret_cast<const char*>(bytes.data()), bytes.size()) == "light");
        }
    }
    catch (const std::exception&) {}

    // Native controls and the editors use the same live accent brushes.
    // Leave Windows high contrast resources in control when enabled.
    if (Windows::UI::ViewManagement::AccessibilitySettings().HighContrast()) return;
    auto resources = Application::Current().Resources();
    for (auto key : {L"AccentFillColorDefaultBrush", L"AccentTextFillColorPrimaryBrush",
        L"AccentTextFillColorSecondaryBrush", L"AccentTextFillColorTertiaryBrush",
        L"SystemControlHighlightAccentBrush", L"TextControlBorderBrushFocused",
        L"ListViewItemSelectionIndicatorBrush", L"ListViewItemSelectionIndicatorPointerOverBrush",
        L"ListViewItemSelectionIndicatorPressedBrush", L"ComboBoxItemPillFillBrush",
        L"TreeViewItemSelectionIndicatorForeground", L"TreeViewItemSelectionIndicatorForegroundPointerOver",
        L"TreeViewItemSelectionIndicatorForegroundPressed", L"GridViewItemSelectedBorderBrush",
        L"GridViewItemCheckBoxSelectedBrush", L"CheckBoxCheckBackgroundFillChecked",
        L"CheckBoxCheckBackgroundStrokeChecked", L"ToggleSwitchFillOn", L"ToggleSwitchStrokeOn",
        L"RadioButtonOuterEllipseCheckedStroke", L"RadioButtonOuterEllipseCheckedFill",
        L"ProgressBarForeground", L"ProgressRingForegroundThemeBrush", L"SliderThumbBackground",
        L"SliderTrackValueFill", L"AccentButtonBackground", L"ToggleButtonBackgroundChecked"})
        resources.Insert(box_value(hstring(key)), brush(accent));
    for (auto key : {L"AccentFillColorSecondaryBrush", L"AccentFillColorTertiaryBrush",
        L"AccentButtonBackgroundPointerOver", L"AccentButtonBackgroundPressed",
        L"ToggleButtonBackgroundCheckedPointerOver", L"ToggleButtonBackgroundCheckedPressed",
        L"CheckBoxCheckBackgroundFillCheckedPointerOver", L"CheckBoxCheckBackgroundStrokeCheckedPointerOver",
        L"ToggleSwitchFillOnPointerOver", L"ToggleSwitchStrokeOnPointerOver"})
        resources.Insert(box_value(hstring(key)), brush(0xFFB767));
    for (auto key : {L"TextOnAccentFillColorPrimaryBrush", L"TextOnAccentFillColorSecondaryBrush",
        L"AccentButtonForeground", L"AccentButtonForegroundPointerOver", L"AccentButtonForegroundPressed",
        L"ToggleButtonForegroundChecked", L"ToggleButtonForegroundCheckedPointerOver",
        L"ToggleButtonForegroundCheckedPressed",
        L"CheckBoxCheckGlyphForegroundChecked", L"CheckBoxCheckGlyphForegroundCheckedPointerOver"})
        resources.Insert(box_value(hstring(key)), brush(on_accent));
}
}

namespace studio
{
using namespace ui;

void Workspace::apply_theme()
{
    root_.RequestedTheme(element_theme());
    for (const auto& pane : panel_windows_)
        if (pane) pane.Content().as<FrameworkElement>().RequestedTheme(element_theme());
    const auto caption = window_.AppWindow().TitleBar();
    caption.ButtonForegroundColor(color(primary));
    caption.ButtonInactiveForegroundColor(color(secondary));
    caption.ButtonHoverForegroundColor(color(primary));
    caption.ButtonHoverBackgroundColor(color(surface));
    if (source_web_)
        source_web_.DefaultBackgroundColor(color(base));
    if (source_ready_)
    {
        Windows::Data::Json::JsonObject message;
        message.Insert(L"action", Windows::Data::Json::JsonValue::CreateStringValue(L"theme"));
        message.Insert(L"value", Windows::Data::Json::JsonValue::CreateStringValue(light_theme() ? L"light" : L"dark"));
        try { source_web_.CoreWebView2().PostWebMessageAsJson(message.Stringify()); }
        catch (const hresult_error&) {}
    }
    sync_shape_theme();
}

fire_and_forget Workspace::show_settings()
{
    const auto lifetime = shared_from_this();
    ContentDialog dialog;
    dialog.XamlRoot(root_.XamlRoot());
    dialog.RequestedTheme(element_theme());
    dialog.Title(box_value(tr(L"Paramètres")));
    dialog.CloseButtonText(tr(L"Fermer"));
    dialog.SecondaryButtonText(tr(L"À propos"));
    if (!source_session_ && !busy_) dialog.PrimaryButtonText(tr(L"Visite guidée"));

    StackPanel preferences;
    preferences.Width(315);
    preferences.Spacing(18);
    ComboBox theme;
    theme.Header(box_value(tr(L"Apparence")));
    theme.HorizontalAlignment(HorizontalAlignment::Stretch);
    theme.Items().Append(box_value(tr(L"Sombre")));
    theme.Items().Append(box_value(tr(L"Clair")));
    theme.SelectedIndex(light_theme() ? 1 : 0);
    preferences.Children().Append(theme);

    StackPanel language_panel;
    language_panel.Spacing(8);
    ComboBox locale;
    locale.Header(box_value(tr(L"Langue de l’application")));
    locale.HorizontalAlignment(HorizontalAlignment::Stretch);
    locale.Items().Append(box_value(L"Français"));
    locale.Items().Append(box_value(L"English"));
    locale.SelectedIndex(language() == Language::french ? 0 : 1);
    language_panel.Children().Append(locale);
    auto note = label(L"", 12, secondary);
    note.TextWrapping(TextWrapping::Wrap);
    note.Visibility(Visibility::Collapsed);
    language_panel.Children().Append(note);
    preferences.Children().Append(language_panel);
    Button clear_choices;
    clear_choices.Content(box_value(tr(L"Effacer les choix d’ouverture mémorisés")));
    clear_choices.Click([](const auto& sender, auto&&)
    {
        auto button = sender.template as<Button>();
        try
        {
            Workspace::reset_ownership();
            button.IsEnabled(false);
            button.Content(box_value(tr(L"Choix effacés pour les prochaines ouvertures")));
        }
        catch (...) { button.Content(box_value(tr(L"Échec de la réinitialisation"))); }
    });
    preferences.Children().Append(clear_choices);
    updates::add_settings(preferences, dialog);
    ScrollViewer settings_scroll;
    settings_scroll.MaxHeight(510);
    settings_scroll.VerticalScrollBarVisibility(ScrollBarVisibility::Auto);
    settings_scroll.Content(preferences);
    dialog.Content(settings_scroll);

    const auto theme_changed = theme.SelectionChanged(auto_revoke, [this, dialog, theme, note](auto&&, auto&&)
    {
        try
        {
            const auto file = settings_path(L"theme.txt");
            std::filesystem::create_directories(file.parent_path());
            const auto next = theme.SelectedIndex() == 1;
            flash::write_text(file, next ? "light" : "dark");
            set_light_theme(next);
            apply_theme();
            dialog.RequestedTheme(element_theme());
        }
        catch (const std::exception&)
        {
            note.Text(tr(L"Impossible d’enregistrer l’apparence."));
            note.Visibility(Visibility::Visible);
        }
    });
    const auto language_changed = locale.SelectionChanged(auto_revoke, [locale, note](auto&&, auto&&)
    {
        try
        {
            const auto next = locale.SelectedIndex() == 0 ? Language::french : Language::english;
            save_language(next);
            note.Text(tr(L"Langue enregistrée. Redémarrez SWF Nova pour l’appliquer."));
            note.Visibility(next == language() ? Visibility::Collapsed : Visibility::Visible);
        }
        catch (const std::exception&)
        {
            note.Text(tr(L"Impossible d’enregistrer la langue de l’application."));
            note.Visibility(Visibility::Visible);
        }
    });
    try
    {
        const auto result = co_await dialog.ShowAsync();
        if (!closed_ && result == ContentDialogResult::Secondary) show_about();
        if (!closed_ && result == ContentDialogResult::Primary) show_guide();
    }
    catch (const hresult_error& error) { if (!closed_) status(error.message(), true); }
}
}
