#pragma once
#include "../FlashCore/Swf.hpp"
#include <atomic>

namespace studio::downloads
{
std::wstring sha256(const flash::Bytes& data);
flash::Bytes download(const std::wstring& url, const std::wstring& name, std::size_t limit,
    const std::atomic_bool* cancelled = nullptr);
}
