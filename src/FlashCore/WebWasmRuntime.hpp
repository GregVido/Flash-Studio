#pragma once

#include "Swf.hpp"

namespace flash::web
{
inline constexpr std::uint8_t wasm_kernels[]{
#include "WebWasmKernels.inc"
};

inline constexpr std::string_view wasm_runtime = R"JS(
export async function loadWasm(url) {
    try {
        const response = await fetch(url, {signal: AbortSignal.timeout?.(5000)});
        if (!response.ok) throw new Error(String(response.status));
        const binary = response.headers.get("content-type")?.split(";", 1)[0].trim();
        const {instance} = binary === "application/wasm" && WebAssembly.instantiateStreaming
            ? await WebAssembly.instantiateStreaming(response)
            : await WebAssembly.instantiate(await response.arrayBuffer());
        return instance.exports;
    } catch (error) {
        const english = globalThis.document?.documentElement.lang === "en";
        console.warn(english ? "WebAssembly unavailable. Continuing in JavaScript."
            : "WebAssembly indisponible. Lecture en JavaScript.", error);
        return null;
    }
}

const shifts = {1: 0, 2: 8, 4: 16, 8: 24};
const edgeModes = {wrap: 0, clamp: 1, ignore: 2, color: 3};
const scratchLimit = 32 * 1024 * 1024;
const pageSize = 65536;

export async function imageKernels() {
    const kernel = await loadWasm(new URL("./engine.wasm", import.meta.url));
    if (!kernel) return null;
    const reserve = bytes => {
        if (bytes > scratchLimit) return null;
        const memory = kernel.memory;
        const pages = Math.ceil((bytes - memory.buffer.byteLength) / pageSize);
        if (pages > 0) {
            try { memory.grow(pages); }
            catch { return null; }
        }
        return new Uint8Array(memory.buffer, 0, bytes);
    };
    return {
        tint(data, color, crisp) {
            if (data.length < 32768) return false;
            const scratch = reserve(data.length);
            if (!scratch) return false;
            scratch.set(data);
            kernel.tint(data.length, Number(crisp), ...color);
            data.set(scratch);
            return true;
        },
        displace(source, map, output, sourceWidth, sourceHeight, mapWidth, mapHeight,
            left, top, width, height, mapLeft, mapTop, componentX, componentY, dx, dy, mode, edge) {
            if (output.length < 32768 || source.length + map.length > output.length * 8 ||
                !Number.isInteger(left) || !Number.isInteger(top) ||
                left < 0 || top < 0 || left + width > sourceWidth || top + height > sourceHeight ||
                !Number.isSafeInteger(mapLeft) || !Number.isSafeInteger(mapTop) ||
                Math.abs(mapLeft) > 0x7fffff || Math.abs(mapTop) > 0x7fffff ||
                Math.abs(dx) > 65536 || Math.abs(dy) > 65536) return false;
            const mapAddress = source.length, outAddress = mapAddress + map.length;
            const scratch = reserve(outAddress + output.length);
            if (!scratch) return false;
            scratch.set(source);
            scratch.set(map, mapAddress);
            const opacity = Math.max(0, Math.min(255, edge[3]));
            const packed = edge[0] | edge[1] << 8 | edge[2] << 16 | opacity << 24;
            kernel.displace(0, mapAddress, outAddress, sourceWidth, sourceHeight, mapWidth, mapHeight,
                left, top, width, height, mapLeft, mapTop,
                Object.hasOwn(shifts, componentX) ? shifts[componentX] : -1,
                Object.hasOwn(shifts, componentY) ? shifts[componentY] : -1,
                dx, dy, Object.hasOwn(edgeModes, mode) ? edgeModes[mode] : 0, packed);
            output.set(scratch.subarray(outAddress));
            return true;
        },
    };
}
)JS";
}
