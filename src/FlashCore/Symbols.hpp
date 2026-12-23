#pragma once
#include "Search.hpp"

namespace flash
{
enum class SymbolKind { type, member, parameter, local };

struct Symbol
{
    SymbolKind kind;
    std::wstring owner, name;
    std::size_t tag = 0;
    unsigned method = 0, slot = 0;

    bool scoped() const noexcept { return kind == SymbolKind::local || kind == SymbolKind::parameter; }
    bool operator==(const Symbol&) const = default;
};

// Editor coordinates are one-based UTF-16 line and column numbers.
Symbol symbol_at(const Movie& movie, std::wstring_view owner, std::size_t line, std::size_t column);
SearchReport references(const Movie& movie, const Symbol& symbol, std::stop_token stop = {});
Movie rename_symbol(const Movie& movie, const Symbol& symbol, std::wstring_view replacement);
}
