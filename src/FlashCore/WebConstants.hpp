#pragma once

#include <algorithm>
#include <map>
#include <string_view>

namespace flash::web
{
inline constexpr std::string_view platform_constants = "export const platformConstants = {\n"
#define FLASH_CONSTANTS(name, values) "\"" #name "\":" values ",\n"
#include "WebConstants.inc"
#undef FLASH_CONSTANTS
    "};\n";

inline std::string_view flash_constant_type(std::string_view spelling)
{
    constexpr std::string_view types[]{
#define FLASH_CONSTANTS(name, values) #name,
#include "WebConstants.inc"
#undef FLASH_CONSTANTS
    };
    if (spelling.find('.') != std::string_view::npos)
    {
        const auto match = std::ranges::lower_bound(types, spelling);
        return match != std::end(types) && *match == spelling ? *match : std::string_view{};
    }
    static const auto aliases = [&] {
        std::map<std::string_view, std::string_view> result;
        for (const auto name : types)
        {
            const auto [item, inserted] = result.emplace(name.substr(name.rfind('.') + 1), name);
            if (!inserted) item->second = {};
        }
        return result;
    }();
    const auto match = aliases.find(spelling);
    return match == aliases.end() ? std::string_view{} : match->second;
}
}
