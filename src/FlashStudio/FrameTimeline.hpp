#pragma once

#include "Workspace.hpp"
#include "../FlashCore/TimelineData.hpp"

namespace studio
{
// The stage and every symbol use the same timeline. Only visible rows and
// columns have XAML elements. Normal playback just translates the playhead.
class FrameTimeline
{
public:
    explicit FrameTimeline(std::function<void(unsigned)> seek);
    auto panel() const { return panel_; }
    void reset(std::shared_ptr<const flash::Movie> movie = {}, unsigned count = 1, bool button = false);
    void populate(std::vector<flash::timeline::Track> tracks);
    void floating_height(double height);
    void dock_top(bool top);
    void move(unsigned frame, bool reveal = false);
    static const wchar_t* state_name(unsigned state);

private:
    void resize_tracks(unsigned capacity);
    void layout();
    void draw();
    void position();
    void scrub(double x, bool pressed = false);
    void zoom(int delta);
    std::wstring describe(const flash::timeline::Key& key) const;
    std::function<void(unsigned)> seek_;
    std::shared_ptr<const flash::Movie> movie_;
    std::vector<flash::timeline::Track> tracks_;
    winrt::Microsoft::UI::Xaml::Controls::Grid panel_;
    winrt::Microsoft::UI::Xaml::Controls::StackPanel zoom_controls_{nullptr};
    winrt::Microsoft::UI::Xaml::Controls::Canvas canvas_;
    winrt::Microsoft::UI::Xaml::Controls::Border head_, line_, handle_;
    winrt::Microsoft::UI::Xaml::Controls::Primitives::ScrollBar horizontal_, vertical_;
    unsigned count_ = 1, frame_ = 1, rows_ = 1, visible_ = 1, first_ = 1, top_ = 0;
    unsigned zoom_ = 2, capacity_ = 5, floating_rows_ = 0;
    double width_ = 0, gutter_ = 0, cell_ = 0;
    bool button_ = false, dragging_ = false, top_docked_ = false;
};
}
