#pragma once

#include "Abc.hpp"

namespace flash
{
Movie compile_as3_class(const Movie& movie, std::size_t tag, std::string_view qualified_name, std::string_view source,
    const std::filesystem::path& compiler, bool french = false);
Movie add_as3_class(const Movie& movie, std::string_view qualified_name, std::string_view source,
    const std::filesystem::path& compiler, bool french = false, std::size_t* insertion = nullptr);
bool valid_as3_class_name(std::string_view qualified_name);
bool supports_as3_class_creation(const Movie& movie);
std::vector<AbcClass> read_as3_library(const std::filesystem::path& path);
std::string_view as3_resource_base(unsigned code) noexcept;
using As3ClassBase = std::function<std::string_view(std::string_view)>;
bool inherits_resource_base(unsigned code, std::string_view base, const As3ClassBase& lookup);
std::optional<Movie> set_as3_resource_class(const Movie& movie, unsigned character,
    std::optional<std::string_view> qualified, std::vector<std::size_t>& insertions);
}
