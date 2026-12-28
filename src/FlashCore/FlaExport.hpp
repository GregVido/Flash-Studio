#pragma once

#include "Swf.hpp"

namespace flash
{
// The destination is a new or empty project directory, also used for external ActionScript classes.
ExportReport export_fla(const Movie& movie, const std::filesystem::path& destination,
    const std::filesystem::path& source);
}
