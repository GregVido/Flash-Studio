#include "UiStyle.hpp"

#undef GetCurrentTime
#include <winrt/Microsoft.UI.Xaml.Media.Animation.h>
#include <winrt/Windows.UI.ViewManagement.h>
#include <algorithm>
#include <cmath>
#include <cstring>
#include <random>

namespace studio::ui
{
namespace
{
using namespace Microsoft::UI::Xaml::Media::Animation;
using namespace Windows::UI::ViewManagement;

// Two textures, built off the UI thread. Only the disc rotates; the distant
// stars stay fixed, and the compositor handles every frame after upload.
struct Sky
{
    static constexpr int side = 1280, height = side * 5 / 8;
    std::vector<uint32_t> stars, disc;
    std::minstd_rand random{4987};

    float unit() { return static_cast<float>(random()) / random.max(); }

    static unsigned blend(unsigned a, unsigned b, float weight)
    {
        weight = std::clamp(weight, 0.f, 1.f);
        const auto channel = [&](unsigned shift)
        {
            return static_cast<unsigned>(((a >> shift) & 255) * (1-weight) + ((b >> shift) & 255) * weight) << shift;
        };
        return channel(16) | channel(8) | channel(0);
    }

    static uint32_t pixel(unsigned rgb, float opacity)
    {
        const auto a = static_cast<unsigned>(std::clamp(opacity, 0.f, 1.f) * 255 + .5f);
        const auto channel = [&](unsigned shift) { return (((rgb >> shift) & 255) * a / 255) << shift; };
        return (a << 24) | channel(16) | channel(8) | channel(0);
    }

    static void sparkle(std::vector<uint32_t>& image, int x, int y, unsigned tint, float size)
    {
        const int radius = size > .97f ? 8 : size > .88f ? 3 : 1;
        const float strength = .17f + .81f * size * size;
        for (int j = -radius; j <= radius; ++j)
            for (int i = -radius; i <= radius; ++i)
            {
                const int d = i*i + j*j;
                float glow = 1.f / (1 + d * (radius == 1 ? 5.f : 1.4f));
                if (radius == 8 && (!i || !j)) glow += .42f * (1 - std::abs(i+j)/8.f);
                auto& dst = image[(y+j)*side + x+i];
                const auto dot = pixel(tint, strength * glow);
                if ((dot >> 24) > (dst >> 24)) dst = dot;
            }
    }

    void render(bool light, const std::atomic_uint& revision, unsigned ticket)
    {
        const unsigned warm = light ? 0xEE7433 : 0xFF8038;
        const unsigned cool = light ? 0x7955C2 : 0x9A7EF2;
        const unsigned bright = light ? 0xFFBD5D : 0xFFF6D6;

        // Multi-scale noise breaks up the arms into clouds and dust lanes.
        std::vector<float> noise(256*256);
        for (auto& sample : noise) sample = unit() - .5f;
        const auto cloud = [&](float x, float y)
        {
            const int i = static_cast<int>(x), j = static_cast<int>(y);
            const auto at = [&](int u, int v) { return noise[(v & 255) * 256 + (u & 255)]; };
            const auto mix = [](float a, float b, float t) { return a + (b-a)*t*t*(3-2*t); };
            return mix(mix(at(i,j), at(i+1,j), x-i), mix(at(i,j+1), at(i+1,j+1), x-i), y-j);
        };
        stars.resize(side * height);
        for (int y = 0; y < height; ++y)
        {
            if (revision != ticket) return;
            for (int x = 0; x < side; ++x)
            {
                const float u = x / float(side), v = y / float(height);
                const float clouds = cloud(x*.008f,y*.008f) + .43f*cloud(x*.025f,y*.025f);
                const float rim = (1-u)*(1-u);
                const float band = v - 1 + .68f*u + .14f*clouds;
                const float glow = rim*(.04f + .18f/(1 + 38*band*band))*(.8f + clouds);
                stars[y*side+x] = pixel(blend(cool, warm, .4f + band*2 + clouds*.4f), glow);
            }
        }
        for (int i = 0; i < 1500; ++i)
        {
            const int x = 9 + random() % (side - 18), y = 9 + random() % (height - 18);
            const auto star = i % 3 ? (light ? cool : 0xD3C7FF) : (light ? warm : 0xFFD49D);
            sparkle(stars, x, y, star, unit() * (i % 5 ? .82f : 1.f));
        }

        constexpr int half = side / 2;
        disc.resize(side*side);
        for (int y = 0; y < side; ++y)
        {
            if (revision != ticket) return;
            for (int x = 0; x < side; ++x)
            {
                const float u = (x-half) / float(half), v = (y-half) / float(half);
                const float r = std::sqrt(u*u + v*v);
                if (r >= 1) continue;
                float dust = 0;
                for (float scale = .012f, gain = 1; scale < .8f; scale *= 2, gain *= .67f)
                    dust += cloud(x*scale, y*scale) * gain;
                const float angle = std::atan2(v,u) - 3.2f * std::log(.085f + r) + dust*.42f;
                const float arm = .5f + .5f * std::cos(2*angle + .34f*std::sin(3*angle + r*6));
                const float lane = arm*arm*arm;
                const float core = 1 / (1 + 135*r*r);
                const float nucleus = 1 / (1 + 1600*r*r);
                const float falloff = (1-r)*(1-r);
                const float veil = .5f + .5f*std::sin(7*angle + dust);
                const float cloudLight = falloff * (.19f + lane*.80f + .22f*veil) * (.77f + dust*.85f);
                const auto tint = blend(cool, warm, .04f + lane*.98f + core*1.35f + dust*.19f);
                const auto hue = blend(tint, bright, core*core*.75f + nucleus*.9f + lane*cloudLight*.36f);
                disc[y*side+x] = pixel(hue, .86f*core + .36f*nucleus + cloudLight);
            }
        }
        for (int i = 0; i < 26000; ++i)
        {
            const int x = 9 + random() % (side - 18), y = 9 + random() % (side - 18);
            const float density = (disc[y*side+x] >> 24) / 255.f;
            if (density > .015f && unit() < density * 2.2f)
                sparkle(disc, x, y, unit() > .28f ? bright : 0xDDD9FF, unit() * std::min(1.f, density*2.7f + .41f));
        }
    }
};

Image texture(const std::vector<uint32_t>& pixels)
{
    Imaging::WriteableBitmap bitmap(Sky::side, static_cast<int>(pixels.size() / Sky::side));
    std::memcpy(bitmap.PixelBuffer().data(), pixels.data(), pixels.size() * sizeof(uint32_t));
    bitmap.Invalidate();
    Image image;
    image.Source(bitmap);
    image.Stretch(Stretch::Fill);
    return image;
}

void arrange(const Canvas& sky)
{
    const double w = sky.ActualWidth(), h = sky.ActualHeight();
    RectangleGeometry clip;
    clip.Rect({0, 0, static_cast<float>(w), static_cast<float>(h)});
    sky.Clip(clip);
    if (sky.Children().Size() != 2) return;
    auto stars = sky.Children().GetAt(0).as<Image>();
    stars.Width(w);
    stars.Height(h);
    auto disc = sky.Children().GetAt(1).as<Grid>();
    const double size = std::min(w * 1.25, std::max(w * .85, h * 1.65));
    disc.Width(size);
    disc.Height(size);
    Canvas::SetLeft(disc, std::min(w*.96, w*.735 + 209) - size*.5);
    Canvas::SetTop(disc, h*.39 - size*.5);
}

struct Galaxy : std::enable_shared_from_this<Galaxy>
{
    weak_ref<Canvas> surface;
    Storyboard motion{nullptr};
    std::atomic_uint revision{0};

