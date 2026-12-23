#include "UiStyle.hpp"
#include "ResourceIds.h"
#include <winrt/Microsoft.UI.Dispatching.h>
#include <winrt/Microsoft.UI.Xaml.Automation.h>
#include <winrt/Windows.UI.ViewManagement.h>
#include <winrt/Windows.Storage.Streams.h>
#include <algorithm>
#include <cmath>
#undef GetCurrentTime
#include <winrt/Microsoft.UI.Xaml.Media.Animation.h>
#include <format>

namespace studio
{
using namespace ui;
using namespace Microsoft::UI::Xaml::Input;
using namespace Microsoft::UI::Xaml::Media::Imaging;
using namespace Windows::Storage::Streams;

namespace
{
flash::ByteView embedded(int id)
{
    const auto module = GetModuleHandleW(nullptr);
    const auto resource = FindResourceW(module, MAKEINTRESOURCEW(id), RT_RCDATA);
    const auto handle = resource ? LoadResource(module, resource) : nullptr;
    const auto* data = static_cast<const std::uint8_t*>(handle ? LockResource(handle) : nullptr);
    if (!data) throw std::runtime_error("Missing tour resource");
    return {data, SizeofResource(module, resource)};
}

fire_and_forget load_gesture(BitmapImage image, int id)
{
    try
    {
        const auto bytes = embedded(id);
        InMemoryRandomAccessStream stream;
        DataWriter writer(stream);
        writer.WriteBytes(array_view(bytes.data(), bytes.data()+bytes.size()));
        co_await writer.StoreAsync();
        writer.DetachStream();
        stream.Seek(0);
        co_await image.SetSourceAsync(stream);
    }
    catch (...) { load_logo(image); }
}

void position(const FrameworkElement& child, double x, double y)
{
    Canvas::SetLeft(child, x);
    Canvas::SetTop(child, y);
}

void box(const Border& item, double x, double y, double w, double h)
{
    position(item,x,y);
    item.Width((std::max)(0.,w));
    item.Height((std::max)(0.,h));
}
}

// The guide only operates on temporary in-memory movies. Its overlay remains
// in the same XAML tree, so target bounds follow DPI and layout changes.
struct Workspace::Guide : std::enable_shared_from_this<Guide>
{
    Workspace& app;
    const std::optional<std::size_t> original;
    const bool pane_open;
    const bool motion = Windows::UI::ViewManagement::UISettings().AnimationsEnabled();
    Canvas overlay;
    std::array<Border,4> shade;
    Border outline, bubble, tail;
    Button previous, skip, next;
    TextBlock count, title, description;
    ProgressBar progress;
    Image robot;
    CompositeTransform pose;
    Microsoft::UI::Xaml::Media::Animation::Storyboard flight{nullptr};
    double robot_x = 0, robot_y = 0;
    bool placed = false;
    BitmapImage point, raise;
    std::size_t current = 0;
    struct Step
    {
        FrameworkElement target;
        const wchar_t* name;
        const wchar_t* text;
        int example = -1;
        Mode mode = Mode::resources;
    };
    std::vector<Step> steps;

    explicit Guide(Workspace& w) : app(w), original(w.active_document_),
        pane_open(w.folder_pane_.IsPaneOpen())
    {
        steps = {
            {w.open_, L"Bienvenue dans Flash Studio", L"Je vais te montrer les outils sur deux exemples. Pour tes fichiers, clique sur Ouvrir ou dépose un SWF ici. Si tu choisis la lecture seule, tu pourras toujours explorer son contenu."},
            {w.mode_tabs_[0], L"Explore ma bibliothèque", L"Je suis fait de formes et de clips. Choisis une catégorie, puis une vignette pour voir son contenu. Les accolades indiquent un script lié.", 0},
            {w.create_, L"Ajoute une ressource", L"Ce menu permet d’importer des images, du son ou des données et de créer des formes et des clips. Tu pourras ensuite les placer sur la scène.", 0},
            {w.mode_tabs_[1], L"Anime la scène", L"Voici la scène de mon animation. Lance la lecture ou avance image par image. Dans l’éditeur de scène, tu peux déplacer une instance et lui donner un nom.", 0, Mode::stage},
            {w.mode_tabs_[2], L"Du jeu au code", L"J’ai ouvert Orbit Hop. Déplie un package pour lire une classe. Clique dans une fonction puis sur Instructions pour retrouver son P-code.", 1, Mode::scripts},
            {w.global_search_, L"Cherche dans plusieurs SWF", L"Ctrl + Maj + F recherche du texte dans les fichiers ouverts. Choisis ActionScript pour le code AS2 et AS3. Dans un script, Maj + F12 retrouve les utilisations du nom sous le curseur.", 1, Mode::scripts},
            {w.mode_tabs_[3], L"Inspecte les tags", L"Ici, tu peux parcourir la structure du SWF. Choisis un tag pour examiner ses propriétés et ses octets dans la vue Hex.", 0, Mode::tags},
            {w.export_, L"De la scène au navigateur", L"Choisis une ressource ou exporte tout le projet. Pour le Web, choisis HTML5 puis WebAssembly ou JavaScript. Tu peux suivre la progression dans Compilations.", 0, Mode::resources},
            {w.save_, L"À toi de jouer !", L"Ctrl + S enregistre le SWF actif. Ctrl + Maj + S crée une copie. Je vais fermer mes exemples. Tu me retrouveras dans Paramètres, puis Visite guidée.", 0}
        };
    }

