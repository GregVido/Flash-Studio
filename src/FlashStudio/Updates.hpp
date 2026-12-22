#pragma once
#include <winrt/Microsoft.UI.Xaml.Controls.h>
namespace studio::updates
{
void add_settings(const winrt::Microsoft::UI::Xaml::Controls::StackPanel& preferences,
    const winrt::Microsoft::UI::Xaml::Controls::ContentDialog& dialog);
winrt::fire_and_forget check_on_launch(winrt::Microsoft::UI::Xaml::Controls::Button notice);
}
