#pragma once
#include "Swf.hpp"

namespace flash
{
bool supports_avm1_classes(const Movie& movie);
std::string_view avm1_class_name(const Movie& movie, std::size_t tag);
std::optional<std::string> avm1_resource_class(const Movie& movie, unsigned id);
Movie add_avm1_class(const Movie& movie, std::string_view name, std::vector<std::size_t>& insertions);
std::optional<Movie> set_avm1_resource_class(const Movie& movie, unsigned id, std::optional<std::string_view> name,
    std::vector<std::size_t>& insertions);
}
