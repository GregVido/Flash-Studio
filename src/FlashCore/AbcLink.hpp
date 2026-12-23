#pragma once
#include "Swf.hpp"
#include <utility>
#include <set>
#include <map>

namespace flash::script
{
struct RenamePlan
{
    std::string name, replacement, package;
    enum class Kind { type, member, parameter, local } kind{};
    std::set<std::size_t> owners;
    std::set<unsigned> methods, mixed;
    std::map<unsigned,std::map<unsigned,bool>> receivers;
    unsigned method{}, slot{};
};
Bytes rename_abc(ByteView abc, const RenamePlan& plan);
Bytes hide_class_for_import(ByteView abc, std::size_t type);
Bytes link_class(ByteView destination, std::size_t type, ByteView compiled,
    std::span<const std::pair<unsigned, unsigned>> existing_methods);
}