    void stop()
    {
        ++revision;
        if (motion) motion.Stop();
        motion = nullptr;
        if (auto sky = surface.get()) sky.Children().Clear();
    }

    fire_and_forget show(bool light)
    {
        auto lifetime = shared_from_this();
        const auto ticket = revision.load();
        const apartment_context ui;
        try
        {
            Sky data;
            co_await resume_background();
            data.render(light, revision, ticket);
            co_await ui;
            auto sky = surface.get();
            if (!sky || revision != ticket) co_return;
            auto stars = texture(data.stars);
            stars.Opacity(light ? .45 : .78);
            sky.Children().Append(stars);
            Grid plane;
            plane.RenderTransformOrigin({.5f,.5f});
            CompositeTransform tilt;
            tilt.ScaleY(.56);
            tilt.Rotation(-29);
            plane.RenderTransform(tilt);
            auto disc = texture(data.disc);
            disc.Opacity(light ? .60 : .90);
            disc.RenderTransformOrigin({.5f,.5f});
            RotateTransform spin;
            disc.RenderTransform(spin);
            plane.Children().Append(disc);
            sky.Children().Append(plane);
            arrange(sky);
            if (!UISettings().AnimationsEnabled()) co_return;
            DoubleAnimation rotation;
            rotation.From(0.0);
            rotation.To(360.0);
            rotation.Duration(DurationHelper::FromTimeSpan(std::chrono::seconds(135)));
            rotation.RepeatBehavior(RepeatBehaviorHelper::Forever());
            Storyboard::SetTarget(rotation, spin);
            Storyboard::SetTargetProperty(rotation, L"Angle");
            motion = Storyboard();
            motion.Children().Append(rotation);
            DoubleAnimation fade;
            fade.From(0.0);
            fade.To(1.0);
            fade.Duration(DurationHelper::FromTimeSpan(std::chrono::milliseconds(650)));
            fade.FillBehavior(FillBehavior::Stop);
            Storyboard::SetTarget(fade, sky);
            Storyboard::SetTargetProperty(fade, L"Opacity");
            motion.Children().Append(fade);
            motion.Begin();
        }
        catch (const hresult_error&) {} // The window may have closed during generation.
        catch (const std::bad_alloc&) {}
    }
};
}

void add_home_galaxy(const Border& host, const Grid& landing)
{
    Canvas sky;
    sky.IsHitTestVisible(false);
    sky.SizeChanged([](const auto& sender, auto&&) { arrange(sender.template as<Canvas>()); });
    landing.Children().Append(sky);
    auto galaxy = std::make_shared<Galaxy>();
    galaxy->surface = make_weak(sky);
    auto refresh = [galaxy](const auto& sender, auto&&)
    {
        galaxy->stop();
        auto landingPage = sender.template as<Border>();
        if (landingPage.IsLoaded() && landingPage.Visibility() == Visibility::Visible && !AccessibilitySettings().HighContrast())
            galaxy->show(light_theme());
    };
    host.Loaded(refresh);
    host.ActualThemeChanged(refresh);
    host.RegisterPropertyChangedCallback(UIElement::VisibilityProperty(), refresh);
    host.Unloaded([galaxy](auto&&, auto&&) { galaxy->stop(); });
}
}
