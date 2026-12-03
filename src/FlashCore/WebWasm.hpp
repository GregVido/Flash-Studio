#pragma once

#include "Swf.hpp"

namespace flash::web
{
struct WasmFunction
{
    unsigned parameters{}, locals{};
    unsigned math{};
    Bytes code;
};

struct WasmProgram
{
    std::vector<WasmFunction> functions;
    Bytes binary() const;
};

void wasm_uint(Bytes& output, std::size_t value);
void wasm_number(Bytes& output, double value);
}
