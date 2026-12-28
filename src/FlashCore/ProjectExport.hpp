#pragma once

#include "Abc.hpp"

namespace flash
{
// A relative, Windows-safe path even when package names are malformed.
std::filesystem::path project_class_path(const AbcClass& type);
}
