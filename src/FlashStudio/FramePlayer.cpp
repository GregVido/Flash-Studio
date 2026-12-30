#include "Workspace.hpp"
#include "FrameTimeline.hpp"
#include "UiStyle.hpp"

#include <winrt/Microsoft.UI.Xaml.Automation.h>
#include <winrt/Microsoft.UI.Input.h>
#include <winrt/Microsoft.UI.Dispatching.h>
#include <algorithm>
#include <chrono>
#include <cmath>
#include <format>
#include <map>

namespace studio
{
using namespace ui;
using namespace winrt::Microsoft::UI::Xaml::Controls::Primitives;
using namespace winrt::Microsoft::UI::Xaml::Media::Imaging;
using namespace winrt::Windows::Storage::Streams;

namespace
{
using Clock = std::chrono::steady_clock;
constexpr std::size_t max_cached_frames = 48;
constexpr std::size_t max_cached_bytes = 16 * 1024 * 1024;
using Pose = flash::TimelinePreview::Pose;

unsigned column_number(bool button, const Pose& pose)
{
    if (!button) return pose.frame;
    return pose.button_state ? pose.button_state : pose.pressed ? 3u : pose.button ? 2u : 1u;
}
}

struct Workspace::FramePlayback
{
    struct Frame
    {
        SvgImageSource image;
        unsigned omitted;
        flash::TimelinePreview::Interaction interaction;
        std::size_t bytes;
        std::uint64_t used = 0;
    };

    FramePlayback(std::shared_ptr<const flash::Movie> document, std::optional<std::size_t> tag) :
        movie(std::move(document)), target(tag), renderer(movie, target),
        button(tag && flash::is_button_tag(movie->tags()[*tag].code)),
        count(button ? 1u : std::max(1u, flash::frame_count(*movie, target))), fps(flash::playback_fps(*movie)) {}

    Pose key() const
    {
        auto pose = requested;
        if (!nested_animation)
        {
            pose.tick = pose.frame - 1;
            pose.button_since = 0;
        }
        return pose;
    }

    bool animated() const { return count > 1 || nested_animation; }
    unsigned columns() const { return button ? 4u : count; }
    unsigned cursor() const { return column_number(button, requested); }