    void start()
    {
        app.folder_pane_.IsPaneOpen(false);
        overlay.Background(SolidColorBrush(Windows::UI::Color{0,0,0,0}));
        Grid::SetRowSpan(overlay,4);
        overlay.TabFocusNavigation(KeyboardNavigationMode::Cycle);
        auto dim = SolidColorBrush(Windows::UI::Color{125,4,10,23});
        for (auto& mask : shade)
        {
            mask.Background(dim);
            overlay.Children().Append(mask);
        }
        outline.BorderBrush(brush(accent));
        outline.BorderThickness(pad(2));
        outline.CornerRadius({10,10,10,10});
        overlay.Children().Append(outline);
        point.AutoPlay(motion);
        raise.AutoPlay(motion);
        load_gesture(point, FLASH_STUDIO_POINT);
        load_gesture(raise, FLASH_STUDIO_RAISE);
        robot.RenderTransformOrigin({.5,.5});
        robot.RenderTransform(pose);
        Automation::AutomationProperties::SetName(robot, tr(L"Le robot du studio"));
        overlay.Children().Append(robot);

        bubble.Background(brush(panel));
        bubble.BorderBrush(brush(stroke));
        bubble.BorderThickness(pad(1));
        bubble.Padding(pad(20,17,20,17));
        bubble.CornerRadius({17,17,17,17});
        StackPanel copy;
        copy.Spacing(10);
        count = label(L"", 12, accent, true);
        copy.Children().Append(count);
        progress.Maximum(static_cast<double>(steps.size()));
        progress.Foreground(brush(accent));
        copy.Children().Append(progress);
        title = label(L"", 21, primary, true);
        title.TextWrapping(TextWrapping::Wrap);
        copy.Children().Append(title);
        description = label(L"", 14, primary);
        description.TextWrapping(TextWrapping::Wrap);
        description.TextTrimming(TextTrimming::None);
        description.LineHeight(21);
        copy.Children().Append(description);
        Grid controls;
        controls.Margin(pad(0,6,0,0));
        controls.ColumnSpacing(7);
        column(controls,1,GridUnitType::Star);
        column(controls,1,GridUnitType::Auto);
        column(controls,1,GridUnitType::Auto);
        skip.Content(box_value(tr(L"Passer")));
        skip.Background(SolidColorBrush(Windows::UI::Color{0,0,0,0}));
        skip.BorderThickness(pad(0));
        skip.Foreground(brush(secondary));
        skip.Padding(pad(4));
        skip.HorizontalAlignment(HorizontalAlignment::Left);
        previous.Content(glyph(L'\uE76B', 14));
        previous.Padding(pad(10,8,10,8));
        Automation::AutomationProperties::SetName(previous, tr(L"Précédent"));
        ToolTipService::SetToolTip(previous, box_value(tr(L"Précédent")));
        next.Background(brush(accent));
        next.Foreground(brush(on_accent));
        next.MinWidth(96);
        place(controls,skip,0);
        place(controls,previous,0,1);
        place(controls,next,0,2);
        copy.Children().Append(controls);
        bubble.Child(copy);
        overlay.Children().Append(bubble);
        tail.Width(16);
        tail.Height(16);
        tail.Background(brush(panel));
        tail.RenderTransformOrigin({.5,.5});
        RotateTransform rotate;
        rotate.Angle(45);
        tail.RenderTransform(rotate);
        overlay.Children().Append(tail);

        auto weak = weak_from_this();
        skip.Click([weak](auto&&, auto&&) { if (auto g = weak.lock()) g->finish(); });
        previous.Click([weak](auto&&, auto&&) { if (auto g = weak.lock(); g && g->current) g->go(g->current-1); });
        next.Click([weak](auto&&, auto&&) { if (auto g = weak.lock()) g->go(g->current+1); });
        overlay.KeyDown([weak](auto&&, const KeyRoutedEventArgs& e)
        {
            using Windows::System::VirtualKey;
            auto self = weak.lock();
            if (!self) return;
            if (e.Key() == VirtualKey::Escape) self->finish();
            else if (e.Key() == VirtualKey::Right) self->go(self->current+1);
            else if (e.Key() == VirtualKey::Left && self->current) self->go(self->current-1);
            else return;
            e.Handled(true);
        });
        overlay.SizeChanged([weak](auto&&, auto&&) { if (auto g = weak.lock()) g->arrange(); });
        bubble.SizeChanged([weak](auto&&, auto&&) { if (auto g = weak.lock()) g->arrange(); });
        app.root_.Children().Append(overlay);
        go(0);
    }

