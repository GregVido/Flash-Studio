#pragma once

#include "Swf.hpp"

#include <memory>
#include <set>

namespace flash
{
struct AbcMethod
{
    unsigned id{};
    std::string owner, name, signature;
    std::optional<std::size_t> code_size;
    std::size_t handlers{};
};

struct AbcMetadata
{
    std::string name;
    std::vector<std::pair<std::string, std::string>> arguments;
};

struct AbcMember
{
    std::string name, declaration;
    std::optional<unsigned> method;
    std::vector<AbcMetadata> metadata;
    bool as3_namespace = false;
};

struct AbcClass
{
    std::string package, name, qualified, declaration;
    std::string base;
    std::vector<std::string> interfaces;
    bool interface_type = false;
    bool sealed = false;
    std::vector<AbcMember> members;
};

struct AbcClassSource
{
    struct MemberRange
    {
        std::size_t first_line = 0;
        std::size_t past_last_line = 0;
    };

    std::string text;
    std::vector<MemberRange> members;
    std::vector<std::string> display_aliases;
};

struct DeobfuscationReport
{
    std::size_t changed_methods{}, removed_instructions{}, constant_branches{}, skipped_methods{}, resolved_strings{},
        renamed_identifiers{};
};

struct As3Obfuscation
{
    std::size_t methods{}, identifiers{};
};

struct AbcDeobfuscation
{
    Bytes bytes;
    DeobfuscationReport report;
};

struct SwfDeobfuscation
{
    std::optional<Movie> movie;
    DeobfuscationReport report;
};

class AbcModule
{
public:
    explicit AbcModule(ByteView abc);

    unsigned major_version() const noexcept;
    unsigned minor_version() const noexcept;
    const std::vector<AbcMethod>& methods() const noexcept;
    const std::vector<AbcClass>& classes() const noexcept;
    const std::vector<std::string>& strings() const noexcept;
    std::string decompile(unsigned method, bool strict = false, std::set<unsigned>* nested_methods = nullptr) const;
    std::string lower_control_flow(unsigned method, std::set<unsigned>* nested_methods = nullptr) const;
    AbcClassSource decompile_class(std::size_t index, bool qualify_project_types = false) const;
    std::string disassemble(unsigned method) const;
    std::string pcode(unsigned method, bool simplify = false) const;
    std::string flow_graph(unsigned method) const;
    std::optional<std::string> source_problem(unsigned method) const;
    bool declares_classes(unsigned method) const;
    std::optional<unsigned> local_register(unsigned method, std::string_view name) const;
    Bytes replace_method(unsigned method, std::string_view pcode) const;
    Bytes replace_method_string(unsigned method, std::string_view original_literal, std::string_view text) const;
    Bytes replace_string(unsigned index, std::string_view utf8) const;
    std::size_t obfuscated_methods() const;
    AbcDeobfuscation deobfuscate(std::optional<std::size_t> type = {}) const;

private:
    struct State;
    std::shared_ptr<const State> state_;
};

ByteView abc_bytecode(const Movie& movie, std::size_t index);
Movie rename_symbol_links(const Movie& movie, std::string old_name, std::string new_name);
Movie replace_abc(const Movie& movie, std::size_t index, ByteView abc);
As3Obfuscation detect_as3_obfuscation(const Movie& movie);
SwfDeobfuscation deobfuscate_as3(const Movie& movie, std::optional<std::size_t> tag = {},
    std::optional<std::size_t> type = {});
SwfDeobfuscation simplify_as3_strings(const Movie& movie, std::optional<std::size_t> tag = {},
    std::optional<std::size_t> type = {});
SwfDeobfuscation rename_as3_identifiers(const Movie& movie);
}
