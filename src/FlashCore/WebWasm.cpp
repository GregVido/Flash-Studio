#include "WebWasm.hpp"
#include "Compression.hpp"

#include <bit>
#include <map>

namespace flash::web
{
namespace
{
constexpr std::uint8_t f64_type = 0x7c;

void section(Bytes& module, std::uint8_t id, const Bytes& contents)
{
    module.push_back(id);
    wasm_uint(module, contents.size());
    module.insert(module.end(), contents.begin(), contents.end());
}

void name(Bytes& output, std::string_view value)
{
    wasm_uint(output, value.size());
    output.insert(output.end(), value.begin(), value.end());
}

void packed_section(Bytes& module, std::string_view key, std::string_view contents)
{
    Bytes header;
    name(header, key);
    wasm_uint(header, contents.size());
    const auto compressed = deflate_zlib(
        ByteView(reinterpret_cast<const std::uint8_t*>(contents.data()), contents.size()), true);
    module.push_back(0);
    wasm_uint(module, header.size() + compressed.size());
    module.insert(module.end(), header.begin(), header.end());
    module.insert(module.end(), compressed.begin(), compressed.end());
}
}

void wasm_uint(Bytes& output, std::size_t value)
{
    do
    {
        const auto digit = static_cast<std::uint8_t>(value & 127);
        value >>= 7;
        output.push_back(static_cast<std::uint8_t>(digit | (value ? 128 : 0)));
    } while (value);
}

void wasm_number(Bytes& output, double value)
{
    output.push_back(0x44); // f64.const
    const auto bits = std::bit_cast<std::uint64_t>(value);
    for (unsigned shift = 0; shift < 64; shift += 8)
        output.push_back(static_cast<std::uint8_t>(bits >> shift));
}

Bytes WasmProgram::binary() const
{
    Bytes module{0, 'a', 's', 'm', 1, 0, 0, 0};
    if (functions.empty())
        return module;
    using Signature = std::pair<unsigned, unsigned>;
    std::map<Signature, unsigned> types_by_arity;
    std::vector<Signature> arities;
    for (const auto& function : functions)
    {
        const Signature signature{function.parameters, function.results};
        if (types_by_arity.emplace(signature, static_cast<unsigned>(arities.size())).second)
            arities.push_back(signature);
    }

    Bytes types, declarations, exports, bodies;
    wasm_uint(types, arities.size());
    for (const auto& [arity, results] : arities)
    {
        types.push_back(0x60); // function type
        wasm_uint(types, arity);
        types.insert(types.end(), arity, f64_type);
        wasm_uint(types, results);
        types.insert(types.end(), results, f64_type);
    }

    wasm_uint(declarations, functions.size());
    wasm_uint(exports, functions.size());
    wasm_uint(bodies, functions.size());
    for (std::size_t index = 0; index < functions.size(); ++index)
    {
        const auto& function = functions[index];
        wasm_uint(declarations, types_by_arity.at({function.parameters, function.results}));
        name(exports, std::to_string(index));
        exports.push_back(0); // function export
        wasm_uint(exports, index);

        Bytes body;
        body.push_back(static_cast<std::uint8_t>((function.locals != 0) + (function.integers != 0)));
        if (function.locals)
        {
            wasm_uint(body, function.locals);
            body.push_back(f64_type);
        }
        if (function.integers)
        {
            wasm_uint(body, function.integers);
            body.push_back(0x7f); // i32
        }
        body.insert(body.end(), function.code.begin(), function.code.end());
        body.push_back(0x0b); // end
        wasm_uint(bodies, body.size());
        bodies.insert(bodies.end(), body.begin(), body.end());
    }
    section(module, 1, types);
    section(module, 3, declarations);
    section(module, 7, exports);
    section(module, 10, bodies);
    return module;
}

Bytes WasmProgram::movie(std::string_view scene, std::string_view scripts) const
{
    auto module = binary();
    packed_section(module, "flashstudio.scene.v1", scene);
    packed_section(module, "flashstudio.scripts.v1", scripts);
    return module;
}
}
