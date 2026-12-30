#include "UiStyle.hpp"
#include <winrt/Microsoft.UI.Xaml.Automation.h>
#undef GetCurrentTime // Windows.h macro conflicts with Storyboard.GetCurrentTime
#include <winrt/Microsoft.UI.Xaml.Media.Animation.h>
#include <winrt/Windows.UI.ViewManagement.h>

namespace studio
{
using namespace ui;
using namespace Microsoft::UI::Xaml::Media::Animation;

void ui::reveal(const FrameworkElement& target)
{
    if (!Windows::UI::ViewManagement::UISettings().AnimationsEnabled()) return;
    Storyboard board;
    DoubleAnimation fade;
    fade.From(0.35);
    fade.To(1.0);
    fade.Duration(DurationHelper::FromTimeSpan(std::chrono::milliseconds(190)));
    Storyboard::SetTarget(fade, target);
    Storyboard::SetTargetProperty(fade, L"Opacity");
    board.Children().Append(fade);
    TranslateTransform shift;
    target.RenderTransform(shift);
    DoubleAnimation rise;
    rise.From(9.0);
    rise.To(0.0);
    rise.Duration(DurationHelper::FromTimeSpan(std::chrono::milliseconds(230)));
    CubicEase ease;
    ease.EasingMode(EasingMode::EaseOut);
    rise.EasingFunction(ease);
    Storyboard::SetTarget(rise, shift);
    Storyboard::SetTargetProperty(rise, L"Y");
    board.Children().Append(rise);
    board.FillBehavior(FillBehavior::Stop);
    board.Begin();
}

namespace
{
Button launch_tile(wchar_t icon, const wchar_t* name, const wchar_t* shortcut, unsigned tint)
{
    Button button;
    button.HorizontalAlignment(HorizontalAlignment::Stretch);
    button.HorizontalContentAlignment(HorizontalAlignment::Stretch);
    button.Background(brush(panel));
    button.BorderBrush(brush(stroke));
    button.Padding(pad(18, 16, 18, 16));
    button.CornerRadius({14,14,14,14});
    StackPanel content;
    content.Spacing(14);
    Grid top;
    auto symbol = glyph(icon, 23, tint);
    symbol.HorizontalAlignment(HorizontalAlignment::Left);
    top.Children().Append(symbol);
    auto keys = label(shortcut, 12, secondary);
    keys.HorizontalAlignment(HorizontalAlignment::Right);
    top.Children().Append(keys);
    content.Children().Append(top);
    content.Children().Append(label(name, 16, primary, true));
    button.Content(content);
    Automation::AutomationProperties::SetName(button, name);
    button.PointerEntered([tint](const auto& sender, auto&&) { sender.template as<Button>().BorderBrush(brush(tint)); });
    button.PointerExited([](const auto& sender, auto&&) { sender.template as<Button>().BorderBrush(brush(stroke)); });
    return button;
}
}

void Workspace::build_home()
{
    ScrollViewer scroll;
    scroll.HorizontalContentAlignment(HorizontalAlignment::Stretch);
    scroll.VerticalContentAlignment(VerticalAlignment::Center);
    StackPanel home;
    scroll.MaxWidth(844);
    home.HorizontalAlignment(HorizontalAlignment::Stretch);
    home.Spacing(18);
    home.Padding(pad(24,22,24,28));
    Grid masthead;
    column(masthead, 1, GridUnitType::Star);
    column(masthead, 1, GridUnitType::Auto);
    StackPanel heading;
    heading.Spacing(5);
    heading.VerticalAlignment(VerticalAlignment::Center);
    heading.Children().Append(label(tr(L"ACCUEIL"), 12, accent, true));
    heading.Children().Append(label(L"SWF Nova", 42, primary, true));
    auto hint = label(tr(L"Glissez un fichier SWF ou un dossier dans cette fenêtre"), 15, secondary);
    hint.TextWrapping(TextWrapping::Wrap);
    heading.Children().Append(hint);
    place(masthead, heading, 0);
    auto emblem = Image();
    Media::Imaging::BitmapImage bitmap;
    load_logo(bitmap);
    emblem.Source(bitmap);
    emblem.Width(90);
    emblem.Height(90);
    place(masthead, emblem, 0, 1);
    home.Children().Append(masthead);

    Grid actions;
    actions.ColumnSpacing(12);
    actions.RowSpacing(10);
    for (int i = 0; i != 3; ++i) { column(actions, 1, GridUnitType::Star); row(actions); }
    auto blank = launch_tile(L'\uE710', tr(L"Créer un SWF"), L"Ctrl + N", accent);
    auto open = launch_tile(L'\uE838', tr(L"Ouvrir un SWF"), L"Ctrl + O", 0xFF8F47);
    auto folder = launch_tile(L'\uE8B7', tr(L"Ouvrir un dossier"), tr(L"Ctrl + Maj + O"), 0xFFCA8D);
    blank.Click([this](auto&&, auto&&) { new_movie(); });
    open.Click([this](auto&&, auto&&) { open_dialog(); });
    folder.Click([this](auto&&, auto&&) { open_folder_dialog(); });
    place(actions, blank, 0);
    place(actions, open, 0, 1);
    place(actions, folder, 0, 2);
    actions.SizeChanged([](const auto& sender, const SizeChangedEventArgs& args)
    {
        const auto narrow = args.NewSize().Width < 590;
        int i = 0;
        for (auto child : sender.template as<Grid>().Children())
        {
            const auto item = child.template as<FrameworkElement>();
            Grid::SetRow(item, narrow ? i : 0);
            Grid::SetColumn(item, narrow ? 0 : i);
            Grid::SetColumnSpan(item, narrow ? 3 : 1);
            ++i;
        }
    });
    home.Children().Append(actions);
    auto title = label(tr(L"Fichiers récents"), 19, primary, true);
    Grid recents;
    title.VerticalAlignment(VerticalAlignment::Center);
    recents.Children().Append(title);
    Button tour;
    tour.Background(brush(panel));
    tour.BorderBrush(brush(stroke));
    tour.Content(icon_label(L'\uE8B2', tr(L"Visite guidée"), accent));
    Automation::AutomationProperties::SetName(tour, tr(L"Visite guidée"));
    tour.HorizontalAlignment(HorizontalAlignment::Right);
    tour.CornerRadius({8,8,8,8});
    tour.Click([this](auto&&, auto&&) { show_guide(); });
    recents.Children().Append(tour);
    home.Children().Append(recents);
    recent_rows_ = StackPanel();
    recent_rows_.Spacing(5);
    home.Children().Append(recent_rows_);
    populate_home();
    scroll.Content(home);
    Grid landing;
    add_home_galaxy(empty_, landing);
    landing.Children().Append(scroll);
    empty_.Child(landing);
    home.Loaded([](const auto& sender, auto&&) { reveal(sender.template as<FrameworkElement>()); });
}
}
