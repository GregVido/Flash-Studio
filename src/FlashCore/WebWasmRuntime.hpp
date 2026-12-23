#pragma once

#include "Swf.hpp"

namespace flash::web
{
inline constexpr std::uint8_t wasm_kernels[]{
#include "WebWasmKernels.inc"
};

inline constexpr std::string_view wasm_runtime = R"JS(
const movieSections = ["flashstudio.scene.v1", "flashstudio.scripts.v1"];
const maximumSectionSize = 256 * 1024 * 1024;
const decoder = new TextDecoder("utf-8", {fatal: true});

function packedSections(bytes) {
    const invalid = () => new Error("Module WebAssembly de film invalide.");
    if (bytes.length < 8 || new DataView(bytes.buffer).getBigUint64(0, true) !== 0x000000016d736100n)
        throw invalid();
    let position = 8, programEnd = bytes.length;
    const sections = new Map();
    const uint = limit => {
        let value = 0;
        for (let shift = 0; shift < 35 && position < limit; shift += 7) {
            const digit = bytes[position++];
            if (shift === 28 && digit > 15) break;
            value += (digit & 127) * 2 ** shift;
            if (digit < 128) return value;
        }
        throw invalid();
    };
    while (position < bytes.length) {
        const start = position;
        const id = bytes[position++];
        const length = uint(bytes.length), end = position + length;
        if (end > bytes.length) throw invalid();
        if (id === 0) {
            const nameLength = uint(end), nameEnd = position + nameLength;
            if (nameEnd > end) throw invalid();
            const name = decoder.decode(bytes.subarray(position, nameEnd));
            position = nameEnd;
            if (movieSections.includes(name)) {
                if (sections.has(name)) throw invalid();
                const size = uint(end);
                if (!size || size > maximumSectionSize || position === end) throw invalid();
                sections.set(name, {data: bytes.subarray(position, end), size});
                programEnd = Math.min(programEnd, start);
            }
        } else if (position > programEnd) throw invalid();
        position = end;
    }
    if (sections.size !== movieSections.length) throw invalid();
    return {sections, program: bytes.subarray(0, programEnd)};
}

async function inflate({data, size}) {
    const source = new ReadableStream({start(controller) {
        controller.enqueue(data);
        controller.close();
    }});
    const reader = source.pipeThrough(new DecompressionStream("deflate")).getReader();
    const bytes = new Uint8Array(size);
    let offset = 0;
    try {
        while (true) {
            const {done, value} = await reader.read();
            if (done) break;
            bytes.set(value, offset);
            offset += value.length;
        }
        if (offset !== size) throw new Error("Taille de la section WebAssembly incorrecte.");
        return bytes;
    } finally { await reader.cancel().catch(() => {}); }
}

function installScripts(source, sourceUrl) {
    return new Promise((resolve, reject) => {
        const script = document.createElement("script");
        const url = URL.createObjectURL(new Blob([source, "\n//# sourceURL=" + sourceUrl.href + ".js\n"],
            {type: "text/javascript"}));
        const finish = (error, scripts) => {
            script.remove();
            URL.revokeObjectURL(url);
            if (error) reject(error);
            else resolve(scripts);
        };
        let scripts;
        script.addEventListener("flashstudio-movie", event => { scripts = event.detail; }, {once: true});
        const failed = () => new Error("Scripts du film WebAssembly indisponibles : " + sourceUrl.pathname);
        script.onload = () => finish(scripts ? null : failed(), scripts);
        script.onerror = () => finish(failed());
        script.src = url;
        document.head.append(script);
    });
}

export async function loadWasmMovie(url, {signal, execute = installScripts} = {}) {
    const response = await fetch(url, {signal});
    if (!response.ok) throw new Error(url.pathname + " · HTTP " + response.status);
    const {sections, program} = packedSections(new Uint8Array(await response.arrayBuffer()));
    const [sceneSection, scriptSection] = movieSections.map(name => sections.get(name));
    const wasm = program.length === 8 ? undefined : globalThis.WebAssembly?.instantiate(program).then(({instance}) =>
        instance.exports, () => undefined);
    const [scene, scripts, compiled] = await Promise.all([
        inflate(sceneSection).then(bytes => JSON.parse(decoder.decode(bytes))),
        inflate(scriptSection).then(bytes => execute(bytes, url)),
        wasm,
    ]);
    return {...scripts, scene, wasm: compiled, status: response.status, size: sceneSection.size + scriptSection.size + program.length};
}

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
        perlin(data, width, height, grid, lattice, passes, channels, grayscale, fractal) {
            if (data.length < 32768 || !kernel.perlinRows) return false;
            const axis = Math.ceil(data.length / 8) * 8;
            const table = axis + grid.byteLength;
            const row = table + lattice.byteLength;
            if (width > 65535) return false;
            const scratch = reserve(row + (width + 1) * 8);
            if (!scratch) return false;
            // X is repacked below. Copy only the Y descriptors that stay in their original layout.
            scratch.set(new Uint8Array(lattice), table);
            // Within a lattice cell every column uses the same four gradients.
            // Pack fractions, interpolation weights and runs once, for all rows
            // and channels. The Y descriptors keep their original layout.
            const indices = new Int32Array(grid), values = new Float64Array(grid);
            const doubles = new Float64Array(scratch.buffer);
            const descriptors = new Uint32Array(scratch.buffer);
            for (let pass = 0; pass < passes; ++pass) {
                const start = pass * (width + height);
                const y = (start + width) * 24;
                scratch.set(new Uint8Array(grid, y, height * 24), axis + y);
                const x = (axis >>> 3) + start * 3;
                let run = 2 * (x + width * 2), cell = -1;
                for (let i = 0; i < width; ++i) {
                    const pos = (start + i) * 3;
                    const next = indices[pos * 2] | indices[pos * 2 + 1] << 8;
                    if (cell !== next) {
                        if (i) descriptors[run++] = cell | i << 16;
                        cell = next;
                    }
                    doubles[x + i] = values[pos + 1];
                    doubles[x + width + i] = values[pos + 2];
                }
                descriptors[run] = cell | width << 16;
            }
            kernel.perlinRows(axis, width, height, passes, table, channels, Number(grayscale), Number(fractal), row);
            data.set(scratch.subarray(0, data.length));
            return true;
        },
        tint(data, color, crisp) {
            const flat = crisp && kernel.colorCoverage && color[0] === 0 && color[1] === 0 &&
                color[2] === 0 && color[3] === 256 && color[7] === 0 &&
                color.slice(4, 7).every(value => Number.isInteger(value) && value >= 0 && value <= 255);
            if (data.length < (flat ? 4096 : 32768)) return false;
            const scratch = reserve(data.length);
            if (!scratch) return false;
            scratch.set(data);
            if (flat) kernel.colorCoverage(data.length, color[4] | color[5] << 8 | color[6] << 16 | 0xff000000);
            else kernel.tint(data.length, Number(crisp), ...color);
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
