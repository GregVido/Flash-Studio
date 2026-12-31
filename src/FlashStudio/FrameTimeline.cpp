#include "FrameTimeline.hpp"
#include "UiStyle.hpp"

#include <winrt/Microsoft.UI.Input.h>
#include <winrt/Microsoft.UI.Xaml.Automation.h>
#include <algorithm>
#include <cmath>
#include <fstream>

namespace studio
{
using namespace ui;
using namespace winrt::Microsoft::UI::Xaml::Controls::Primitives;
using flash::timeline::Key;
using flash::timeline::Track;

namespace
{
constexpr double ruler = 30, row_height = 24;
constexpr std::array<double, 5> zoom_steps{10, 14, 19, 26, 36};
constexpr std::array<unsigned, 5> tints{0xFFB767, 0x79CEBF, 0x9CBBFF, 0xE2A3DD, 0xB9CC82};

void put(const Canvas& canvas, const FrameworkElement& element, double x, double y, double width, double height)
{
    element.Width(std::max(0., width));
    element.Height(height);
    Canvas::SetLeft(element, x);
    Canvas::SetTop(element, y);
    canvas.Children().Append(element);
}

Border box(unsigned rgb, double opacity = 1, double radius = 0)
{
    Border result;
    result.Background(brush(rgb));
    result.Opacity(opacity);
    if (radius) result.CornerRadius({radius, radius, radius, radius});
    return result;
}

void caption(const Canvas& canvas, std::wstring_view text, unsigned rgb, double x, double y, double width,
    bool center = false, bool bold = false)
{
    auto title = label(text, 11.5, rgb, bold);
    if (center) title.TextAlignment(TextAlignment::Center);
    put(canvas, title, x, y, width, 19);
}
}

const wchar_t* FrameTimeline::state_name(unsigned state)
{
    constexpr const wchar_t* names[]{L"Repos", L"Survol", L"Pressé", L"Zone active"};
    return tr(names[std::clamp(state, 1u, 4u) - 1]);
}

FrameTimeline::FrameTimeline(std::function<void(unsigned)> seek) : seek_(std::move(seek))
{
    row(panel_);
    row(panel_);
    row(panel_);
    column(panel_, 1, GridUnitType::Star);
    column(panel_, 1, GridUnitType::Auto);
    canvas_.Background(brush(ui::panel));
    canvas_.Height(ruler + row_height);
    Automation::AutomationProperties::SetName(canvas_, tr(L"Chronologie"));
    try { std::ifstream(settings_path(L"timeline-rows.txt")) >> capacity_; }
    catch (const std::exception&) {}
    capacity_ = std::clamp(capacity_, 1u, 16u);
    Border grip;
    const auto& handle = handle_;
    handle.Height(8);
    handle.Background(brush(base));
    grip.Width(46);
    grip.Height(3);
    grip.Background(brush(stroke));
    grip.CornerRadius({2,2,2,2});
    handle.Child(grip);
    Grid::SetColumnSpan(handle, 2);
    ToolTipService::SetToolTip(handle, box_value(hstring(language() == Language::french ?
        L"Glisser pour ajuster le nombre de calques · Double-clic pour réinitialiser" :
        L"Drag to resize the timeline · Double-click to reset")));
    auto remember = [this]
    {
        try { std::ofstream(settings_path(L"timeline-rows.txt")) << capacity_; }
        catch (const std::exception&) {}
    };
    auto start = std::make_shared<std::optional<double>>();
    handle.PointerPressed([this, start](const winrt::Windows::Foundation::IInspectable& sender, const Input::PointerRoutedEventArgs& e)
    {
        const auto p = e.GetCurrentPoint(nullptr);
        if (!floating_rows_ && p.Properties().IsLeftButtonPressed() && sender.as<Border>().CapturePointer(e.Pointer()))
        {
            *start = (top_docked_ ? -p.Position().Y : p.Position().Y) + rows_ * row_height;
            e.Handled(true);
        }
    });
    handle.PointerMoved([this, start](auto&&, const Input::PointerRoutedEventArgs& e)
    {
        SetCursor(LoadCursorW(nullptr, IDC_SIZENS));
        if (!*start) return;
        const auto y = e.GetCurrentPoint(nullptr).Position().Y;
        const auto max_rows = std::clamp(std::floor(panel_.XamlRoot().Size().Height * .42 / row_height), 1., 16.);
        resize_tracks(static_cast<unsigned>(std::clamp(std::round((**start + (top_docked_ ? y : -y)) / row_height), 1., max_rows)));
        e.Handled(true);
    });
    handle.PointerEntered([grip](auto&&, auto&&) { grip.Background(brush(accent)); });
    handle.PointerExited([grip](auto&&, auto&&) { grip.Background(brush(stroke)); });
    handle.PointerCaptureLost([start, remember](auto&&, auto&&) { start->reset(); remember(); });
    handle.DoubleTapped([this, remember](auto&&, auto&&) { resize_tracks(5); remember(); });
    place(panel_, handle, 0);
    place(panel_, canvas_, 1);
    horizontal_.Orientation(Orientation::Horizontal);
    vertical_.Orientation(Orientation::Vertical);
    for (auto bar : {horizontal_, vertical_})
    {
        bar.IndicatorMode(ScrollingIndicatorMode::MouseIndicator);
        bar.Visibility(Visibility::Collapsed);
        bar.SmallChange(1);
    }
    place(panel_, horizontal_, 2);
    place(panel_, vertical_, 1, 1);
    canvas_.SizeChanged([this](auto&&, auto&&) { layout(); });
    horizontal_.Scroll([this](auto&&, const ScrollEventArgs& e)
    {
        first_ = 1 + static_cast<unsigned>(std::lround(e.NewValue()));
        draw();
    });
    vertical_.Scroll([this](auto&&, const ScrollEventArgs& e)
    {
        top_ = static_cast<unsigned>(std::lround(e.NewValue()));
        draw();
    });
    canvas_.PointerWheelChanged([this](auto&&, const Input::PointerRoutedEventArgs& e)
    {
        const auto props = e.GetCurrentPoint(canvas_).Properties();
        const int direction = props.MouseWheelDelta() > 0 ? 1 : -1;
        using Keys = Windows::System::VirtualKeyModifiers;
        if ((e.KeyModifiers() & Keys::Control) != Keys::None && !button_)
            zoom(direction);
        else if (props.IsHorizontalMouseWheel() || (e.KeyModifiers() & Keys::Shift) != Keys::None || tracks_.size() <= rows_)
        {
            first_ = std::clamp(static_cast<int>(first_) + (props.IsHorizontalMouseWheel() ? direction : -direction) * 3,
                1, static_cast<int>(count_ - visible_ + 1));
            draw();
        }
        else
        {
            top_ = std::clamp(static_cast<int>(top_) - direction, 0, static_cast<int>(tracks_.size() - rows_));
            draw();
        }
        e.Handled(true);
    });
    canvas_.PointerPressed([this](auto&&, const Input::PointerRoutedEventArgs& e)
    {
        const auto point = e.GetCurrentPoint(canvas_);
        if (!point.Properties().IsLeftButtonPressed() || point.Position().X < gutter_) return;
        dragging_ = canvas_.CapturePointer(e.Pointer());
        scrub(point.Position().X, true);
        e.Handled(true);
    });
    canvas_.PointerMoved([this](auto&&, const Input::PointerRoutedEventArgs& e)
    {
        if (dragging_) scrub(e.GetCurrentPoint(canvas_).Position().X);
    });
    canvas_.PointerReleased([this](auto&&, const Input::PointerRoutedEventArgs& e)
    {
        dragging_ = false;
        canvas_.ReleasePointerCapture(e.Pointer());
    });
    canvas_.PointerCaptureLost([this](auto&&, auto&&) { dragging_ = false; });
    zoom_controls_ = horizontal(2);
    zoom_controls_.HorizontalAlignment(HorizontalAlignment::Left);
    zoom_controls_.VerticalAlignment(VerticalAlignment::Top);
    for (int step : {-1, 1})
    {
        Button button;
        button.Padding(pad(3));
        button.MinHeight(0);
        button.Width(25);
        button.Height(25);
        button.Content(glyph(step < 0 ? L'\uE738' : L'\uE710', 11));
        auto tip = tr(step < 0 ? L"Rétrécir les images" : L"Élargir les images");
        Automation::AutomationProperties::SetName(button, tip);
        ToolTipService::SetToolTip(button, box_value(tip));
        button.Click([this, step](auto&&, auto&&) { zoom(step); });
        zoom_controls_.Children().Append(button);
    }
    zoom_controls_.Margin(pad(6, 2, 0, 0));
    place(panel_, zoom_controls_, 0);
    head_ = box(accent, .20, 3);
    line_ = box(accent);
    head_.IsHitTestVisible(false);
    line_.IsHitTestVisible(false);
}

void FrameTimeline::reset(std::shared_ptr<const flash::Movie> movie, unsigned count, bool button)
{
    dragging_ = false;
    canvas_.ReleasePointerCaptures();
    movie_ = std::move(movie);
    count_ = button ? 4 : count;
    button_ = button;
    first_ = frame_ = 1;
    top_ = 0;
    zoom_controls_.Visibility(button ? Visibility::Collapsed : Visibility::Visible);
    populate({});
}

void FrameTimeline::populate(std::vector<Track> tracks)
{
    tracks_ = std::move(tracks);
    resize_tracks(capacity_);
}

void FrameTimeline::resize_tracks(unsigned capacity)
{
    capacity_ = capacity;
    rows_ = std::clamp(static_cast<unsigned>(tracks_.size()), 1u, floating_rows_ ? floating_rows_ : capacity_);
    top_ = std::min(top_, static_cast<unsigned>(tracks_.size() > rows_ ? tracks_.size() - rows_ : 0));
    canvas_.Height(ruler + rows_ * row_height);
    vertical_.Visibility(tracks_.size() > rows_ ? Visibility::Visible : Visibility::Collapsed);
    layout();
}

void FrameTimeline::floating_height(double height)
{
    const auto rows = height > 0 ? static_cast<unsigned>(std::clamp(std::floor((height - ruler - 125.) / row_height), 1., 128.)) : 0u;
    if (floating_rows_ == rows) return;
    floating_rows_ = rows;
    handle_.Visibility(rows ? Visibility::Collapsed : Visibility::Visible);
    resize_tracks(capacity_);
}

void FrameTimeline::dock_top(bool top)
{
    if (top == top_docked_) return;
    top_docked_ = top;
    Grid::SetRow(handle_, top ? 2 : 0);
    Grid::SetRow(zoom_controls_, top ? 2 : 0);
    Grid::SetRow(canvas_, top ? 0 : 1);
    Grid::SetRow(vertical_, top ? 0 : 1);
    Grid::SetRow(horizontal_, top ? 1 : 2);
}

void FrameTimeline::layout()
{
    width_ = canvas_.ActualWidth();
    if (!movie_ || width_ < 64)
    {
        canvas_.Children().Clear();
        return;
    }
    gutter_ = std::min(165., std::floor(width_ * .32));
    cell_ = button_ ? std::max(60., (width_ - gutter_) / 4) : zoom_steps[zoom_];
    visible_ = std::clamp(static_cast<unsigned>((width_ - gutter_ + .01) / cell_), 1u, count_);
    first_ = std::min(first_, count_ - visible_ + 1);
    if (frame_ < first_ || frame_ >= first_ + visible_) first_ = (frame_ - 1) / visible_ * visible_ + 1;
    first_ = std::min(first_, count_ - visible_ + 1);
    horizontal_.Visibility(visible_ < count_ ? Visibility::Visible : Visibility::Collapsed);
    horizontal_.Margin(pad(gutter_, 0, 0, 0));
    horizontal_.Maximum(count_ - visible_);
    horizontal_.ViewportSize(visible_);
    horizontal_.LargeChange(visible_);
    vertical_.Maximum(static_cast<double>(tracks_.size() > rows_ ? tracks_.size() - rows_ : 0));
    vertical_.ViewportSize(rows_);
    vertical_.LargeChange(rows_);
    draw();
}

void FrameTimeline::zoom(int delta)
{
    zoom_ = std::clamp(static_cast<int>(zoom_) + delta, 0, static_cast<int>(zoom_steps.size()) - 1);
    layout();
}

void FrameTimeline::scrub(double x, bool pressed)
{
    if (!movie_ || !cell_) return;
    const auto column = static_cast<int>(std::floor((x - gutter_) / cell_));
    const auto value = static_cast<unsigned>(std::clamp(static_cast<int>(first_) + column, 1, static_cast<int>(count_)));
    if (pressed || value != frame_) seek_(value);
}

void FrameTimeline::move(unsigned frame, bool reveal)
{
    const auto previous = frame_;
    frame_ = std::clamp(frame, 1u, count_);
    const bool following = previous >= first_ && previous < first_ + visible_;
    if ((reveal || following) && (frame_ < first_ || frame_ >= first_ + visible_))
    {
        first_ = std::min((frame_ - 1) / visible_ * visible_ + 1, count_ - visible_ + 1);
        draw();
    }
    else position();
}

void FrameTimeline::position()
{
    if (!movie_ || !cell_) return;
    const auto visible = frame_ >= first_ && frame_ < first_ + visible_;
    head_.Visibility(visible ? Visibility::Visible : Visibility::Collapsed);
    line_.Visibility(visible ? Visibility::Visible : Visibility::Collapsed);
    if (!visible) return;
    const auto x = gutter_ + (frame_ - first_) * cell_;
    Canvas::SetLeft(head_, x);
    Canvas::SetLeft(line_, button_ ? x : x + std::floor(cell_ * .5));
}

std::wstring FrameTimeline::describe(const Key& key) const
{
    auto name = widen(key.name);
    if (!key.id) return name;
    if (name.empty())
    {
        if (const auto tag = movie_->character(key.id))
        {
            const auto& asset = movie_->tags()[*tag];
            name = asset.name.empty() ? widen(flash::tag_name(asset.code)) : widen(asset.name);
            if (name.starts_with(L"Define")) name.erase(0, 6);
        }
    }
    return std::format(L"{} #{}", name, key.id);
}

void FrameTimeline::draw()
{
    canvas_.Children().Clear();
    if (!movie_ || width_ < 64 || !cell_) return;
    horizontal_.Value(first_ - 1);
    vertical_.Value(top_);
    const auto height = canvas_.Height();
    const auto last = std::min(count_, first_ + visible_ - 1);
    auto clip = RectangleGeometry();
    clip.Rect({0, 0, static_cast<float>(width_), static_cast<float>(height)});
    canvas_.Clip(clip);
    put(canvas_, box(surface), 0, 0, width_, ruler);
    const auto left = button_ ? 10. : 65.;
    caption(canvas_, button_ ? tr(L"États du bouton") : tr(L"Calques"), primary, left, 6, gutter_ - left, false, true);
    if (tracks_.empty()) caption(canvas_, tr(L"Image vide"), secondary, 10, ruler + 3, gutter_ - 14);

    for (unsigned r = 0; r < rows_ && top_ + r < tracks_.size(); ++r)
    {
        const auto& track = tracks_[top_ + r];
        const auto y = ruler + row_height * r;
        const bool layer = track.kind == Track::Kind::layer;
        const auto tint = layer ? tints[track.depth % tints.size()] : accent;
        if (r % 2) put(canvas_, box(surface, .42), 0, y, width_, row_height);
        put(canvas_, box(stroke), 0, y + row_height - 1, width_, 1);
        put(canvas_, box(tint, 1, 1), 5, y + 6, 3, 12);
        if (layer)
        {
            const auto used = std::ranges::find_if(track.keys, [](const auto& k) { return k.id; });
            const auto name = used == track.keys.end() ? L"" : describe(*used);
            const auto tag = std::to_wstring(track.depth);
            const auto indent = 19. + tag.size() * 7.;
            caption(canvas_, tag, secondary, 13, y + 3, indent - 12);
            caption(canvas_, name, primary, indent, y + 3, gutter_ - indent - 4);
        }
        else
            caption(canvas_, tr(track.kind == Track::Kind::sound ? L"Sons" :
                track.kind == Track::Kind::actions ? L"Actions" : L"Étiquettes"), primary, 13, y + 3, gutter_ - 16);

        auto it = std::ranges::lower_bound(track.keys, first_, {}, &Key::frame);
        if (it != track.keys.begin()) --it;
        for (; it != track.keys.end() && it->frame <= last; ++it)
        {
            const auto& key = *it;
            auto next = it + 1 == track.keys.end() ? count_ + 1 : (it + 1)->frame;
            if ((!layer && track.kind != Track::Kind::labels) || (layer && !key.id)) next = key.frame + 1;
            if (next <= first_) continue;
            const auto x = gutter_ + (std::max(key.frame, first_) - first_) * cell_;
            const auto right = gutter_ + (std::min(next, last + 1) - first_) * cell_;
            const auto text = describe(key);
            const auto empty = layer && !key.id;
            auto span = box(empty ? surface : tint, empty ? .45 : key.hidden ? .09 : .23, 3);
            auto tip = std::format(L"{}  ·  {}", key.frame, empty ? tr(L"Image vide") : text);
            if (key.mask) tip += tr(L"  ·  Masque");
            if (key.hidden) tip += tr(L"  ·  Masqué");
            ToolTipService::SetToolTip(span, box_value(hstring(tip)));
            put(canvas_, span, x + 1, y + 2, right - x - 2, row_height - 5);
            if (key.frame >= first_)
            {
                auto dot = box(empty ? ui::panel : tint, 1., key.mask ? 1 : 4);
                dot.BorderBrush(brush(empty ? secondary : tint));
                dot.BorderThickness(pad(1));
                dot.IsHitTestVisible(false);
                put(canvas_, dot, x + std::floor(std::min(cell_, 22.) / 2) - 3.5, y + 8, 7, 7);
            }
            if (!empty && right - x >= 48)
            {
                const auto indent = key.frame < first_ ? 6. : 20.;
                caption(canvas_, text, primary, x + indent, y + 3, right - x - indent - 4);
            }
        }
    }

    for (unsigned f = first_; f <= last; ++f)
    {
        const auto x = gutter_ + (f - first_) * cell_;
        const bool major = button_ || f == 1 || f % 5 == 0;
        put(canvas_, box(stroke, major ? 1 : .55), x, 0, 1, height);
        if (button_) caption(canvas_, state_name(f), primary, x, 6, cell_, true, true);
        else if (major || (cell_ >= 26 && f < 1000))
        {
            const auto w = major && cell_ < 26 ? 36. : cell_;
            caption(canvas_, std::to_wstring(f), major ? primary : secondary,
                std::max(gutter_, x + (cell_ - w) / 2), 5, w, true, major);
        }
        else put(canvas_, box(secondary, .6), x + std::floor(cell_ * .5), ruler - 6, 1, 5);
    }
    put(canvas_, head_, 0, 0, cell_, height);
    put(canvas_, line_, 0, button_ ? ruler - 3 : ruler - 6, button_ ? cell_ : 2, button_ ? 3 : height - ruler + 6);
    position();
}
}
