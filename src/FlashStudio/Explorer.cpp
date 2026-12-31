#include "Workspace.hpp"
#include "FrameTimeline.hpp"
#include "../FlashCore/Avm1Editing.hpp"
#include "UiStyle.hpp"
#include "../FlashCore/ClassEditing.hpp"

#include <winrt/Microsoft.UI.Xaml.Automation.h>
#include <winrt/Microsoft.UI.Xaml.Markup.h>
#include <winrt/Microsoft.UI.Dispatching.h>
#include <winrt/Microsoft.UI.Input.h>
#include <algorithm>
#include <charconv>
#include <cmath>
#include <deque>
#include <format>
#include <fstream>
#include <map>
#include <tuple>
#include <unordered_map>

namespace studio
{
using namespace ui;
using namespace winrt::Microsoft::UI::Xaml::Controls::Primitives;
using namespace winrt::Microsoft::UI::Xaml::Media::Imaging;
using winrt::Windows::Foundation::IInspectable;
using namespace winrt::Windows::Storage::Streams;

namespace
{
constexpr unsigned code_accent = 0xFFB767;
constexpr unsigned image_accent = 0xFF8F47;
constexpr unsigned art_surface = 0x292629;

bool has_thumbnail(const flash::Tag& tag)
{
    return tag.category == flash::Category::shapes || tag.category == flash::Category::images ||
        tag.category == flash::Category::sprites || tag.category == flash::Category::buttons || tag.code == 11 || tag.code == 33;
}

wchar_t resource_icon(flash::Category category)
{
    switch (category)
    {
    case flash::Category::images: return L'\uEB9F';
    case flash::Category::sounds: return L'\uE8D6';
    case flash::Category::sprites: return L'\uE819';
    case flash::Category::buttons: return L'\uE8B0';
    case flash::Category::text: case flash::Category::fonts: return L'\uE8D2';
    case flash::Category::shapes: return L'\uE81E';
    default: return L'\uE7C3';
    }
}

std::wstring package_title(std::wstring_view package)
{
    return package.empty() ? tr(L"Package par défaut") : std::wstring(package);
}

std::wstring avm1_script_name(const flash::Movie& movie, std::size_t index)
{
    if (const auto name = flash::avm1_class_name(movie, index); !name.empty())
        return widen(name);
    return widen(flash::tag_name(movie.tags()[index].code)) + std::format(L" #{}", index);
}

std::wstring resource_script_name(const flash::Movie& movie, const flash::ResourceScript& script)
{
    if (const auto* name = std::get_if<std::string>(&script))
        return widen(*name);
    return avm1_script_name(movie, std::get<std::size_t>(script));
}

TreeViewNode navigation_node(wchar_t icon, std::wstring_view title, unsigned tint)
{
    TreeViewNode node;
    auto visual = icon_label(icon, title, tint);
    Automation::AutomationProperties::SetName(visual, hstring(title));
    ToolTipService::SetToolTip(visual, box_value(hstring(title)));
    node.Content(visual);
    return node;
}
}

struct Workspace::GalleryThumbnails
{
    using Display = std::function<void(const ImageSource&)>;
    struct Job { std::size_t index; int slot; Display display; std::function<bool()> current; };
    struct Cached { ImageSource source; std::size_t size; };
    std::weak_ptr<const flash::Movie> movie;
    std::unordered_map<std::size_t, Cached> cache;
    std::deque<std::size_t> order;
    std::vector<Job> pending;
    std::size_t cache_size{};
    winrt::Microsoft::UI::Dispatching::DispatcherQueueTimer timer{nullptr};
    std::chrono::steady_clock::time_point resume_at{};
    unsigned active{};
};

void Workspace::build_modes(const Grid& workspace)
{
    StackPanel tabs;
    tabs.Padding(pad(6, 12, 6, 12));
    tabs.Spacing(7);
    tabs.Background(brush(base));
    const wchar_t* names[]{tr(L"Ressources"), tr(L"Scène"), L"Scripts", tr(L"Tags SWF")};
    static constexpr wchar_t icons[]{L'\uECA5', L'\uE7F4', L'\uE943', L'\uE8A9'};
    for (std::size_t i = 0; i < mode_tabs_.size(); ++i)
    {
        auto& tab = mode_tabs_[i];
        tab.HorizontalAlignment(HorizontalAlignment::Stretch);
        tab.MinHeight(66);
        for (auto key : {L"ToggleButtonBackgroundChecked", L"ToggleButtonBackgroundCheckedPointerOver",
            L"ToggleButtonBackgroundCheckedPressed"})
            tab.Resources().Insert(box_value(hstring(key)), brush(selected_surface));
        tab.Resources().Insert(box_value(L"ToggleButtonBorderBrushChecked"), brush(accent));
        tab.Padding(pad(2, 8, 2, 8));
        tab.CornerRadius({11, 11, 11, 11});
        StackPanel item;
        item.Spacing(6);
        item.Children().Append(glyph(icons[i], 20, primary));
        item.Children().Append(label(names[i], 11, primary, true));
        tab.Content(item);
        Automation::AutomationProperties::SetName(tab, names[i]);
        ToolTipService::SetToolTip(tab, box_value(hstring(std::format(L"{}   Ctrl+{}", names[i], i+1))));
        tab.IsEnabled(false);
        tab.Click([this, i](auto&&, auto&&)
        {
            if (mode_ == static_cast<Mode>(i))
                mode_tabs_[i].IsChecked(true);
            else
                switch_mode(static_cast<Mode>(i));
        });
        tabs.Children().Append(tab);
    }
    tabs.Children().Append(divider());
    const bool fr = language() == Language::french;
    Button layout;
    layout.HorizontalAlignment(HorizontalAlignment::Stretch);
    layout.Content(glyph(L'\uE8A1', 17, secondary));
    const auto layout_hint = fr ? L"Disposition des panneaux" : L"Panel layout";
    Automation::AutomationProperties::SetName(layout, layout_hint);
    ToolTipService::SetToolTip(layout, box_value(hstring(layout_hint)));
    MenuFlyout menu;
    menu.Opening([this](const IInspectable& sender, auto&&) { panel_menu(sender.as<MenuFlyout>()); });
    layout.Flyout(menu);
    tabs.Children().Append(layout);
    for (bool reset : {false, true})
    {
        Button action;
        action.HorizontalAlignment(HorizontalAlignment::Stretch);
        action.CornerRadius({8,8,8,8});
        action.Content(glyph(reset ? L'\uE777' : L'\uE700', 16, secondary));
        const auto title = reset ? (fr ? L"Réinitialiser les panneaux" : L"Reset panels") :
            (fr ? L"Afficher ou masquer la barre latérale   Ctrl+B" : L"Toggle sidebar   Ctrl+B");
        ToolTipService::SetToolTip(action, box_value(hstring(title)));
        Automation::AutomationProperties::SetName(action, title);
        action.Click([this, reset](auto&&, auto&&)
        {
            if (!reset) return toggle_sidebar();
            dock_panels();
            reversed_panels_ = {};
            panel_sizes_ = {};
            sidebar_hidden_ = false;
            size_panels();
            remember_panels();
        });
        tabs.Children().Append(action);
    }
    ScrollViewer rail;
    rail.VerticalScrollBarVisibility(ScrollBarVisibility::Hidden);
    rail.Content(tabs);
    rail.HorizontalContentAlignment(HorizontalAlignment::Stretch);
    place(workspace, rail, 0);
}

void Workspace::build_script_browser(const Grid& sidebar)
{
    script_navigation_ = Grid();
    script_navigation_.RowSpacing(9);
    row(script_navigation_);
    row(script_navigation_);
    row(script_navigation_);
    row(script_navigation_);
    row(script_navigation_);
    row(script_navigation_, 1, GridUnitType::Star);
    script_search_ = TextBox();
    script_search_.PlaceholderText(tr(L"Rechercher une classe…"));
    script_search_.MaxLength(256);
    Automation::AutomationProperties::SetName(script_search_, tr(L"Rechercher une classe"));
    script_search_.TextChanged([this](auto&&, auto&&) { if (!refreshing_ && scripts_indexed_) refresh_scripts(); });
    place(script_navigation_, script_search_, 0);
    script_status_ = label(L"", 12, secondary);
    script_status_.Margin(pad(4, 0, 4, 0));
    place(script_navigation_, script_status_, 1);
    document_class_ = Button();
    document_class_.HorizontalAlignment(HorizontalAlignment::Stretch);
    document_class_.Content(icon_label(L'\uE8A5', tr(L"Classe du document")));
    document_class_.Visibility(Visibility::Collapsed);
    document_class_.Click([this](auto&&, auto&&)
    {
        if (movie_ && movie_->document_class())
            open_script_target({{}, {}, widen(*movie_->document_class()), {}, {}, View::source});
    });
    place(script_navigation_, document_class_, 2);
    source_create_ = Button();
    source_create_.HorizontalAlignment(HorizontalAlignment::Stretch);
    source_create_.Content(icon_label(L'\uE710', tr(L"Nouvelle classe…")));
    source_create_.Click([this](auto&&, auto&&) { create_class(); });
    place(script_navigation_, source_create_, 3);
    link_class_ = Button();
    link_class_.HorizontalAlignment(HorizontalAlignment::Stretch);
    link_class_.Content(icon_label(L'\uE71B', tr(L"Lier une ressource…")));
    link_class_.Visibility(Visibility::Collapsed);
    link_class_.Click([this](auto&&, auto&&) { link_selected_class(); });
    editing_controls_.push_back(link_class_);
    place(script_navigation_, link_class_, 4);
    scripts_ = TreeView();
    scripts_.SelectionMode(TreeViewSelectionMode::Single);
    scripts_.ItemTemplate(Markup::XamlReader::Load(LR"(
        <DataTemplate xmlns="http://schemas.microsoft.com/winfx/2006/xaml/presentation">
            <ContentPresenter Content="{Binding Content}" HorizontalAlignment="Stretch" />
        </DataTemplate>)").as<DataTemplate>());
    Automation::AutomationProperties::SetName(scripts_, tr(L"Packages et classes ActionScript"));
    scripts_.Expanding([this](auto&&, const TreeViewExpandingEventArgs& args)
    {
        const auto node = args.Node();
        if (node.HasUnrealizedChildren())
        {
            const auto group = unbox_value<std::int64_t>(node.Content().as<FrameworkElement>().Tag());
            fill_package(node, static_cast<std::size_t>(group));
        }
    });
    scripts_.ItemInvoked([this](auto&&, const TreeViewItemInvokedEventArgs& args)
    {
        const auto node = args.InvokedItem().try_as<TreeViewNode>();
        if (node && (node.HasChildren() || node.HasUnrealizedChildren()))
        {
            node.IsExpanded(!node.IsExpanded());
            return;
        }
        const auto visual = (node ? node.Content() : args.InvokedItem()).try_as<FrameworkElement>();
        if (visual && visual.Tag())
        {
            const auto index = unbox_value_or<std::uint64_t>(visual.Tag(), UINT64_MAX);
            if (index < script_entries_.size())
                select_script(static_cast<std::size_t>(index));
        }
    });
    place(script_navigation_, scripts_, 5);
    place(sidebar, script_navigation_, 1);
}

void Workspace::build_outline(const Grid& preview)
{
    column(preview, 1, GridUnitType::Star);
    outline_column_ = column(preview, 0);
    outline_ = Grid();
    outline_.Background(brush(surface));
    outline_.Margin(pad(0, 12, 12, 12));
    outline_.CornerRadius({7, 7, 7, 7});
    row(outline_);
    row(outline_);
    row(outline_, 1, GridUnitType::Star);
    auto heading = horizontal(8);
    heading.Margin(pad(11, 12, 7, 8));
    heading.Children().Append(glyph(L'\uE8A9', 13, code_accent));
    outline_count_ = label(tr(L"Membres"), 13, primary, true);
    heading.Children().Append(outline_count_);
    place(outline_, heading, 0);
    place(outline_, divider(), 1);
    members_ = ListView();
    members_.SelectionMode(ListViewSelectionMode::Single);
    members_.Padding(pad(4));
    Automation::AutomationProperties::SetName(members_, tr(L"Membres de la classe"));
    members_.SelectionChanged([this](auto&&, auto&&)
    {
        if (refreshing_ || !selected_script_ || !abc_)
            return;
        const auto type = script_entries_[*selected_script_].type;
        if (!type)
            return;
        const auto& list = abc_->classes()[*type].members;
        const auto index = members_.SelectedIndex();
        if (index < 0 || static_cast<std::size_t>(index) >= list.size())
            return;
        abc_method_ = list[index].method;
        update_abc_visibility();
        if (view_ == View::source)
            jump_to_member();
        else if (view_ == View::instructions)
            show_selection();
    });
    place(outline_, members_, 2);
    place(preview, outline_, 0, 1);
}

void Workspace::build_gallery()
{
    gallery_ = Grid();
    gallery_.Background(brush(panel));
    gallery_.CornerRadius({12,12,12,12});
    gallery_.Padding(pad(17, 16, 17, 9));
    gallery_.RowSpacing(11);
    row(gallery_);
    row(gallery_);
    row(gallery_, 1, GridUnitType::Star);

    Grid title;
    column(title, 1, GridUnitType::Star);
    StackPanel titles;
    titles.Spacing(3);
    gallery_title_ = label(tr(L"Ressources"), 22, primary, true);
    gallery_count_ = label(L"", 12, secondary);
    titles.Children().Append(gallery_title_);
    titles.Children().Append(gallery_count_);
    place(title, titles, 0);
    column(title, 1, GridUnitType::Auto);
    build_creation_menu();
    place(title, create_, 0, 1);
    gallery_back_ = Button();
    gallery_back_.Content(glyph(L'\uE72B', 16));
    gallery_back_.VerticalAlignment(VerticalAlignment::Center);
    Automation::AutomationProperties::SetName(gallery_back_, tr(L"Retour à la galerie"));
    ToolTipService::SetToolTip(gallery_back_, box_value(tr(L"Retour à la galerie")));
    gallery_back_.Click([this](auto&&, auto&&)
    {
        const UpdatingSelection updating(refreshing_);
        tiles_.SelectedIndex(-1);
        select_tag({});
        const auto weak = weak_from_this();
        root_.DispatcherQueue().TryEnqueue([weak]
        {
            if (const auto owner = weak.lock(); owner && owner->mode_ == Mode::resources &&
                !owner->selected_ && owner->gallery_scroll_)
                owner->gallery_scroll_.ChangeView({}, owner->gallery_offset_, {}, true);
        });
    });
    place(gallery_, title, 0);

    gallery_search_ = TextBox();
    gallery_search_.PlaceholderText(tr(L"Nom, type ou identifiant de ressource…"));
    gallery_search_.MaxLength(256);
    gallery_search_.TextChanged([this](auto&&, auto&&) { if (!refreshing_) refresh_gallery(); });
    Automation::AutomationProperties::SetName(gallery_search_, tr(L"Rechercher une ressource"));
    place(gallery_, gallery_search_, 1);

    tiles_ = GridView();
    tiles_.SelectionMode(ListViewSelectionMode::Single);
    tiles_.ItemsPanel(Markup::XamlReader::Load(LR"XAML(
<ItemsPanelTemplate xmlns="http://schemas.microsoft.com/winfx/2006/xaml/presentation">
  <ItemsWrapGrid Orientation="Horizontal" CacheLength="1"/>
</ItemsPanelTemplate>)XAML").as<ItemsPanelTemplate>());
    tiles_.ItemTemplate(Markup::XamlReader::Load(LR"XAML(
<DataTemplate xmlns="http://schemas.microsoft.com/winfx/2006/xaml/presentation">
  <Grid Width="154" Height="128" BorderThickness="1" CornerRadius="8">
    <Grid.RowDefinitions><RowDefinition Height="96"/><RowDefinition Height="*"/></Grid.RowDefinitions>
    <Grid CornerRadius="7,7,0,0">
      <FontIcon FontSize="26"/>
      <Image Stretch="Uniform" Margin="8" IsHitTestVisible="False"/>
    </Grid>
    <TextBlock Grid.Row="1" Margin="9,0" VerticalAlignment="Center" FontSize="12"
               FontWeight="SemiBold" TextTrimming="CharacterEllipsis"/>
  </Grid>
</DataTemplate>)XAML").as<DataTemplate>());
    tiles_.ItemContainerStyle(Markup::XamlReader::Load(LR"XAML(
<Style xmlns="http://schemas.microsoft.com/winfx/2006/xaml/presentation" TargetType="GridViewItem">
  <Setter Property="Margin" Value="0,0,9,9"/>
  <Setter Property="Padding" Value="0"/>
</Style>)XAML").as<Style>());
    using ItemPhase = Windows::Foundation::TypedEventHandler<ListViewBase, ContainerContentChangingEventArgs>;
    const ItemPhase paint = [weak = weak_from_this()](auto&&, const auto& args)
    {
        if (const auto owner = weak.lock(); owner && !owner->closed_)
            owner->paint_gallery_card(args);
    };
    tiles_.ContainerContentChanging([paint](auto&& sender, const auto& args)
    {
        if (!args.InRecycleQueue() && !args.ItemContainer().ContentTemplateRoot())
            args.RegisterUpdateCallback(paint);
        else
            paint(sender, args);
    });
    tiles_.SelectionChanged([this](auto&&, auto&&)
    {
        if (refreshing_ || mode_ != Mode::resources)
            return;
        const auto tile = tiles_.SelectedItem();
        if (!tile)
            return;
        gallery_offset_ = gallery_scroll_ ? gallery_scroll_.VerticalOffset() : 0;
        const auto index = static_cast<std::size_t>(unbox_value<std::uint64_t>(tile));
        const auto code = movie_->tags()[index].code;
        select_tag(index, code == 39 || flash::is_button_tag(code) ? View::frame : View::details);
    });
    Automation::AutomationProperties::SetName(tiles_, tr(L"Galerie des ressources"));
    watch_list_scroll(tiles_, true);
    place(gallery_, tiles_, 2);
}

void Workspace::remember_panels() const
{
    try
    {
        const auto path = settings_path(L"panels.txt");
        std::filesystem::create_directories(path.parent_path());
        std::ofstream file(path);
        for (auto width : panel_sizes_) file << width << ' ';
        for (auto reversed : reversed_panels_) file << reversed << ' ';
    }
    catch (const std::exception&) {}
}

void Workspace::toggle_sidebar()
{
    if (panel_windows_[0]) return dock_panel(0);
    sidebar_hidden_ = !sidebar_hidden_;
    size_panels();
}

void Workspace::panel_menu(const MenuFlyout& menu)
{
    const bool fr = language() == Language::french;
    const auto items = menu.Items();
    items.Clear();
    const auto command = [&](std::wstring title, wchar_t icon, auto callback)
    {
        MenuFlyoutItem item;
        item.Text(title);
        FontIcon symbol;
        symbol.Glyph(hstring(std::wstring(1, icon)));
        item.Icon(symbol);
        item.Click([this, callback](auto&&, auto&&)
        {
            // Let the flyout finish closing before moving focus to another XamlRoot.
            root_.DispatcherQueue().TryEnqueue([weak = weak_from_this(), callback]
            {
                if (auto owner = weak.lock(); owner && !owner->closed_) callback(*owner);
            });
        });
        items.Append(item);
    };
    const wchar_t* names[] = {tr(L"Bibliothèque"), tr(L"Tags SWF"), tr(L"Membres"), L"Timeline"};
    for (unsigned i = 0; i < panel_windows_.size(); ++i)
    {
        if (i == 1 && listing_.Visibility() != Visibility::Visible) continue;
        if (i == 2 && outline_.Visibility() != Visibility::Visible) continue;
        if (i == 3 && (frame_bar_.Visibility() != Visibility::Visible || inspector_.Visibility() != Visibility::Visible)) continue;
        if (items.Size()) items.Append(MenuFlyoutSeparator());
        const auto prefix = std::wstring(names[i]) + L"   ·   ";
        const bool right = i == 2 ? !reversed_panels_[i] : reversed_panels_[i];
        const auto side = right ? (fr ? L"Ancrer à gauche" : L"Dock left") : (fr ? L"Ancrer à droite" : L"Dock right");
        const auto edge = right ? (fr ? L"Ancrer en bas" : L"Dock bottom") : (fr ? L"Ancrer en haut" : L"Dock top");
        command(prefix + (i == 3 ? edge : side),
            i == 3 ? (right ? L'\uE74B' : L'\uE74A') : (right ? L'\uE72B' : L'\uE72A'), [i](Workspace& owner)
            {
                owner.dock_panel(i);
                if (i == 0) owner.sidebar_hidden_ = false;
                owner.reversed_panels_[i] = !owner.reversed_panels_[i];
                owner.size_panels();
                owner.remember_panels();
            });
        if (panel_windows_[i])
            command(prefix + (fr ? L"Rattacher" : L"Dock"), L'\uE8A1', [i](Workspace& owner) { owner.dock_panel(i); });
        else
            command(prefix + (fr ? L"Détacher" : L"Undock"), L'\uE8A7', [i](Workspace& owner) { owner.float_panel(i); });
    }
}

void Workspace::float_panel(unsigned index)
{
    if (!movie_ || panel_windows_[index] || closed_) return;
    const FrameworkElement panels[] = {library_panel_, listing_, outline_, frame_bar_};
    const auto& pane = panels[index];
    if (index && pane.Visibility() != Visibility::Visible) return;
    const auto parent = index == 3 ? inspector_ : index == 2 ? preview_grid_ : mode_content_;
    unsigned at{};
    if (!parent.Children().IndexOf(pane, at)) return;
    const wchar_t* titles[] = {tr(L"Bibliothèque"), tr(L"Tags SWF"), tr(L"Membres"), L"Timeline"};
    Window window;
    window.Title(std::wstring(L"SWF Nova · ") + titles[index]);
    set_window_icon(window);
    const auto scale = root_.XamlRoot().RasterizationScale();
    window.AppWindow().Resize({int(std::max(index == 3 ? 680. : 340., pane.ActualWidth() + 28) * scale),
        int((index == 3 ? 350. : std::clamp(root_.ActualHeight() * .8, 320., 820.)) * scale)});
    Grid host;
    host.RequestedTheme(element_theme());
    host.Background(brush(base));
    host.Padding(pad(7));
    window.Content(host);
    panel_windows_[index] = window;
    parent.Children().RemoveAt(at);
    try
    {
        host.Children().Append(pane);
        if (index == 3)
            host.SizeChanged([weak = weak_from_this()](auto&&, const SizeChangedEventArgs& e)
            {
                if (auto owner = weak.lock(); owner && !owner->closed_ && owner->panel_windows_[3])
                    owner->frame_timeline_->floating_height(e.NewSize().Height);
            });
        if (!index) sidebar_hidden_ = false;
        window.Closed([weak = weak_from_this(), index](auto&&, auto&&)
        {
            if (auto owner = weak.lock()) owner->dock_panel(index, false);
        });
        size_panels();
        window.Activate();
    }
    catch (const hresult_error& error)
    {
        dock_panel(index);
        status(error.message(), true);
    }
}

void Workspace::dock_panel(unsigned index, bool close)
{
    const auto window = std::exchange(panel_windows_[index], nullptr);
    if (!window) return;
    const FrameworkElement panels[] = {library_panel_, listing_, outline_, frame_bar_};
    const auto& pane = panels[index];
    if (auto host = pane.Parent().try_as<Grid>()) host.Children().Clear();
    if (!closed_)
    {
        (index == 3 ? inspector_ : index == 2 ? preview_grid_ : mode_content_).Children().Append(pane);
        if (index == 3) frame_timeline_->floating_height(0);
        size_panels();
    }
    if (close) try { window.Close(); } catch (const hresult_error&) {}
}

void Workspace::dock_panels()
{
    for (unsigned i = 0; i < panel_windows_.size(); ++i) dock_panel(i);
}

void Workspace::size_panels()
{
    if (!outline_handle_ || closed_) return;
    const auto columns = mode_content_.ColumnDefinitions();
    const auto width = std::max(480., mode_content_.ActualWidth());
    const auto actual = [&](unsigned i, double fallback, double min, double max)
    {
        return std::clamp(panel_sizes_[i] > 0 ? panel_sizes_[i] : fallback, min, std::max(min, max));
    };
    const bool library = !sidebar_hidden_ && !panel_windows_[0];
    const bool tags = mode_ == Mode::tags && !panel_windows_[1];
    const bool members = outline_.Visibility() == Visibility::Visible && !panel_windows_[2];
    const auto side = library ? actual(0, root_.ActualWidth() < 1100 ? 176 : 222, 155, width * .42) : 0.;
    const auto space = width - side - 14;
    const int library_col = reversed_panels_[0] ? 2 : 0;
    const int start = library_col == 0 ? 1 : 0;
    const int tags_col = start + int(reversed_panels_[1]);
    const int view_col = start + int(!reversed_panels_[1]);
    const auto divider = [](const Border& bar, bool visible, bool right, int col)
    {
        bar.Visibility(visible ? Visibility::Visible : Visibility::Collapsed);
        Grid::SetColumn(bar, col);
        bar.HorizontalAlignment(right ? HorizontalAlignment::Left : HorizontalAlignment::Right);
        bar.Margin(right ? pad(-7, 0, 0, 0) : pad(0, 0, -7, 0));
    };
    library_panel_.Visibility(sidebar_hidden_ ? Visibility::Collapsed : Visibility::Visible);
    Grid::SetColumn(library_panel_, library_col);
    Grid::SetColumn(listing_, tags_col);
    Grid::SetColumn(inspector_, tags ? view_col : start);
    Grid::SetColumnSpan(inspector_, tags ? 1 : 2);
    Grid::SetColumn(gallery_, start);
    Grid::SetColumnSpan(gallery_, 2);
    columns.GetAt(library_col).Width({side, GridUnitType::Pixel});
    columns.GetAt(view_col).Width({1, GridUnitType::Star});
    const auto middle = columns.GetAt(tags_col);
    if (tags && panel_sizes_[1] > 0)
        middle.Width({actual(1, 320, 185, space - 310), GridUnitType::Pixel});
    else middle.Width({.65, GridUnitType::Star});
    divider(library_handle_, library, reversed_panels_[0], library_col);
    divider(tags_handle_, tags, reversed_panels_[1], tags_col);

    const int member_col = reversed_panels_[2] ? 0 : 1;
    if (Grid::GetColumn(outline_) != member_col)
    {
        for (const auto& child : preview_grid_.Children())
            Grid::SetColumn(child.as<FrameworkElement>(), 1 - member_col);
        Grid::SetColumn(outline_, member_col);
        outline_column_ = preview_grid_.ColumnDefinitions().GetAt(member_col);
        preview_grid_.ColumnDefinitions().GetAt(1 - member_col).Width({1, GridUnitType::Star});
    }
    Grid::SetColumn(outline_handle_, member_col);
    outline_handle_.HorizontalAlignment(member_col ? HorizontalAlignment::Left : HorizontalAlignment::Right);
    outline_handle_.Visibility(members ? Visibility::Visible : Visibility::Collapsed);
    const auto outline = actual(2, root_.ActualWidth() < 990 ? 173 : 233, 148, space - 295);
    outline_column_.Width({members ? outline : 0., GridUnitType::Pixel});
    const int frame_row = reversed_panels_[3] ? 4 : 5;
    frame_timeline_->dock_top(reversed_panels_[3]);
    if (Grid::GetRow(frame_bar_) != frame_row)
    {
        Grid::SetRow(frame_bar_, frame_row);
        Grid::SetRow(preview_grid_, 9 - frame_row);
        const auto rows = inspector_.RowDefinitions();
        rows.GetAt(frame_row).Height({1, GridUnitType::Auto});
        rows.GetAt(9 - frame_row).Height({1, GridUnitType::Star});
    }
}
void Workspace::build_panel_handles(const Grid& preview)
{
    preview_grid_ = preview;
    try
    {
        std::ifstream file(settings_path(L"panels.txt"));
        for (auto& width : panel_sizes_)
            if (!(file >> width) || !std::isfinite(width)) width = 0;
        for (auto& reversed : reversed_panels_)
            if (!(file >> reversed)) reversed = false;
    }
    catch (const std::exception&) {}
    const auto create = [&](unsigned index)
    {
        Border handle;
        handle.Width(index == 2 ? 9 : 7);
        handle.HorizontalAlignment(index == 2 ? HorizontalAlignment::Left : HorizontalAlignment::Right);
        handle.Margin(index == 2 ? pad(0, 0, 0, 0) : pad(0, 0, -7, 0));
        handle.Background(brush(base));
        Border line;
        line.CornerRadius({2,2,2,2});
        line.Width(3);
        line.Height(46);
        line.Background(brush(stroke));
        handle.Child(line);
        const bool fr = language() == Language::french;
        const auto hint = fr ? L"Glisser pour redimensionner · Double-clic pour réinitialiser" :
            L"Drag to resize · Double-click to reset";
        ToolTipService::SetToolTip(handle, box_value(hstring(hint)));
        Automation::AutomationProperties::SetName(handle, hint);
        struct Drag { std::optional<unsigned> id; double x{}, width{}; };
        auto drag = std::make_shared<Drag>();
        handle.PointerEntered([line](auto&&, auto&&) { line.Background(brush(accent)); });
        handle.PointerExited([line, drag](auto&&, auto&&) { if (!drag->id) line.Background(brush(stroke)); });
        handle.PointerPressed([this, index, drag](const IInspectable& sender, const Input::PointerRoutedEventArgs& e)
        {
            const auto point = e.GetCurrentPoint(root_);
            if (!point.Properties().IsLeftButtonPressed() || !sender.as<Border>().CapturePointer(e.Pointer())) return;
            drag->id = e.Pointer().PointerId();
            drag->x = point.Position().X;
            drag->width = index == 2 ? outline_column_.ActualWidth() :
                index == 0 ? library_panel_.ActualWidth() : listing_.ActualWidth();
            e.Handled(true);
        });
        handle.PointerMoved([this, index, drag](auto&&, const Input::PointerRoutedEventArgs& e)
        {
            SetCursor(LoadCursorW(nullptr, IDC_SIZEWE));
            if (drag->id != e.Pointer().PointerId()) return;
            const auto dx = e.GetCurrentPoint(root_).Position().X - drag->x;
            if (std::abs(dx) < 1) return;
            const bool right = index == 2 ? !reversed_panels_[index] : reversed_panels_[index];
            panel_sizes_[index] = std::max(1., drag->width + (right ? -dx : dx));
            size_panels();
            e.Handled(true);
        });
        handle.PointerCaptureLost([this, line, drag](auto&&, auto&&)
        {
            drag->id.reset();
            line.Background(brush(stroke));
            remember_panels();
        });
        handle.DoubleTapped([this, index](auto&&, auto&&)
        {
            panel_sizes_[index] = 0;
            size_panels();
            remember_panels();
        });
        place(index == 2 ? preview : mode_content_, handle, 0, index == 0 ? 0 : 1);
        return handle;
    };
    library_handle_ = create(0);
    tags_handle_ = create(1);
    outline_handle_ = create(2);
    outline_.Margin(pad(9,12,12,12));
    mode_content_.SizeChanged([this](auto&&, auto&&) { size_panels(); });
    size_panels();
}

void Workspace::update_layout()
{
    if (!outline_ || !gallery_ || !listing_)
        return;
    const bool script_mode = mode_ == Mode::scripts;
    const bool gallery_mode = mode_ == Mode::resources;
    const bool stage_mode = mode_ == Mode::stage;
    const bool class_open = script_mode && selected_script_ && script_entries_[*selected_script_].type;
    const auto outline_checked = toggle_outline_.IsChecked();
    const bool outline_open = class_open && outline_checked && outline_checked.Value();
    const bool gallery_selection = gallery_mode && selected_.has_value();
    const auto visibility = [](bool visible) { return visible ? Visibility::Visible : Visibility::Collapsed; };
    const auto* type = class_open ? &script_entries_[*selected_script_].module->classes()[*script_entries_[*selected_script_].type] : nullptr;
    const auto legacy_class = script_mode && selected_script_ &&
        !flash::avm1_class_name(*movie_, script_entries_[*selected_script_].tag).empty();
    const auto linkable = legacy_class || (type && !type->interface_type && type->declaration.starts_with("public ") &&
        movie_->document_class() != type->qualified && flash::supports_as3_class_creation(*movie_));
    link_class_.Visibility(visibility(linkable));
    if (linkable)
    {
        const auto linked = !legacy_class && !movie_->script_resources(flash::ResourceScript{type->qualified}).empty();
        const auto caption = tr(linked ? L"Gérer la liaison…" : L"Lier une ressource…");
        if (Automation::AutomationProperties::GetName(link_class_) != caption)
        {
            link_class_.Content(icon_label(L'\uE71B', caption));
            Automation::AutomationProperties::SetName(link_class_, caption);
        }
    }
    listing_.Visibility(visibility(mode_ == Mode::tags));
    gallery_.Visibility(visibility(gallery_mode && !gallery_selection));
    gallery_back_.Visibility(visibility(gallery_selection));
    categories_.Visibility(visibility(!script_mode && !stage_mode));
    script_navigation_.Visibility(visibility(script_mode));
    stage_workspace_.Visibility(visibility(stage_mode));
    source_create_.IsEnabled(can_edit() && movie_ && (flash::supports_as3_class_creation(*movie_) || flash::supports_avm1_classes(*movie_)) && !source_session_);
    outline_.Visibility(visibility(outline_open));
    if (mode_ != Mode::tags) dock_panel(1);
    if (!outline_open) dock_panel(2);
    if (gallery_mode && !gallery_selection) dock_panel(3);
    toggle_outline_.Visibility(visibility(class_open));
    size_panels();
    inspector_.Visibility(visibility(!gallery_mode || gallery_selection));
}

void Workspace::switch_mode(Mode mode)
{
    if (source_session_)
        return;
    if (mode != mode_ && mode_ == Mode::scripts)
    {
        remember_script_tab();
        previous_script_ = selected_script_;
        previous_method_ = abc_method_;
        previous_script_view_ = view_;
    }
    if (mode != mode_ && mode_ == Mode::resources)
    {
        previous_asset_ = selected_;
        previous_category_ = category_filter();
    }
    if (mode_ != mode && mode_content_) reveal(mode_content_);
    mode_ = mode;
    if (mode != Mode::scripts)
        pending_script_target_.reset();
    selected_script_.reset();
    member_ranges_.clear();
    for (std::size_t i = 0; i < mode_tabs_.size(); ++i)
    {
        mode_tabs_[i].IsEnabled(static_cast<bool>(movie_));
        const auto checked = i == static_cast<std::size_t>(mode);
        mode_tabs_[i].IsChecked(checked);
        mode_tabs_[i].BorderBrush(brush(checked ? accent : base));
        mode_tabs_[i].Background(brush(checked ? selected_surface : base));
    }
    sidebar_title_.Text(mode == Mode::scripts ? tr(L"Explorateur de scripts") : mode == Mode::tags ? tr(L"Catégories") :
        mode == Mode::stage ? tr(L"Scène principale") : tr(L"Bibliothèque"));
    select_tag({}, mode == Mode::stage ? std::optional{View::frame} : std::nullopt);
    if (movie_ && (mode == Mode::tags || mode == Mode::resources))
        populate_categories();
    if (mode == Mode::stage)
        refresh_stage_workspace();
    else if (mode == Mode::tags)
        refresh_tags();
    else if (mode == Mode::resources)
    {
        if (previous_asset_)
        {
            const auto tag = *previous_asset_;
            const auto code = movie_->tags()[tag].code;
            select_tag(tag, code == 39 || flash::is_button_tag(code) ? View::frame : View::details);
        }
        refresh_gallery();
    }
    else if (scripts_indexed_)
    {
        if (previous_script_)
            select_script(*previous_script_, previous_method_, previous_script_view_);
        refresh_scripts();
    }
    else if (!scripts_loading_)
        index_scripts();
    refresh_script_tabs();
}

void Workspace::reset_explorer()
{
    const UpdatingSelection updating(refreshing_);
    selected_script_.reset();
    previous_script_.reset();
    previous_asset_.reset();
    previous_method_.reset();
    previous_category_.reset();
    edited_script_.reset();
    pending_script_target_.reset();
    next_code_line_.reset();
    global_search_term_.clear();
    script_entries_.clear();
    scripts_.RootNodes().Clear();
    packages_.clear();
    members_.Items().Clear();
    member_ranges_.clear();
    script_search_.Text(L"");
    gallery_search_.Text(L"");
    visible_assets_.clear();
    gallery_offset_ = 0;
    tiles_.ItemsSource(nullptr);
    if (gallery_thumbnails_ && gallery_thumbnails_->movie.lock() != movie_)
    {
        gallery_thumbnails_->pending.clear();
        gallery_thumbnails_->cache.clear();
        gallery_thumbnails_->order.clear();
        gallery_thumbnails_->cache_size = 0;
        gallery_thumbnails_->movie = movie_;
    }
    tags_loaded_ = 0;
    matches_.clear();
    tags_.Items().Clear();
    script_errors_ = 0;
    scripts_indexed_ = false;
    scripts_loading_ = false;
}

Windows::Foundation::IAsyncAction Workspace::index_scripts()
{
    if (!movie_)
        co_return;
    auto lifetime = shared_from_this();
    const auto movie = movie_;
    scripts_loading_ = true;
    script_status_.Text(tr(L"Indexation des classes…"));
    const apartment_context ui;
    try
    {
        co_await resume_background();
        std::vector<ScriptEntry> entries;
        std::size_t errors = 0;
        const auto add = [&](std::size_t tag, std::optional<std::size_t> type, std::shared_ptr<const flash::AbcModule> module,
            std::wstring package, std::wstring name, std::wstring qualified)
        {
            auto search = lower(qualified);
            entries.push_back({tag, type, std::move(module), std::move(package), std::move(name), std::move(qualified), std::move(search)});
        };
        for (std::size_t tag = 0; tag < movie->tags().size(); ++tag)
        {
            const auto code = movie->tags()[tag].code;
            if (code == 72 || code == 82)
            {
                try
                {
                    const auto module = std::make_shared<const flash::AbcModule>(flash::abc_bytecode(*movie, tag));
                    const auto& types = module->classes();
                    for (std::size_t i = 0; i < types.size(); ++i)
                        add(tag, i, module, widen(types[i].package), widen(types[i].name), widen(types[i].qualified));
                    if (types.empty() || std::ranges::any_of(module->methods(), [](const flash::AbcMethod& method) { return method.owner.empty(); }))
                    {
                        const auto name = format_message(L"Bloc ABC #{}", tag);
                        add(tag, {}, {}, tr(L"Scripts et méthodes libres"), name, name);
                    }
                }
                catch (const std::runtime_error&)
                {
                    ++errors;
                    const auto name = format_message(L"Bloc ABC #{}", tag);
                    add(tag, {}, {}, tr(L"Blocs ABC illisibles"), name, name);
                }
            }
            else if (flash::has_avm1_actions(*movie, tag))
            {
                const auto qualified = avm1_script_name(*movie, tag);
                const auto legacy_class = !flash::avm1_class_name(*movie, tag).empty();
                const auto split = legacy_class ? qualified.rfind(L'.') : std::wstring::npos;
                add(tag, {}, {}, split == std::wstring::npos ? L"ActionScript 1/2" : L"ActionScript 1/2." + qualified.substr(0, split),
                    split == std::wstring::npos ? qualified : qualified.substr(split + 1), qualified);
            }
        }
        std::ranges::sort(entries, [](const ScriptEntry& left, const ScriptEntry& right)
        {
            return std::tie(left.package, left.name, left.tag) < std::tie(right.package, right.name, right.tag);
        });
        co_await ui;
        if (closed_)
            co_return;
        if (movie != movie_)
        {
            const auto document = std::ranges::find(documents_, movie, &OpenDocument::movie);
            if (document != documents_.end())
                document->catalog = ScriptCatalog{std::move(entries), errors};
            co_return;
        }
        script_entries_ = std::move(entries);
        script_errors_ = errors;
        scripts_loading_ = false;
        scripts_indexed_ = true;
        refresh_script_tabs();
        if (mode_ == Mode::scripts)
        {
            if (edited_script_)
            {
                const auto selection = std::exchange(edited_script_, {});
                const auto match = std::ranges::find_if(script_entries_, [&](const ScriptEntry& entry)
                {
                    return entry.tag == selection->tag && entry.qualified == selection->qualified;
                });
                if (match != script_entries_.end())
                    select_script(static_cast<std::size_t>(match - script_entries_.begin()), selection->method,
                        selection->method && match->type ? View::instructions : View::source);
            }
            if (pending_script_target_)
                resolve_script_target();
            else
                refresh_scripts();
        }
    }
    catch (const hresult_error&) {}
    catch (const std::exception&)
    {
        if (GetCurrentThreadId() == ui_thread_ && !closed_ && movie == movie_)
        {
            scripts_loading_ = false;
            script_status_.Text(tr(L"Index des scripts indisponible"));
        }
    }
}

void Workspace::refresh_scripts()
{
    scripts_.RootNodes().Clear();
    packages_.clear();
    packages_.emplace_back();
    const auto query = lower(script_search_.Text().c_str());
    std::size_t count = 0, groups = 0;
    for (std::size_t i = 0; i < script_entries_.size(); ++i)
    {
        const auto& entry = script_entries_[i];
        if (entry.search_key.find(query) == std::wstring::npos && lower(entry.package).find(query) == std::wstring::npos)
            continue;
        const auto is_class = entry.type || !flash::avm1_class_name(*movie_, entry.tag).empty();
        std::size_t parent = 0;
        auto remainder = std::wstring_view(entry.package);
        for (unsigned level = 0; ; ++level)
        {
            const auto separator = is_class && level < 31 ? remainder.find(L'.') : std::wstring_view::npos;
            auto segment = std::wstring(remainder.substr(0, separator));
            const auto [it, inserted] = packages_[parent].children.try_emplace(segment, packages_.size());
            parent = it->second;
            if (inserted)
                packages_.push_back(Package{segment.empty() ? package_title(segment) : std::move(segment), {}, {}});
            packages_[parent].contains_selection |= selected_script_ == i;
            if (separator == std::wstring_view::npos)
                break;
            remainder.remove_prefix(separator + 1);
        }
        groups += packages_[parent].entries.empty();
        packages_[parent].entries.push_back(i);
        count += is_class;
    }
    const auto summary = std::format(L"{} {} · {} {}", count, count == 1 ? tr(L"classe") : tr(L"classes"),
        groups, groups == 1 ? tr(L"groupe") : tr(L"groupes"));
    script_status_.Text(!groups ? tr(L"Aucun script correspondant") : script_errors_ ?
        summary + format_message(L" · {} illisibles", script_errors_) : summary);
    expand_filtered_packages_ = !query.empty() && groups <= 8;
    for (const auto& [caption, index] : packages_.front().children)
    {
        const auto node = package_node(index);
        scripts_.RootNodes().Append(node);
        if (expand_filtered_packages_ || packages_[index].contains_selection)
        {
            fill_package(node, index);
            node.IsExpanded(true);
        }
    }
}

TreeViewNode Workspace::package_node(std::size_t index)
{
    auto node = navigation_node(L'\uE8B7', packages_[index].caption, image_accent);
    node.Content().as<FrameworkElement>().Tag(box_value(static_cast<std::int64_t>(index)));
    node.HasUnrealizedChildren(true);
    return node;
}

void Workspace::fill_package(const TreeViewNode& node, std::size_t index)
{
    node.HasUnrealizedChildren(false);
    const auto& package = packages_.at(index);
    for (const auto& [caption, child] : package.children)
    {
        const auto folder = package_node(child);
        node.Children().Append(folder);
        if (expand_filtered_packages_ || packages_[child].contains_selection)
        {
            fill_package(folder, child);
            folder.IsExpanded(true);
        }
    }
    for (const auto entry_index : package.entries)
    {
        const auto& entry = script_entries_[entry_index];
        const auto is_class = entry.type || !flash::avm1_class_name(*movie_, entry.tag).empty();
        auto item = navigation_node(is_class ? L'\uE943' : L'\uE8A5', entry.name, is_class ? code_accent : primary);
        item.Content().as<FrameworkElement>().Tag(box_value(static_cast<std::uint64_t>(entry_index)));
        node.Children().Append(item);
        if (entry_index == selected_script_)
            scripts_.SelectedNode(item);
    }
}

void Workspace::select_script(std::size_t index, std::optional<unsigned> method, View view)
{
    if (source_session_ || mode_ != Mode::scripts || index >= script_entries_.size())
        return;
    remember_script_tab();
    const auto& entry = script_entries_[index];
    if (method && entry.module && *method >= entry.module->methods().size())
        method.reset();
    selected_script_ = index;
    member_ranges_.clear();
    {
        const UpdatingSelection updating(refreshing_);
        members_.Items().Clear();
        if (entry.type)
        {
            const auto& type = entry.module->classes()[*entry.type];
            outline_count_.Text(format_message(L"Membres · {}", type.members.size()));
            for (std::size_t i = 0; i < type.members.size(); ++i)
            {
                const auto& member = type.members[i];
                ListViewItem item;
                item.Padding(pad(5, 0, 3, 0));
                item.MinHeight(33);
                const auto title = member.declaration.empty() && member.name == "Initialiseur statique" ?
                    std::wstring(tr(L"Initialiseur statique")) : widen(member.name);
                const auto signature = member.declaration.empty() ? title : widen(member.declaration);
                item.Content(icon_label(member.method ? L'\uE943' : L'\uE8B7', title, member.method ? code_accent : image_accent, 12));
                Automation::AutomationProperties::SetName(item, signature);
                ToolTipService::SetToolTip(item, box_value(hstring(signature)));
                members_.Items().Append(item);
                if (method && member.method == method)
                    members_.SelectedIndex(static_cast<int>(i));
            }
        }
    }
    if (selected_ != entry.tag)
    {
        abc_.reset();
        abc_groups_.clear();
    }
    selected_ = entry.tag;
    abc_ = entry.module;
    abc_method_ = method;
    select_tag(entry.tag, view);
    track_script_tab(entry);
}

void Workspace::jump_to_member()
{
    const auto index = members_.SelectedIndex();
    if (index < 0 || static_cast<std::size_t>(index) >= member_ranges_.size())
        return;
    jump_to_code_line(member_ranges_[index].first_line);
}

void Workspace::select_source_member(std::size_t index)
{
    if (busy_ || view_ != View::source || !selected_script_ || !abc_ || index >= member_ranges_.size())
        return;
    const auto type = script_entries_[*selected_script_].type;
    if (!type)
        return;
    const auto& members = abc_->classes()[*type].members;
    if (index >= members.size() || !members[index].method || members_.SelectedIndex() == static_cast<int>(index))
        return;
    const UpdatingSelection updating(refreshing_);
    members_.SelectedIndex(static_cast<int>(index));
    abc_method_ = members[index].method;
    if (outline_.Visibility() == Visibility::Visible)
        members_.ScrollIntoView(members_.SelectedItem());
    update_abc_visibility();
    remember_script_tab();
}

CodeReference Workspace::code_references(std::wstring_view source)
{
    if (!selected_script_ || !script_entries_[*selected_script_].type)
        return {};
    const auto current = *selected_script_;
    const auto& entry = script_entries_[current];
    const auto& info = entry.module->classes()[*entry.type];
    std::map<std::wstring, std::optional<std::size_t>, std::less<>> classes;
    const auto add_name = [&](std::wstring_view key, std::size_t index)
    {
        const auto [item, inserted] = classes.emplace(key, index);
        if (!inserted && item->second != index)
            item->second.reset();
    };
    for (std::size_t i = 0; i < script_entries_.size(); ++i)
    {
        const auto& type = script_entries_[i];
        if (!type.type)
            continue;
        add_name(type.qualified, i);
        if (!entry.package.empty() && type.package == entry.package)
            add_name(type.name, i);
    }
    for (auto start = source.find(L"\n    import "); start != std::wstring_view::npos; start = source.find(L"\n    import ", start + 1))
    {
        const auto first = start + std::wstring_view(L"\n    import ").size();
        const auto last = source.find_first_of(L";\n", first);
        if (last == std::wstring_view::npos || source[last] != L';')
            continue;
        const auto qualified = source.substr(first, last - first);
        if (const auto found = classes.find(qualified); found != classes.end() && found->second)
            classes.insert_or_assign(script_entries_[*found->second].name, found->second);
    }
    std::optional<std::size_t> base_class;
    if (const auto marker = info.declaration.find(" extends "); marker != std::string::npos)
    {
        const auto parent = info.declaration.substr(marker + 9);
        if (const auto found = classes.find(widen(parent.substr(0, parent.find(' ')))); found != classes.end())
            base_class = found->second;
    }
    const auto weak = weak_from_this();
    return [this, current, base_class, weak, classes = std::move(classes)](std::wstring_view receiver, std::wstring_view name,
        CodeReferenceKind kind) -> std::function<void()>
    {
        const auto open = [&](std::size_t index, std::optional<unsigned> method = {})
        {
            const auto& script = script_entries_[index];
            return [weak, destination = ScriptTarget{script.tag, script.type, script.qualified, method, {}, View::source}]
            {
                if (const auto live = weak.lock(); live && !live->closed_ && !live->busy_)
                    live->open_script_target(destination);
            };
        };
        if (kind == CodeReferenceKind::type)
        {
            constexpr std::wstring_view primitives[]{L"int", L"uint", L"Number", L"String", L"Boolean",
                L"Object", L"void", L"float", L"float4"};
            if (std::ranges::find(primitives, name) != std::end(primitives))
                return {};
            const auto type = classes.find(name);
            if (type == classes.end() || !type->second)
                return {};
            return open(*type->second);
        }
        const bool constructor = kind == CodeReferenceKind::constructor;
        const bool local = receiver.empty() || receiver == L"this";
        auto target = current;
        if (constructor || !local)
        {
            if (receiver == L"super" && !constructor)
            {
                if (!base_class)
                    return {};
                target = *base_class;
            }
            else
            {
                const auto owner = constructor ? (receiver.empty() ? std::wstring(name) : std::wstring(receiver) + L'.' + std::wstring(name)) :
                    std::wstring(receiver);
                const auto found = classes.find(owner);
                if (found == classes.end() || !found->second)
                    return {};
                target = *found->second;
            }
        }
        const auto locate = [&](std::size_t index) -> std::optional<unsigned>
        {
            const auto& script = script_entries_[index];
            const auto& type = script.module->classes()[*script.type];
            std::optional<unsigned> method;
            for (const auto& member : type.members)
                if (member.method && widen(member.name) == name &&
                    (constructor || local || receiver == L"super" || member.declaration.find("static ") != std::string::npos))
                {
                    if (method)
                        return {};
                    method = member.method;
                }
            return method;
        };
        auto method = locate(target);
        if (!method && local && !constructor && base_class && *base_class != target)
        {
            target = *base_class;
            method = locate(target);
        }
        if (!method && !constructor)
            return {};
        return open(target, method);
    };
}

void Workspace::open_script_target(ScriptTarget target)
{
    if (source_session_)
        return;
    if (mode_ != Mode::scripts)
        switch_mode(Mode::scripts);
    pending_script_target_ = std::move(target);
    if (scripts_indexed_)
        resolve_script_target();
    else if (!scripts_loading_)
        index_scripts();
}

void Workspace::resolve_script_target()
{
    const auto target = std::exchange(pending_script_target_, std::nullopt);
    if (!target)
        return;
    const auto match = std::ranges::find_if(script_entries_, [&](const ScriptEntry& entry)
    {
        return (entry.type || !target->qualified.empty()) && (!target->tag || entry.tag == *target->tag) &&
            (!target->type || entry.type == target->type) &&
            (target->qualified.empty() || entry.qualified == target->qualified);
    });
    if (match == script_entries_.end())
    {
        refresh_scripts();
        status(tr(L"Classe introuvable dans les blocs ABC du document."), true);
        return;
    }
    {
        const UpdatingSelection updating(refreshing_);
        const auto query = lower(script_search_.Text().c_str());
        if (match->search_key.find(query) == std::wstring::npos && lower(match->package).find(query) == std::wstring::npos)
            script_search_.Text(L"");
    }
    next_code_line_ = target->line;
    select_script(static_cast<std::size_t>(match - script_entries_.begin()), target->method, target->view);
    refresh_scripts();
}

Button Workspace::resource_script_button(std::size_t index, bool compact)
{
    const auto links = movie_->resource_scripts(index);
    if (links.empty())
        return nullptr;

    Button button;
    constexpr wchar_t script_icon = L'\uE943';
    const bool multiple = links.size() > 1;
    const auto caption = multiple ? tr(L"Scripts liés") : tr(L"Ouvrir le script lié");
    const auto description = multiple ? std::wstring(caption) :
        std::wstring(caption) + L" · " + resource_script_name(*movie_, links.front());
    Automation::AutomationProperties::SetName(button, hstring(description));
    ToolTipService::SetToolTip(button, box_value(hstring(description)));
    if (compact)
    {
        button.Content(glyph(script_icon, 12, accent));
        button.Width(30);
        button.Height(28);
        button.Padding(pad(0));
    }
    else
    {
        button.Content(icon_label(script_icon, multiple ? caption : tr(L"Script lié"), accent, 12));
        button.FontSize(12);
    }

    const auto navigate = [weak = weak_from_this(), source = std::weak_ptr(movie_)](const flash::ResourceScript& link)
    {
        const auto owner = weak.lock();
        const auto movie = source.lock();
        if (!owner || !movie || owner->movie_ != movie || owner->closed_ || owner->busy_ || owner->source_session_)
            return;
        if (const auto* tag = std::get_if<std::size_t>(&link))
            owner->open_script_target({*tag, {}, avm1_script_name(*movie, *tag), {}, {}, View::source});
        else
            owner->open_script_target({{}, {}, resource_script_name(*movie, link), {}, {}, View::source});
    };
    if (!multiple)
        button.Click([navigate, link = links.front()](auto&&, auto&&) { navigate(link); });
    else
        button.Click([weak = weak_from_this(), source = std::weak_ptr(movie_), index, navigate](const Windows::Foundation::IInspectable& sender, auto&&)
        {
            const auto owner = weak.lock();
            const auto movie = source.lock();
            if (!owner || !movie || owner->movie_ != movie || owner->closed_ || owner->busy_ || owner->source_session_)
                return;
            MenuFlyout list;
            for (const auto& link : movie->resource_scripts(index))
            {
                MenuFlyoutItem item;
                item.Text(hstring(resource_script_name(*movie, link)));
                item.Click([navigate, link](auto&&, auto&&) { navigate(link); });
                list.Items().Append(item);
            }
            list.ShowAt(sender.as<FrameworkElement>());
        });
    return button;
}

void Workspace::update_script_resource()
{
    const auto revision = ++resource_preview_version_;
    script_resource_.Content(nullptr);
    script_resource_.Visibility(Visibility::Collapsed);
    if (mode_ != Mode::scripts || !selected_script_)
        return;
    const auto& script = script_entries_[*selected_script_];
    const auto links = movie_->script_resources(script.type ?
        flash::ResourceScript{winrt::to_string(script.qualified)} : flash::ResourceScript{script.tag});
    if (links.empty())
        return;

    const auto current = [weak = weak_from_this(), revision]
    {
        const auto owner = weak.lock();
        return owner && !owner->closed_ && owner->resource_preview_version_ == revision;
    };
    const auto navigate = [weak = weak_from_this(), current](std::size_t tag)
    {
        if (const auto owner = weak.lock(); owner && current() && !owner->source_session_ && !owner->busy_)
        {
            owner->switch_mode(Mode::resources);
            {
                const UpdatingSelection updating(owner->refreshing_);
                owner->categories_.SelectedIndex(0);
                owner->gallery_search_.Text(L"");
            }
            owner->refresh_gallery();
            const auto code = owner->movie_->tags()[tag].code;
            owner->select_tag(tag, code == 39 || flash::is_button_tag(code) ? View::frame : View::details);
        }
    };
    const auto caption_for = [&](std::size_t index)
    {
        const auto& tag = movie_->tags()[index];
        return std::format(L"{} #{}", widen(flash::tag_name(tag.code)), tag.character_id.value_or(0));
    };
    const auto build_preview = [&](std::size_t index)
    {
        const auto& tag = movie_->tags()[index];
        auto card = horizontal(8);
        auto details = StackPanel();
        details.VerticalAlignment(VerticalAlignment::Center);
        if (has_thumbnail(tag) || tag.category == flash::Category::fonts)
        {
            Grid art;
            art.Width(48);
            art.Height(36);
            art.Background(brush(art_surface));
            art.CornerRadius({5, 5, 5, 5});
            art.Children().Append(glyph(resource_icon(tag.category), 17, image_accent));
            Image image;
            image.Stretch(Stretch::Uniform);
            image.Margin(pad(2));
            art.Children().Append(image);
            card.Children().Append(art);
            load_resource_picture(index, image, current);
        }
        else
            card.Children().Append(glyph(resource_icon(tag.category), 19, accent));
        details.Children().Append(label(caption_for(index), 12, primary, true));
        if (tag.category == flash::Category::text)
        {
            try
            {
                auto value = widen(flash::extract_text(*movie_, index));
                if (!value.empty())
                {
                    if (value.size() > 160)
                        value = value.substr(0, 157) + L"…";
                    auto sample = label(value, 12, secondary);
                    sample.MaxWidth(158);
                    sample.MaxLines(2);
                    sample.TextWrapping(TextWrapping::WrapWholeWords);
                    details.Children().Append(sample);
                }
            }
            catch (const std::exception&) {}
        }
        else
            details.Children().Append(label(links.size() == 1 ? tr(L"Ressource liée") :
                format_message(L"{} ressources liées", links.size()), 11, secondary));
        card.Children().Append(details);
        return card;
    };
    Button preview;
    preview.Padding(pad(7, 4, 9, 4));
    const auto visible = std::ranges::find_if(links, [&](std::size_t index)
    {
        return !movie_->tags()[index].name.starts_with("__Packages.");
    });
    preview.Content(build_preview(visible == links.end() ? links.front() : *visible));
    const auto caption = links.size() == 1 ? tr(L"Ouvrir la ressource liée") : tr(L"Ressources liées au script");
    Automation::AutomationProperties::SetName(preview, caption);
    ToolTipService::SetToolTip(preview, box_value(caption));
    if (links.size() == 1)
        preview.Click([navigate, tag = links.front()](auto&&, auto&&) { navigate(tag); });
    else
    {
        Flyout flyout;
        StackPanel choices;
        choices.Spacing(4);
        for (const auto index : links)
        {
            Button open;
            open.HorizontalAlignment(HorizontalAlignment::Stretch);
            open.HorizontalContentAlignment(HorizontalAlignment::Left);
            open.Content(box_value(hstring(caption_for(index))));
            open.Click([navigate, index, weak = make_weak(flyout)](auto&&, auto&&)
            {
                if (const auto popup = weak.get())
                    popup.Hide();
                navigate(index);
            });
            choices.Children().Append(open);
        }
        ScrollViewer list;
        list.MaxHeight(340);
        list.Content(choices);
        flyout.Content(list);
        preview.Flyout(flyout);
    }
    script_resource_.Content(preview);
    script_resource_.Visibility(Visibility::Visible);
}

void Workspace::watch_list_scroll(const ListViewBase& list, bool gallery)
{
    list.Loaded([weak = weak_from_this(), gallery](const IInspectable& sender, auto&&)
    {
        const auto owner = weak.lock();
        if (!owner || owner->closed_)
            return;
        auto& current = gallery ? owner->gallery_scroll_ : owner->tags_scroll_;
        const auto find_scroll = [](const auto& self, const DependencyObject& element) -> ScrollViewer
        {
            if (const auto viewer = element.try_as<ScrollViewer>())
                return viewer;
            for (int i = 0; i < VisualTreeHelper::GetChildrenCount(element); ++i)
                if (const auto viewer = self(self, VisualTreeHelper::GetChild(element, i)))
                    return viewer;
            return nullptr;
        };
        const auto control = sender.as<ListViewBase>();
        control.ApplyTemplate();
        const auto viewer = find_scroll(find_scroll, control);
        if (!viewer || viewer == current)
            return;
        current = viewer;
        if (gallery)
        {
            viewer.ViewChanging([weak](auto&&, auto&&)
            {
                if (const auto owner = weak.lock(); owner && owner->gallery_thumbnails_)
                    owner->gallery_thumbnails_->resume_at = std::chrono::steady_clock::now() + std::chrono::milliseconds(85);
            });
            viewer.ViewChanged([weak](auto&&, const ScrollViewerViewChangedEventArgs& event)
            {
                if (const auto owner = weak.lock(); owner && !event.IsIntermediate())
                    owner->schedule_gallery_thumbnails();
            });
            return;
        }
        const auto append_near_end = [weak](auto&&, auto&&)
        {
            const auto owner = weak.lock();
            if (!owner || owner->closed_ || owner->mode_ != Mode::tags)
                return;
            const auto viewer = owner->tags_scroll_;
            if (owner->tags_scroll_pending_ || owner->tags_loaded_ >= owner->matches_.size() || viewer.ViewportHeight() <= 0 ||
                viewer.ScrollableHeight() - viewer.VerticalOffset() > std::max(120.0, viewer.ViewportHeight() * .45))
                return;
            owner->tags_scroll_pending_ = owner->root_.DispatcherQueue().TryEnqueue([weak]
            {
                if (const auto owner = weak.lock(); owner && !owner->closed_)
                {
                    owner->tags_scroll_pending_ = false;
                    if (owner->mode_ == Mode::tags)
                        owner->append_tags();
                }
            });
        };
        viewer.ViewChanged(append_near_end);
        viewer.SizeChanged(append_near_end);
        viewer.RegisterPropertyChangedCallback(ScrollViewer::ExtentHeightProperty(), append_near_end);
    });
}

void Workspace::refresh_gallery()
{
    if (!movie_ || mode_ != Mode::resources)
        return;
    const UpdatingSelection updating(refreshing_);
    const auto query = lower(gallery_search_.Text().c_str());
    const auto named = number(query.starts_with(L'#') ? std::wstring_view(query).substr(1) : std::wstring_view(query));
    const auto category = category_filter();
    visible_assets_.clear();
    for (std::size_t i = 0; i < movie_->tags().size(); ++i)
    {
        const auto& tag = movie_->tags()[i];
        if (!resource(tag) || (category && tag.category != category))
            continue;
        if (named != tag.character_id && indexed_rows_[i].search_key.find(query) == std::wstring::npos)
            continue;
        visible_assets_.push_back(i);
    }
    if (!category && query.empty())
        std::ranges::stable_partition(visible_assets_, [&](std::size_t index) { return has_thumbnail(movie_->tags()[index]); });
    if (selected_ && std::ranges::find(visible_assets_, *selected_) == visible_assets_.end())
        select_tag({});
    gallery_title_.Text(category ? hstring(tr(flash::category_name(*category).data())) : hstring(tr(L"Ressources")));
    gallery_count_.Text(visible_assets_.empty() ? tr(L"Aucune ressource dans cette sélection") :
        std::format(L"{} {}", visible_assets_.size(), visible_assets_.size() == 1 ? tr(L"ressource") : tr(L"ressources")));
    gallery_offset_ = 0;
    std::vector<IInspectable> items;
    items.reserve(visible_assets_.size());
    for (const auto index : visible_assets_)
        items.push_back(box_value(static_cast<std::uint64_t>(index)));
    tiles_.ItemsSource(single_threaded_observable_vector(std::move(items)));
    if (gallery_scroll_)
        gallery_scroll_.ChangeView({}, 0.0, {}, true);
}

namespace
{
void show_thumbnail(const Image& image, const ImageSource& source)
{
    image.Source(source);
    if (const auto art = image.Parent().try_as<Grid>())
        art.Children().GetAt(0).as<UIElement>().Visibility(source ? Visibility::Collapsed : Visibility::Visible);
}

std::optional<flash::Asset> read_resource_picture(const flash::Movie& movie, std::size_t index)
{
    const auto& tag = movie.tags()[index];
    if (tag.code == 39 || flash::is_button_tag(tag.code)) return flash::render_frame(movie, 1, index).image;
    if (tag.code == 11 || tag.code == 33) return flash::text_svg(movie, index);
    if (tag.category == flash::Category::fonts) return flash::font_svg(movie, index);
    return flash::extract(movie, index);
}

double svg_dimension(std::string_view header, std::string_view attribute)
{
    const auto at = header.find(attribute);
    if (at == header.npos) return 0;
    double value{};
    const auto result = std::from_chars(header.data() + at + attribute.size(), header.data() + header.size(), value);
    return result.ec == std::errc{} && value > 0 && std::isfinite(value) ? value : 0;
}

Windows::Foundation::IAsyncOperation<ImageSource> picture_source(const flash::Asset& asset, bool thumbnail)
{
    InMemoryRandomAccessStream stream;
    DataWriter writer(stream);
    writer.WriteBytes(asset.bytes);
    co_await writer.StoreAsync();
    writer.DetachStream();
    stream.Seek(0);
    ImageSource source{nullptr};
    if (asset.extension == L".svg")
    {
        SvgImageSource svg;
        if (thumbnail)
        {
            auto header = std::string_view(reinterpret_cast<const char*>(asset.bytes.data()),
                std::min<std::size_t>(asset.bytes.size(), 512));
            header = header.substr(0, header.find('>'));
            const auto width = svg_dimension(header, " width=\"");
            const auto height = svg_dimension(header, " height=\"");
            if (width > 0 && height > 0)
            {
                const auto scale = std::min(136 / width, 80 / height);
                svg.RasterizePixelWidth(std::max(1.0, width * scale));
                svg.RasterizePixelHeight(std::max(1.0, height * scale));
            }
            else svg.RasterizePixelWidth(136);
        }
        if (co_await svg.SetSourceAsync(stream) == SvgImageSourceLoadStatus::Success)
            source = svg;
    }
    else
    {
        BitmapImage bitmap;
        bitmap.DecodePixelWidth(thumbnail ? 136 : 230);
        co_await bitmap.SetSourceAsync(stream);
        source = bitmap;
    }
    co_return source;
}
}

void Workspace::paint_gallery_card(const ContainerContentChangingEventArgs& args)
{
    const auto container = args.ItemContainer();
    const auto card = container.ContentTemplateRoot().try_as<Grid>();
    if (!card)
        return;
    const auto art = card.Children().GetAt(0).as<Grid>();
    const auto icon = art.Children().GetAt(0).as<FontIcon>();
    const auto picture = art.Children().GetAt(1).as<Image>();
    picture.Tag(nullptr);
    show_thumbnail(picture, nullptr);
    if (art.Children().Size() > 2)
        art.Children().RemoveAtEnd();
    if (args.InRecycleQueue() || !movie_ || !args.Item())
        return;

    const auto item = args.Item();
    const auto index = static_cast<std::size_t>(unbox_value<std::uint64_t>(item));
    if (index >= movie_->tags().size())
        return;
    const auto& tag = movie_->tags()[index];
    const auto identity = std::format(L"{}  #{}", widen(flash::tag_name(tag.code)), tag.character_id.value_or(0));
    const auto caption = card.Children().GetAt(1).as<TextBlock>();
    caption.Text(tag.name.empty() ? identity : widen(tag.name));
    const auto tooltip = tag.name.empty() ? identity : widen(tag.name) + L" · " + identity;
    Automation::AutomationProperties::SetName(container, tooltip);
    ToolTipService::SetToolTip(container, box_value(tooltip));
    card.Background(brush(surface));
    card.BorderBrush(brush(stroke));
    art.Background(brush(art_surface));
    caption.Foreground(brush(primary));
    icon.Glyph(hstring(std::wstring(1, resource_icon(tag.category))));
    icon.Foreground(brush(image_accent));
    if (const auto script = resource_script_button(index, true))
    {
        script.HorizontalAlignment(HorizontalAlignment::Right);
        script.VerticalAlignment(VerticalAlignment::Top);
        script.Margin(pad(5));
        art.Children().Append(script);
    }
    if (!has_thumbnail(tag))
        return;
    if (!gallery_thumbnails_)
    {
        gallery_thumbnails_ = std::make_shared<GalleryThumbnails>();
        gallery_thumbnails_->movie = movie_;
    }
    auto& thumbnails = *gallery_thumbnails_;
    if (const auto cached = thumbnails.cache.find(index); cached != thumbnails.cache.end())
    {
        show_thumbnail(picture, cached->second.source);
        return;
    }

    picture.Tag(item);
    const auto current = [weak = weak_from_this(), image = make_weak(picture), item]
    {
        const auto owner = weak.lock();
        const auto picture = image.get();
        return owner && !owner->closed_ && picture && picture.Tag() == item;
    };
    if (thumbnails.pending.size() >= 160)
        std::erase_if(thumbnails.pending, [](const auto& job) { return !job.current(); });
    thumbnails.pending.push_back({index, args.ItemIndex(), [current, image = make_weak(picture)](const auto& source)
    {
        if (current())
            if (const auto target = image.get())
                show_thumbnail(target, source);
    }, current});
    schedule_gallery_thumbnails();
}

void Workspace::schedule_gallery_thumbnails()
{
    if (closed_ || !gallery_thumbnails_ || gallery_thumbnails_->pending.empty() || gallery_thumbnails_->active >= 2)
        return;
    auto& thumbnails = *gallery_thumbnails_;
    if (!thumbnails.timer)
    {
        thumbnails.timer = root_.DispatcherQueue().CreateTimer();
        thumbnails.timer.IsRepeating(false);
        thumbnails.timer.Tick([weak = weak_from_this()](auto&&, auto&&)
        {
            if (const auto owner = weak.lock(); owner && !owner->closed_)
            {
                owner->gallery_thumbnails_->timer.Stop();
                owner->pump_gallery_thumbnails();
            }
        });
    }
    if (!thumbnails.timer.IsRunning())
    {
        const auto delay = std::max(std::chrono::milliseconds(1), std::chrono::ceil<std::chrono::milliseconds>(
            thumbnails.resume_at - std::chrono::steady_clock::now()));
        thumbnails.timer.Interval(delay);
        thumbnails.timer.Start();
    }
}

void Workspace::pump_gallery_thumbnails()
{
    auto& thumbnails = *gallery_thumbnails_;
    if (std::chrono::steady_clock::now() < thumbnails.resume_at)
    {
        schedule_gallery_thumbnails();
        return;
    }
    std::erase_if(thumbnails.pending, [](const auto& job) { return !job.current(); });
    const auto layout = tiles_.ItemsPanelRoot().try_as<ItemsWrapGrid>();
    const auto first = layout ? layout.FirstVisibleIndex() : -1;
    const auto last = layout ? layout.LastVisibleIndex() : -1;
    while (!closed_ && thumbnails.active < 2 && !thumbnails.pending.empty())
    {
        const auto distance = [first, last](const auto& job) { return std::max({first - job.slot, job.slot - last, 0}); };
        const auto nearest = std::ranges::min_element(thumbnails.pending, {}, distance);
        auto job = std::move(*nearest);
        thumbnails.pending.erase(nearest);
        if (const auto cached = thumbnails.cache.find(job.index); cached != thumbnails.cache.end())
            job.display(cached->second.source);
        else
        {
            ++thumbnails.active;
            load_gallery_thumbnail(job.index, movie_, std::move(job.display), std::move(job.current));
        }
    }
}

fire_and_forget Workspace::load_gallery_thumbnail(std::size_t index, std::shared_ptr<const flash::Movie> movie,
    std::function<void(const ImageSource&)> display, std::function<bool()> current)
{
    const auto lifetime = shared_from_this();
    const apartment_context ui;
    std::optional<flash::Asset> asset;
    co_await resume_background();
    try { asset = read_resource_picture(*movie, index); }
    catch (const std::exception&) {}
    co_await ui;
    auto& thumbnails = *gallery_thumbnails_;
    if (closed_ || movie_ != movie || !current())
    {
        --thumbnails.active;
        schedule_gallery_thumbnails();
        co_return;
    }
    ImageSource source{nullptr};
    if (!closed_ && movie_ == movie && asset && asset->bytes.size() <= 2 * 1024 * 1024)
    {
        try { source = co_await picture_source(*asset, true); }
        catch (const hresult_error&) {}
    }
    --thumbnails.active;
    if (!closed_ && movie_ == movie)
    {
        const auto size = source ? asset->bytes.size() + 136 * 80 * 4 : 0;
        if (thumbnails.cache.try_emplace(index, GalleryThumbnails::Cached{source, size}).second)
        {
            thumbnails.cache_size += size;
            thumbnails.order.push_back(index);
            while (thumbnails.order.size() > 192 || thumbnails.cache_size > 16 * 1024 * 1024)
            {
                const auto oldest = thumbnails.cache.find(thumbnails.order.front());
                thumbnails.cache_size -= oldest->second.size;
                thumbnails.cache.erase(oldest);
                thumbnails.order.pop_front();
            }
        }
        display(source);
    }
    schedule_gallery_thumbnails();
}

fire_and_forget Workspace::load_resource_picture(std::size_t index, Image image, std::function<bool()> current)
{
    const auto lifetime = shared_from_this();
    const auto movie = movie_;
    const apartment_context ui;
    try
    {
        co_await resume_background();
        const auto asset = read_resource_picture(*movie, index);
        co_await ui;
        if (!current() || !asset || asset->bytes.size() > 2 * 1024 * 1024)
            co_return;
        auto source = co_await picture_source(*asset, false);
        if (source && current())
            show_thumbnail(image, source);
    }
    catch (const hresult_error&) {}
    catch (const std::exception&) {}
}
}