    void move_robot(double x, double y)
    {
        using namespace Microsoft::UI::Xaml::Media::Animation;
        if (placed && x == robot_x && y == robot_y) return;
        // Start at the current animated position even when steps change mid-flight.
        const auto dx = robot_x + pose.TranslateX() - x;
        const auto dy = robot_y + pose.TranslateY() - y;
        const auto distance = std::hypot(dx, dy);
        if (flight) { flight.Stop(); flight = nullptr; }
        position(robot, x, y);
        robot_x = x;
        robot_y = y;
        if (placed && motion && distance > 1)
        {
            flight = Storyboard();
            const auto duration = std::chrono::milliseconds(static_cast<int>(std::clamp(210. + distance * .24, 230., 520.)));
            const auto slide = [&](const wchar_t* property, double offset)
            {
                DoubleAnimation move;
                move.From(offset);
                move.To(0.);
                move.Duration(DurationHelper::FromTimeSpan(duration));
                CubicEase ease;
                ease.EasingMode(EasingMode::EaseInOut);
                move.EasingFunction(ease);
                Storyboard::SetTarget(move, pose);
                Storyboard::SetTargetProperty(move, property);
                flight.Children().Append(move);
            };
            slide(L"TranslateX", dx);
            slide(L"TranslateY", dy);
            flight.FillBehavior(FillBehavior::Stop);
            flight.Begin();
        }
        placed = true;
    }

    void arrange()
    {
        if (app.closed_ || app.guide_.get() != this) return;
        const double w = overlay.ActualWidth(), h = overlay.ActualHeight();
        if (w < 1 || h < 1) return;
        const auto& target = steps[current].target;
        const auto xy = target.TransformToVisual(overlay).TransformPoint({0,0});
        const double x = std::clamp(xy.X - 4.,0.,w), y = std::clamp(xy.Y - 4.,0.,h);
        const double r = std::clamp(xy.X + target.ActualWidth()+4.,x,w);
        const double b = std::clamp(xy.Y + target.ActualHeight()+4.,y,h);
        box(shade[0],0,0,w,y);
        box(shade[1],0,b,w,h-b);
        box(shade[2],0,y,x,b-y);
        box(shade[3],r,y,w-r,b-y);
        box(outline,x,y,r-x,b-y);

        const bool side = x < 100 && y > 85;
        const bool mirror = !side && (x+r) > w;
        const bool compact = w < 620 || (!side && std::max(x, w-r) < 430);
        const auto size = compact ? 122. : 195.;
        const auto width = compact ? std::max(240., std::min(w-26.,376.)) : 376.;
        bubble.Width(width);
        const double height = bubble.ActualHeight() > 0 ? bubble.ActualHeight() : 250.;
        const auto mid = (r+x)/2;
        const double rx = side ? r-20 : std::clamp(mid-(mirror ? .8 : .2)*size,0.,std::max(0.,w-size));
        const double ry = side ? std::max(0.,(y+b)/2-size*.51) : std::max(0.,b-22);
        robot.Width(size);
        robot.Height(size*.853);
        const auto& gesture = side ? point : raise;
        if (robot.Source() != gesture) robot.Source(gesture);
        pose.ScaleX(mirror ? -1 : 1);
        move_robot(rx, ry);

        const double left = compact ? (w-width)/2 : std::clamp(mirror ? rx-width+14 : rx+size-12,12.,w-width-12);
        const double top = std::max(6., std::min(h-height-10, compact ? ry+size*.87 : std::max(ry-10,94.)));
        position(bubble,left,top);
        if (compact)
            position(tail,std::clamp(rx+size*.5,left+22,left+width-30),top-7);
        else
            position(tail,mirror ? left+width-9 : left-7,top+std::clamp(ry+size*.37-top,22.,std::max(22.,height-34)));
    }

