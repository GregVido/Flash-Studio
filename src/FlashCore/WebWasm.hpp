#pragma once

#include "Swf.hpp"

namespace flash::web
{
struct WasmFunction
{
    unsigned parameters{}, locals{};
    unsigned math{};
    Bytes code;
    unsigned results{1}, integers{};
};

struct WasmProgram
{
    std::vector<WasmFunction> functions;
    std::array<std::optional<unsigned>, 4> avm1_arithmetic;
    Bytes binary() const;
    Bytes movie(std::string_view scene, std::string_view scripts) const;
};

void wasm_uint(Bytes& output, std::size_t value);
void wasm_number(Bytes& output, double value);
}