    std::shared_ptr<const flash::Movie> movie;
    std::optional<std::size_t> target;
    flash::TimelinePreview renderer;
    std::map<Pose, Frame> cache;
    const bool button;
    const unsigned count;
    const double fps;
    std::size_t cached_bytes = 0;
    Clock::time_point started;
    std::uint64_t revision = 0, origin = 0, displayed_tick = 0, cache_clock = 0, pressed_button = 0;
    Pose requested;
    std::optional<Pose> displayed, failed;
    std::optional<std::size_t> source;
    std::optional<Windows::Foundation::Point> pointer;
    flash::TimelinePreview::Interaction interaction;
    bool playing = true, nested_animation = false, indexed = false;
};

void Workspace::build_frame_player()
{
    frame_bar_ = Grid();
    frame_bar_.Background(brush(base));
    frame_bar_.Padding(pad(14, 2, 14, 10));
    frame_bar_.RowSpacing(4);
    row(frame_bar_);
    row(frame_bar_);

    frame_seek_ = Slider();
    frame_seek_.Minimum(1);
    frame_seek_.StepFrequency(1);
    frame_seek_.IsThumbToolTipEnabled(false);
    Automation::AutomationProperties::SetName(frame_seek_, tr(L"Position dans la timeline"));
    frame_seek_.ValueChanged([this](auto&&, const RangeBaseValueChangedEventArgs& args)
    {
        if (!refreshing_ && playback_ && std::isfinite(args.NewValue()))
            seek_frame(static_cast<unsigned>(std::lround(args.NewValue())));
    });
    frame_timeline_ = std::make_shared<FrameTimeline>([this](unsigned frame) { seek_frame(frame); });
    place(frame_bar_, frame_timeline_->panel(), 0);

    Grid transport;
    row(transport);
    row(transport);
    transport.ColumnSpacing(9);
    column(transport, 1, GridUnitType::Auto);
    column(transport, 1, GridUnitType::Auto);
    column(transport, 1, GridUnitType::Star);
    column(transport, 1, GridUnitType::Auto);
    column(transport, 1, GridUnitType::Auto);
    auto buttons = horizontal(4);
    frame_previous_ = Button();
    frame_previous_.Content(glyph(L'\uE892', 13));
    Automation::AutomationProperties::SetName(frame_previous_, tr(L"Image précédente"));
    ToolTipService::SetToolTip(frame_previous_, box_value(tr(L"Image précédente")));
    frame_previous_.Click([this](auto&&, auto&&) { if (playback_ && playback_->cursor() > 1) seek_frame(playback_->cursor() - 1); });
    frame_play_ = Button();
    update_play_icon(false);
    frame_play_.MinWidth(36);
    frame_play_.Click([this](auto&&, auto&&) { if (playback_) set_playing(!playback_->playing); });
    frame_next_ = Button();
    frame_next_.Content(glyph(L'\uE893', 13));
    Automation::AutomationProperties::SetName(frame_next_, tr(L"Image suivante"));
    ToolTipService::SetToolTip(frame_next_, box_value(tr(L"Image suivante")));
    frame_next_.Click([this](auto&&, auto&&) { if (playback_) seek_frame(playback_->cursor() + 1); });
    buttons.Children().Append(frame_previous_);
    buttons.Children().Append(frame_play_);
    buttons.Children().Append(frame_next_);
    frame_add_ = DropDownButton();
    frame_add_.Content(icon_label(L'\uE710', tr(L"Ajouter"), primary, 12));
    frame_add_.Flyout(timeline_creation_menu());
    buttons.Children().Append(frame_add_);
    frame_auto_ = ToggleButton();
    frame_auto_.Content(box_value(tr(L"Interactif")));
    ToolTipService::SetToolTip(frame_auto_, box_value(tr(L"Réagir au survol et au clic dans l’aperçu")));
    frame_auto_.Click([this](auto&&, auto&&)
    {
        if (playback_ && playback_->button)
            seek_frame(frame_auto_.IsChecked().Value() ? 0u : displayed_frame());
    });
    buttons.Children().Append(frame_auto_);
    place(transport, buttons, 0);
    frame_counter_ = label(L"", 12, secondary);
    frame_counter_.VerticalAlignment(VerticalAlignment::Center);
    place(transport, frame_counter_, 0, 1);
    place(transport, frame_seek_, 0, 2);
    frame_loop_ = CheckBox();
    frame_loop_.Content(box_value(tr(L"Boucle")));
    frame_loop_.MinWidth(60);
    frame_loop_.IsChecked(true);
    Automation::AutomationProperties::SetName(frame_loop_, tr(L"Boucle"));
    ToolTipService::SetToolTip(frame_loop_, box_value(tr(L"Boucle")));
    place(transport, frame_loop_, 0, 3);
    Button fold;
    fold.Content(glyph(L'\uE70D', 12));
    Automation::AutomationProperties::SetName(fold, tr(L"Afficher ou masquer les calques"));
    ToolTipService::SetToolTip(fold, box_value(tr(L"Afficher ou masquer les calques")));
    fold.Click([this](const auto& sender, auto&&)
    {
        auto timeline = frame_timeline_->panel();
        const auto hide = timeline.Visibility() == Visibility::Visible;
        timeline.Visibility(hide ? Visibility::Collapsed : Visibility::Visible);
        sender.template as<Button>().Content(glyph(hide ? L'\uE70E' : L'\uE70D', 12));
    });
    place(transport, fold, 0, 4);
    transport.SizeChanged([this](auto&& sender, const SizeChangedEventArgs& e)
    {
        const auto narrow = e.NewSize().Width < 525;
        const auto grid = sender.template as<Grid>();
        grid.ColumnSpacing(narrow ? 4 : 9);
        Grid::SetRow(frame_seek_, narrow ? 1 : 0);
        Grid::SetColumn(frame_seek_, narrow ? 0 : 2);
        Grid::SetColumnSpan(frame_seek_, narrow ? 5 : 1);
        frame_loop_.MinWidth(narrow ? 28 : 60);
        frame_loop_.Content(narrow ? nullptr : box_value(tr(L"Boucle")));
    });
    place(frame_bar_, transport, 1);
    frame_bar_.Visibility(Visibility::Collapsed);
    row(inspector_);
    place(inspector_, frame_bar_, 5);

    frame_timer_ = DispatcherTimer();
    frame_timer_.Tick([this](auto&&, auto&&) { tick_frames(); });

    const auto mouse = [](const Input::PointerRoutedEventArgs& event)
    {
        return event.Pointer().PointerDeviceType() == Microsoft::UI::Input::PointerDeviceType::Mouse;
    };
    const auto moved = [this, mouse](auto&&, const Input::PointerRoutedEventArgs& event)
    {
        if (!playback_ || !mouse(event))
            return;
        playback_->pointer = event.GetCurrentPoint(picture_view_).Position();
        update_preview_button();
        request_frame();
    };
    picture_view_.PointerMoved(moved);
    picture_view_.PointerEntered(moved);
    picture_view_.PointerExited([this, mouse](auto&&, const Input::PointerRoutedEventArgs& event)
    {
        if (!playback_ || !mouse(event))
            return;
        playback_->pointer.reset();
        update_preview_button();
        request_frame();
    });
    picture_view_.PointerPressed([this, mouse](auto&&, const Input::PointerRoutedEventArgs& event)
    {
        if (!playback_ || !mouse(event))
            return;
        const auto point = event.GetCurrentPoint(picture_view_);
        if (point.Properties().PointerUpdateKind() != Microsoft::UI::Input::PointerUpdateKind::LeftButtonPressed)
            return;
        playback_->pointer = point.Position();
        update_preview_button(true);
        if (playback_->pressed_button)
        {
            picture_view_.CapturePointer(event.Pointer());
            event.Handled(true);
        }
        request_frame();
    });
    picture_view_.PointerReleased([this, mouse](auto&&, const Input::PointerRoutedEventArgs& event)
    {
        if (!playback_ || !mouse(event) || !playback_->pressed_button)
            return;
        const auto point = event.GetCurrentPoint(picture_view_);
        if (point.Properties().PointerUpdateKind() != Microsoft::UI::Input::PointerUpdateKind::LeftButtonReleased)
            return;
        playback_->pressed_button = 0;
        playback_->pointer = point.Position();
        picture_view_.ReleasePointerCapture(event.Pointer());
        update_preview_button();
        request_frame();
        event.Handled(true);
    });
    picture_view_.PointerCaptureLost([this](auto&&, auto&&)
    {
        if (!playback_ || !playback_->pressed_button)
            return;
        playback_->pressed_button = 0;
        update_preview_button();
        request_frame();
    });
    picture_view_.ViewChanged([this](auto&&, auto&&)
    {
        if (playback_ && playback_->pointer)
        {
            update_preview_button();
            request_frame();
        }
    });
}

std::optional<std::size_t> Workspace::frame_target() const
{
    if (selected_ && movie_->tags()[*selected_].code == 1) return movie_->tags()[*selected_].parent;
    return selected_;
}

void Workspace::open_frame_player()
{
    if (playback_ && playback_->movie == movie_ && playback_->source == selected_)
        return;
    close_frame_player();
    const auto version = ++preview_version_;
    try
    {
        const auto target = frame_target();
        playback_ = std::make_shared<FramePlayback>(movie_, target);
        playback_->source = selected_;
        if (selected_ != target)
        {
            // ShowFrame belongs to its enclosing timeline. Skip nested sprite tags.
            unsigned number = 1;
            const auto& tags = movie_->tags();
            for (auto i = target ? *target + 1 : 0; i < *selected_; i = tags[i].next_sibling)
                if (tags[i].code == 1) ++number;
            playback_->requested.frame = std::min(number, playback_->count);
            playback_->requested.tick = playback_->requested.frame - 1;
            playback_->playing = false;
        }
        frame_timeline_->reset(movie_, playback_->count, playback_->button);
        if (audio_.Visibility() == Visibility::Visible)
        {
            audio_.Source(nullptr);
            audio_.Visibility(Visibility::Collapsed);
        }
        output_.Visibility(Visibility::Collapsed);
        hide_code();
        preview_error_.Visibility(Visibility::Collapsed);
        image_.Source(nullptr);
        picture_view_.Visibility(Visibility::Collapsed);
        progress_.Visibility(Visibility::Visible);
        progress_.IsActive(true);
        {
            const UpdatingSelection editing(refreshing_);
            frame_seek_.Maximum(playback_->columns());
            frame_seek_.Value(playback_->cursor());
        }
        frame_seek_.IsEnabled(playback_->columns() > 1);
        frame_add_.Visibility(playback_->button ? Visibility::Collapsed : Visibility::Visible);
        frame_auto_.Visibility(playback_->button ? Visibility::Visible : Visibility::Collapsed);
        frame_auto_.IsChecked(true);
        frame_play_.IsEnabled(playback_->count > 1);
        update_play_icon(playback_->count > 1 && playback_->playing);
        frame_loop_.IsEnabled(playback_->count > 1);
        frame_loop_.Visibility(playback_->button ? Visibility::Collapsed : Visibility::Visible);
        frame_previous_.IsEnabled(playback_->cursor() > 1);
        frame_next_.IsEnabled(playback_->cursor() < playback_->columns());
        frame_counter_.Text(std::format(L"{} / {}", playback_->cursor(), playback_->columns()));
        const auto milliseconds = std::clamp(1000.0 / playback_->fps * 0.8, 8.0, 30.0);
        frame_timer_.Interval(std::chrono::duration_cast<Windows::Foundation::TimeSpan>(std::chrono::duration<double, std::milli>(milliseconds)));
        request_frame();
    }
    catch (const hresult_error& error) { preview_problem(version, error.message()); }
    catch (const std::exception& error) { preview_problem(version, widen(error.what())); }
}

void Workspace::close_frame_player()
{
    if (playback_)
    {
        frame_timer_.Stop();
        playback_.reset();
        frame_timeline_->reset();
        picture_view_.ReleasePointerCaptures();
    }
}

void Workspace::update_play_icon(bool playing)
{
    const auto caption = playing ? L"Pause" : tr(L"Lire");
    frame_play_.Content(glyph(playing ? L'\uE769' : L'\uE768', 14));
    Automation::AutomationProperties::SetName(frame_play_, caption);
    ToolTipService::SetToolTip(frame_play_, box_value(caption));
}

void Workspace::set_playing(bool playing)
{
    auto& playback = *playback_;
    if (playing && !playback.animated())
        return;
    playback.playing = playing;
    update_play_icon(playing);
    if (playing)
    {
        playback.failed.reset();
        if (playback.count > 1 && !frame_loop_.IsChecked().Value() && playback.requested.frame == playback.count)
        {
            playback.requested.frame = 1;
            playback.requested.tick = 0;
            playback.requested.button_since = 0;
        }
        playback.origin = playback.requested.tick;
        playback.started = Clock::now();
        frame_timer_.Start();
        request_frame();
    }
    else
    {
        frame_timer_.Stop();
        if (const auto& visible = playback.displayed)
        {
            playback.requested.frame = visible->frame;
            playback.requested.tick = playback.displayed_tick;
            playback.requested.button_since = std::min(playback.requested.button_since, playback.displayed_tick);
        }
        ++playback.revision;
        request_frame();
    }
}

void Workspace::tick_frames()
{
    if (!playback_ || !playback_->playing)
        return;
    auto& playback = *playback_;
    const auto elapsed = std::chrono::duration<double>(Clock::now() - playback.started).count();
    auto tick = playback.origin + static_cast<std::uint64_t>(elapsed * playback.fps);
    if (playback.count > 1 && tick / playback.count != playback.origin / playback.count && !frame_loop_.IsChecked().Value())
    {
        playback.playing = false;
        tick = playback.origin - playback.origin % playback.count + playback.count - 1;
        frame_timer_.Stop();
        update_play_icon(false);
    }
    playback.requested.frame = 1 + static_cast<unsigned>(tick % playback.count);
    playback.requested.tick = tick;
    request_frame();
}

void Workspace::seek_frame(unsigned frame)
{
    if (!playback_)
        return;
    auto& playback = *playback_;
    ++playback.revision;
    playback.failed.reset();
    if (playback.button)
    {
        playback.requested.button_state = std::min(frame, 4u);
        playback.requested.button = playback.pressed_button = 0;
        playback.requested.pressed = false;
        playback.requested.tick = playback.origin = 0;
        playback.started = Clock::now();
        frame_auto_.IsChecked(!frame);
        if (!frame) update_preview_button();
    }
    else
    {
        playback.playing = false;
        frame_timer_.Stop();
        update_play_icon(false);
        playback.requested.frame = std::clamp(frame, 1u, playback.count);
        playback.requested.tick = playback.requested.frame - 1;
    }
    playback.requested.button_since = 0;
    {
        const UpdatingSelection editing(refreshing_);
        frame_seek_.Value(playback.cursor());
    }
    frame_timeline_->move(playback.cursor(), true);
    frame_previous_.IsEnabled(playback.cursor() > 1);
    frame_next_.IsEnabled(playback.cursor() < playback.columns());
    request_frame();
}

unsigned Workspace::displayed_frame() const
{
    return playback_ && playback_->displayed ? column_number(playback_->button, *playback_->displayed) : 1u;
}

void Workspace::update_preview_button(bool press)
{
    auto& playback = *playback_;
    if (playback.requested.button_state) return;
    std::uint64_t button = 0;
    if (playback.pointer && playback.interaction.hits)
    {
        const auto p = picture_view_.TransformToVisual(image_).TransformPoint(*playback.pointer);
        const auto width = image_.ActualWidth(), height = image_.ActualHeight();
        const auto aspect = playback.interaction.aspect_ratio;
        const auto content_width = std::min(width, height * aspect), content_height = std::min(height, width / aspect);
        if (content_width > 0 && content_height > 0)
            button = playback.interaction.button_at((p.X - (width - content_width) / 2) / content_width,
                (p.Y - (height - content_height) / 2) / content_height);
    }
    if (press)
        playback.pressed_button = button;
    const bool pressed = button && playback.pressed_button == button;
    auto& pose = playback.requested;
    if (pose.button != button || pose.pressed != pressed)
    {
        pose.button = button;
        pose.pressed = pressed;
        pose.button_since = button ? pose.tick : 0;
    }
}

void Workspace::request_frame()
{
    if (closed_ || !playback_)
        return;
    auto& playback = *playback_;
    const auto pose = playback.key();
    if (pose == playback.displayed || playback.failed == pose)
        return;
    if (playback.cache.contains(pose))
        show_frame(playback, pose);
    else if (!frame_work_running_)
    {
        frame_work_running_ = true;
        load_frame(playback_, pose, playback.revision);
    }
}

void Workspace::show_frame(FramePlayback& playback, const Pose& pose)
{
    auto& data = playback.cache.at(pose);
    const auto first = !playback.displayed;
    const auto frame = column_number(playback.button, pose);
    const auto frame_changed = first || displayed_frame() != frame;
    data.used = ++playback.cache_clock;
    image_.Source(data.image);
    playback.interaction = data.interaction;
    const auto was_animated = playback.animated();
    playback.nested_animation = data.interaction.nested_animation || (playback.count > 1 && playback.nested_animation);
    playback.displayed_tick = playback.nested_animation ? pose.tick : playback.requested.tick;
    playback.displayed = pose;
    picture_view_.Visibility(Visibility::Visible);
    if (first)
        picture_view_.ChangeView(0.0, 0.0, 1.0f, true);
    if (first || was_animated != playback.animated())
    {
        frame_play_.IsEnabled(playback.animated());
        update_play_icon(playback.animated() && playback.playing);
    }
    if (playback.animated() && playback.playing && !frame_timer_.IsEnabled())
    {
        playback.origin = playback.requested.tick;
        playback.started = Clock::now();
        frame_timer_.Start();
    }
    else if (!playback.animated() && frame_timer_.IsEnabled())
        frame_timer_.Stop();
    preview_error_.Visibility(Visibility::Collapsed);
    progress_.IsActive(false);
    progress_.Visibility(Visibility::Collapsed);
    if (frame_changed)
        frame_counter_.Text(playback.button ? std::wstring(FrameTimeline::state_name(frame)) :
            std::format(L"{} / {}", frame, playback.count));
    detail_meta_.Text(format_message(L"{:g} i/s{}", playback.fps,
        data.omitted ? format_message(L"  ·  {} éléments ou effets omis", data.omitted) : L""));
    if (frame_changed && (playback.playing || playback.cursor() == frame))
    {
        const UpdatingSelection editing(refreshing_);
        frame_timeline_->move(frame);
        frame_seek_.Value(frame);
        frame_previous_.IsEnabled(frame > 1);
        frame_next_.IsEnabled(frame < playback.columns());
    }
    const auto before = playback.requested;
    update_preview_button();
    if (before.button != playback.requested.button || before.pressed != playback.requested.pressed)
    {
        const auto weak = weak_from_this();
        frame_bar_.DispatcherQueue().TryEnqueue([weak]
        {
            if (const auto owner = weak.lock()) owner->request_frame();
        });
    }
}

fire_and_forget Workspace::load_frame(std::shared_ptr<FramePlayback> playback, Pose pose, std::uint64_t revision)
{
    const auto lifetime = shared_from_this();
    const apartment_context ui;
    std::wstring failure;
    bool viewport_changed = false;
    const auto still_wanted = [&]
    {
        return !closed_ && playback_ == playback && playback->revision == revision;
    };
    try
    {
        const bool index = !playback->indexed;
        co_await resume_background();
        std::vector<flash::timeline::Track> tracks;
        std::wstring track_error;
        if (index)
        {
            try { tracks = flash::timeline::tracks(*playback->movie, playback->target); }
            catch (const std::exception& error) { track_error = widen(error.what()); }
        }
        std::optional<flash::TimelinePreview::Frame> result;
        try
        {
            result = playback->renderer.render(pose);
            viewport_changed = result->picture.viewport_changed;
        }
        catch (const std::exception& error) { failure = widen(error.what()); }
        co_await ui;
        if (index && !closed_ && playback_ == playback)
        {
            playback->indexed = true;
            frame_timeline_->populate(std::move(tracks));
            if (!track_error.empty()) status(localized_error(track_error), true);
        }
        if (result && still_wanted())
        {
            InMemoryRandomAccessStream stream;
            DataWriter writer(stream);
            writer.WriteBytes(result->picture.image.bytes);
            co_await writer.StoreAsync();
            writer.DetachStream();
            stream.Seek(0);
            SvgImageSource picture;
            if (co_await picture.SetSourceAsync(stream) != SvgImageSourceLoadStatus::Success)
                throw hresult_error(E_FAIL, tr(L"Impossible d’afficher cette image du sprite."));
            if (still_wanted())
            {
                const auto bytes = result->picture.image.bytes.size();
                if (viewport_changed)
                {
                    playback->cache.clear();
                    playback->cached_bytes = 0;
                }
                viewport_changed = false;
                while (!playback->cache.empty() && (playback->cache.size() >= max_cached_frames ||
                    bytes + playback->cached_bytes > max_cached_bytes))
                {
                    const auto oldest = std::ranges::min_element(playback->cache, {}, [](const auto& entry) { return entry.second.used; });
                    playback->cached_bytes -= oldest->second.bytes;
                    playback->cache.erase(oldest);
                }
                const auto inserted = playback->cache.try_emplace(pose, FramePlayback::Frame{picture, result->picture.omitted,
                    std::move(result->interaction), bytes, ++playback->cache_clock}).second;
                if (inserted)
                    playback->cached_bytes += bytes;
                const auto wanted = playback->key();
                if (wanted == pose || (playback->playing && pose.button == wanted.button && pose.pressed == wanted.pressed &&
                    pose.button_since == wanted.button_since && wanted != playback->displayed))
                    show_frame(*playback, pose);
            }
        }
    }
    catch (const hresult_error& error) { failure = error.message(); }
    catch (const std::exception& error) { failure = widen(error.what()); }
    if (GetCurrentThreadId() != ui_thread_ || closed_)
        co_return;
    frame_work_running_ = false;
    if (playback_ == playback && viewport_changed)
    {
        playback->cache.clear();
        playback->cached_bytes = 0;
    }
    if (!failure.empty() && still_wanted() && playback->key() == pose)
    {
        playback->playing = false;
        frame_timer_.Stop();
        update_play_icon(false);
        playback->failed = pose;
        preview_problem(preview_version_, failure);
    }
    request_frame();
}
}
