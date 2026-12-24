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
// WebAssembly.Memory grows monotonically for the lifetime of the instance.
const bandBytes = 4 * pageSize;
const bandHeight = (stride, height) => Math.min(height, Math.max(1, Math.floor(bandBytes / stride)));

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
        perlin(data, width, height, grid, lattice, passes, channels, grayscale, fractal, publish) {
            if (data.length < 32768 || !kernel.perlinRows) return false;
            // The kernel writes pixels starting at 0. Keep just a band of
            // output, followed by one X table per octave and the current Y rows.
            const bytesPerRow = width * 4, band = bandHeight(bytesPerRow, height);
            if (!width || !height || width > 65535 || data.length !== bytesPerRow * (publish ? band : height) ||
                grid.byteLength !== (width + height) * passes * 24) return false;
            const axis = Math.ceil(band * bytesPerRow / 8) * 8;
            const table = axis + (width + band) * passes * 24;
            const row = table + lattice.byteLength;
            const scratch = reserve(row + (width + 1) * 8);
            if (!scratch) return false;
            // Within a lattice cell every column uses the same four gradients.
            // Pack fractions, interpolation weights and runs once for all bands.
            const indices = new Int32Array(grid), values = new Float64Array(grid);
            const doubles = new Float64Array(scratch.buffer);
            const descriptors = new Uint32Array(scratch.buffer);
            for (let pass = 0; pass < passes; ++pass) {
                const start = pass * (width + height);
                const x = (axis >>> 3) + pass * (width + band) * 3;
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
            for (let top = 0; top < height; top += band) {
                const rows = Math.min(band, height - top);
                // The stride between octaves is encoded by the height passed
                // to perlinRows. Compact the X tables once for a short tail.
                for (let pass = 0; pass < passes; ++pass) {
                    const x = axis + pass * (width + rows) * 24;
                    if (pass && rows !== band) {
                        const from = axis + pass * (width + band) * 24;
                        scratch.copyWithin(x, from, from + width * 24);
                    }
                    const y = (pass * (width + height) + width + top) * 24;
                    scratch.set(new Uint8Array(grid, y, rows * 24), x + width * 24);
                }
                const gradients = axis + (width + rows) * passes * 24;
                if (!top || rows !== band) scratch.set(new Uint8Array(lattice), gradients);
                kernel.perlinRows(axis, width, rows, passes, gradients, channels, Number(grayscale), Number(fractal), row);
                data.set(scratch.subarray(0, rows * bytesPerRow), publish ? 0 : top * bytesPerRow);
                if (publish) publish(top, rows);
            }
            return true;
        },
        tint(data, color, crisp) {
            const flat = crisp && kernel.colorCoverage && color[0] === 0 && color[1] === 0 &&
                color[2] === 0 && color[3] === 256 && color[7] === 0 &&
                color.slice(4, 7).every(value => Number.isInteger(value) && value >= 0 && value <= 255);
            if (data.length < (flat ? 4096 : 32768)) return false;
            if (data.length > scratchLimit) return false;
            const scratch = reserve(Math.min(data.length, bandBytes));
            if (!scratch) return false;
            for (let start = 0; start < data.length; start += scratch.length) {
                const chunk = data.subarray(start, start + scratch.length);
                scratch.set(chunk);
                if (flat) kernel.colorCoverage(chunk.length, color[4] | color[5] << 8 | color[6] << 16 | 0xff000000);
                else kernel.tint(chunk.length, Number(crisp), ...color);
                chunk.set(scratch.subarray(0, chunk.length));
            }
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
            if (!width || !height || output.length !== width * height * 4 ||
                source.length !== sourceWidth * sourceHeight * 4 || map.length !== mapWidth * mapHeight * 4 ||
                source.length + map.length + output.length > scratchLimit) return false;
            const band = bandHeight((width + mapWidth) * 4, height);
            const sx = Object.hasOwn(shifts, componentX) ? shifts[componentX] : -1;
            const sy = Object.hasOwn(shifts, componentY) ? shifts[componentY] : -1;
            const edgeMode = Object.hasOwn(edgeModes, mode) ? edgeModes[mode] : 0;
            // Each map channel is in [-128,127] after subtracting the bias.
            // Keep enough neighbouring rows for every possible vertical read.
            const radius = sy < 0 ? 0 : Math.ceil(Math.abs(dy) * 128);
            // Roll the source window forward instead of recopying its
            // overlapping rows. In-place filters need the original bytes.
            const stride = sourceWidth * 4;
            const sourceRows = band + 2 * radius;
            const rolling = output.buffer !== source.buffer && kernel.displace.length >= 20 &&
                sourceRows * stride + sourceHeight * 4 < source.length;
            const table = rolling ? sourceRows * stride : 0;
            const mapAddress = rolling ? table + sourceHeight * 4 : source.length;
            const mapRows = output.buffer === map.buffer ? mapHeight : Math.min(band, mapHeight);
            const outAddress = mapAddress + mapRows * mapWidth * 4;
            const scratch = reserve(outAddress + band * width * 4);
            if (!scratch) return false;
            const addresses = rolling ? new Uint32Array(scratch.buffer, table, sourceHeight) : null;
            if (!rolling) scratch.set(source);
            const fullMap = mapRows === mapHeight;
            if (fullMap) scratch.set(map, mapAddress);
            const opacity = Math.max(0, Math.min(255, edge[3]));
            const packed = edge[0] | edge[1] << 8 | edge[2] << 16 | opacity << 24;
            let cursor = 0, next = top - radius;
            for (let y = 0; y < height; y += band) {
                const rows = Math.min(band, height - y);
                if (rolling) {
                    // Virtual rows outside the image wrap around. Every active
                    // window is shorter than the image and has unique row IDs.
                    const limit = top + y + rows + radius;
                    while (next < limit) {
                        const row = (next + sourceHeight) % sourceHeight;
                        const count = Math.min(limit - next, sourceHeight - row, sourceRows - cursor);
                        scratch.set(source.subarray(row * stride, (row + count) * stride), cursor * stride);
                        for (let i = 0; i < count; ++i) addresses[row + i] = (cursor + i) * stride;
                        cursor = (cursor + count) % sourceRows;
                        next += count;
                    }
                }
                const start = fullMap ? 0 : Math.max(0, top + y - mapTop);
                const end = fullMap ? mapHeight : Math.min(mapHeight, top + y + rows - mapTop);
                if (!fullMap && end > start)
                    scratch.set(map.subarray(start * mapWidth * 4, end * mapWidth * 4), mapAddress);
                kernel.displace(0, mapAddress, outAddress, sourceWidth, sourceHeight, mapWidth, Math.max(0, end - start),
                    left, top + y, width, rows, mapLeft, mapTop + start, sx, sy, dx, dy, edgeMode, packed, table);
                output.set(scratch.subarray(outAddress, outAddress + rows * width * 4), y * width * 4);
            }
            return true;
        },
    };
}
)JS";
}