    std::vector<std::shared_ptr<const flash::Movie>> samples;

    void go(std::size_t index)
    {
        if (app.closed_ || app.guide_.get() != this) return;
        if (index >= steps.size()) return finish();
        try
        {
            current = index;
            const auto& step = steps[current];
            if (step.example >= 0)
            {
                const auto sample = static_cast<std::size_t>(step.example);
                while (samples.size() <= sample)
                {
                    const bool first = samples.empty();
                    auto movie = std::make_shared<const flash::Movie>(flash::Movie::parse(
                        embedded(first ? FLASH_STUDIO_EXAMPLE : FLASH_STUDIO_SCRIPT_EXAMPLE)));
                    samples.push_back(movie);
                    app.add_document({},movie,app.index_rows(*movie),{},false,
                        first ? L"Studio-Robot.swf" : L"OrbitHop.swf");
                }
                const auto tab = std::ranges::find(app.documents_, samples[sample], &OpenDocument::movie);
                if (tab == app.documents_.end()) return finish();
                app.activate_document(static_cast<std::size_t>(tab - app.documents_.begin()));
                if (app.mode_ != step.mode) app.switch_mode(step.mode);
                if (step.mode == Mode::scripts && app.movie_->document_class())
                    app.open_script_target({{}, {}, widen(*app.movie_->document_class()), {}, {}, View::source});
            }
            app.status(tr(L"Visite guidée"));
            title.Text(tr(step.name));
            description.Text(tr(step.text));
            count.Text(std::format(L"{}    ·    {:02} / {:02}",tr(L"Visite guidée"),index+1,steps.size()));
            progress.Value(static_cast<double>(index+1));
            previous.IsEnabled(index != 0);
            next.Content(box_value(tr(index == 0 ? L"Commencer" : index+1 == steps.size() ? L"Terminer" : L"Suivant")));
            app.root_.UpdateLayout();
            arrange();
            reveal(bubble);
            next.Focus(FocusState::Programmatic);
            app.root_.DispatcherQueue().TryEnqueue([weak=weak_from_this()] { if (auto g=weak.lock()) g->arrange(); });
        }
        catch (const hresult_error& e) { finish(); app.status(e.message(),true); }
        catch (const std::exception& e) { finish(); app.status(widen(e.what()),true); }
    }

    void finish()
    {
        const auto lifetime = shared_from_this();
        if (app.guide_.get()!=this) return;
        if (flight) flight.Stop();
        uint32_t i{};
        if (app.root_.Children().IndexOf(overlay,i)) app.root_.Children().RemoveAt(i);
        if (original) app.activate_document(*original);
        for (auto sample = samples.rbegin(); sample != samples.rend(); ++sample)
        {
            const auto it = std::ranges::find(app.documents_, *sample, &OpenDocument::movie);
            if (it != app.documents_.end() && !it->dirty)
                app.close_document(static_cast<std::size_t>(it-app.documents_.begin()));
        }
        app.folder_pane_.IsPaneOpen(pane_open);
        app.guide_.reset();
        app.status(tr(L"Visite guidée terminée"));
    }
};

void Workspace::end_guide()
{
    if (guide_) guide_->finish();
}

void Workspace::show_guide(bool first_run)
{
    if (closed_ || busy_ || source_session_ || source_preparing_ || guide_ || close_prompt_ || global_search_open_)
        return;
    try
    {
        const auto flag = settings_path(L"guide-seen-1");
        if (first_run && std::filesystem::exists(flag)) return;
        auto guide = std::make_shared<Guide>(*this);
        guide_ = guide;
        guide->start();
        if (first_run && guide_)
        {
            std::filesystem::create_directories(flag.parent_path());
            flash::write_text(flag,"1");
        }
    }
    catch (const hresult_error& e) { if (guide_) guide_->finish(); status(e.message(),true); }
    catch (const std::exception& e) { if (guide_) guide_->finish(); status(widen(e.what()),true); }
}
}
