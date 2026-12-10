#pragma once

#include <string_view>

namespace flash::web
{
inline constexpr std::string_view lzma_runtime =
#include "WebLzma.inc"
;

inline constexpr std::string_view compression_runtime = R"JS(
import lzma from "./lzma.js";

const maxBytes = 0x10000000;
const lengthBase = [3,4,5,6,7,8,9,10,11,13,15,17,19,23,27,31,35,43,51,59,67,83,99,115,131,163,195,227,258];
const lengthBits = [0,0,0,0,0,0,0,0,1,1,1,1,2,2,2,2,3,3,3,3,4,4,4,4,5,5,5,5,0];
const distanceBase = [1,2,3,4,5,7,9,13,17,25,33,49,65,97,129,193,257,385,513,769,1025,1537,2049,3073,4097,6145,8193,12289,16385,24577];
const distanceBits = distanceBase.map((_, i) => Math.max(0, (i >> 1) - 1));

function huffman(lengths) {
    const counts = new Int32Array(16), codes = new Uint16Array(lengths.length);
    for (const width of lengths) if (width) ++counts[width];
    let remaining = 1, code = 0;
    const next = new Int32Array(16);
    for (let bits = 1; bits < 16; ++bits) {
        remaining = (remaining << 1) - counts[bits];
        if (remaining < 0) throw new RangeError("Arbre Huffman DEFLATE invalide.");
        code = (code + counts[bits - 1]) << 1;
        next[bits] = code;
    }
    const max = counts.findLastIndex(value => value !== 0), size = 1 << Math.max(0, max);
    const lookup = new Uint32Array(size);
    for (let i = 0; i < lengths.length; ++i) {
        const width = lengths[i];
        if (!width) continue;
        let reversed = 0, word = next[width]++;
        for (let bit = 0; bit < width; ++bit) { reversed = (reversed << 1) | (word & 1); word >>>= 1; }
        codes[i] = reversed;
        for (let key = reversed; key < size; key += 1 << width) lookup[key] = (i << 4) | width;
    }
    return {codes, lengths, lookup, mask: size - 1, max};
}

const fixedLengths = huffman(Uint8Array.from({length: 288}, (_, i) => i < 144 ? 8 : i < 256 ? 9 : i < 280 ? 7 : 8));
const fixedDistances = huffman(new Uint8Array(32).fill(5));

function dynamicTrees(read, symbol) {
    const literals = read(5) + 257, distances = read(5) + 1, size = read(4) + 4;
    if (literals > 286) throw new RangeError("Table DEFLATE invalide.");
    const order = [16,17,18,0,8,7,9,6,10,5,11,4,12,3,13,2,14,1,15];
    const widths = new Uint8Array(19);
    for (let i = 0; i < size; ++i) widths[order[i]] = read(3);
    const tree = huffman(widths), lengths = new Uint8Array(literals + distances);
    for (let i = 0; i < lengths.length;) {
        const entry = symbol(tree);
        if (entry < 16) { lengths[i++] = entry; continue; }
        if (entry === 16 && !i) throw new RangeError("Répétition DEFLATE invalide.");
        const count = entry === 16 ? read(2) + 3 : entry === 17 ? read(3) + 3 : read(7) + 11;
        if (i + count > lengths.length) throw new RangeError("Table DEFLATE tronquée.");
        lengths.fill(entry === 16 ? lengths[i - 1] : 0, i, i + count);
        i += count;
    }
    if (!lengths[256]) throw new RangeError("Marqueur de fin DEFLATE manquant.");
    return [huffman(lengths.subarray(0, literals)), huffman(lengths.subarray(literals))];
}

function inflate(input) {
    let i = 0, bits = 0, available = 0, length = 0, final;
    let output = new Uint8Array(Math.min(maxBytes, Math.max(256, input.length * 2)));
    const reserve = size => {
        if (size <= output.length) return;
        if (size > maxBytes) throw new RangeError("Données décompressées trop grandes.");
        const next = new Uint8Array(Math.max(size, Math.min(maxBytes, output.length * 2)));
        next.set(output);
        output = next;
    };
    const fill = count => {
        while (available < count && i < input.length) { bits |= input[i++] << available; available += 8; }
    };
    const read = count => {
        fill(count);
        if (available < count) throw new RangeError("Flux DEFLATE tronqué.");
        const number = bits & ((1 << count) - 1);
        bits >>>= count; available -= count;
        return number;
    };
    const symbol = tree => {
        fill(tree.max);
        const value = tree.lookup[bits & tree.mask], width = value & 15;
        if (!width || available < width) throw new RangeError("Code DEFLATE invalide.");
        bits >>>= width; available -= width;
        return value >>> 4;
    };
    do {
        final = read(1);
        const kind = read(2);
        if (kind === 0) {
            read(available % 8);
            const count = read(16);
            if ((count ^ read(16)) !== 65535) throw new RangeError("Longueur DEFLATE invalide.");
            reserve(length + count);
            for (let offset = 0; offset < count; ++offset) output[length++] = read(8);
            continue;
        }
        if (kind === 3) throw new RangeError("Bloc DEFLATE invalide.");
        const [literals, distances] = kind === 1 ? [fixedLengths, fixedDistances] : dynamicTrees(read, symbol);
        for (;;) {
            const value = symbol(literals);
            if (value === 256) break;
            if (value < 256) { reserve(length + 1); output[length++] = value; continue; }
            const code = value - 257;
            if (code >= lengthBase.length) throw new RangeError("Longueur DEFLATE invalide.");
            const count = lengthBase[code] + read(lengthBits[code]);
            const index = symbol(distances);
            if (index >= distanceBase.length) throw new RangeError("Distance DEFLATE invalide.");
            const distance = distanceBase[index] + read(distanceBits[index]);
            if (distance > length) throw new RangeError("Distance DEFLATE hors fenêtre.");
            reserve(length + count);
            for (let offset = 0; offset < count; ++offset, ++length) output[length] = output[length - distance];
        }
    } while (!final);
    if (i - (available >> 3) !== input.length) throw new RangeError("Octets inattendus après le flux DEFLATE.");
    return output.subarray(0, length);
}

function deflate(input) {
    const output = new Uint8Array(Math.ceil(input.length * 9 / 8) + 3);
    let length = 0, bits = 0, used = 0;
    const write = (value, count) => {
        bits |= value << used; used += count;
        while (used >= 8) { output[length++] = bits & 255; bits >>>= 8; used -= 8; }
    };
    const symbol = (tree, index) => write(tree.codes[index], tree.lengths[index]);
    const code = (value, table) => {
        let first = 0, last = table.length;
        while (last - first > 1) {
            const middle = (first + last) >> 1;
            if (table[middle] <= value) first = middle;
            else last = middle;
        }
        return first;
    };
    write(3, 3); // Final block, fixed Huffman tables.
    const heads = new Int32Array(65536).fill(-1), previous = new Int32Array(32768).fill(-1);
    const insert = at => {
        if (at + 2 >= input.length) return -1;
        const key = ((input[at] * 251 + input[at + 1]) * 251 + input[at + 2]) & 65535;
        const old = heads[key];
        previous[at & 32767] = old;
        heads[key] = at;
        return old;
    };
    for (let at = 0; at < input.length;) {
        let candidate = insert(at), match = 2, distance = 0;
        const limit = Math.min(258, input.length - at);
        for (let tries = 0; tries < 48 && candidate >= Math.max(0, at - 32768) && match < limit; ++tries) {
            let size = 0;
            while (size < limit && input[candidate + size] === input[at + size]) ++size;
            if (size > match) { match = size; distance = at - candidate; }
            const older = previous[candidate & 32767];
            if (older >= candidate) break;
            candidate = older;
        }
        if (!distance) { symbol(fixedLengths, input[at++]); continue; }
        const count = code(match, lengthBase), offset = code(distance, distanceBase);
        symbol(fixedLengths, count + 257);
        write(match - lengthBase[count], lengthBits[count]);
        symbol(fixedDistances, offset);
        write(distance - distanceBase[offset], distanceBits[offset]);
        for (let i = 1; i < match; ++i) insert(at + i);
        at += match;
    }
    symbol(fixedLengths, 256);
    if (used) output[length++] = bits & 255;
    return output.subarray(0, length);
}

function adler32(data) {
    let a = 1, b = 0;
    for (let i = 0; i < data.length;) {
        const end = Math.min(data.length, i + 5552);
        for (; i < end; ++i) { a += data[i]; b += a; }
        a %= 65521; b %= 65521;
    }
    return ((b << 16) | a) >>> 0;
}

export function compressBytes(data, raw) {
    const compressed = deflate(data);
    if (raw) return compressed;
    const output = new Uint8Array(compressed.length + 6);
    output.set([0x78, 0x01]);
    output.set(compressed, 2);
    new DataView(output.buffer).setUint32(output.length - 4, adler32(data));
    return output;
}

export function uncompressBytes(data, raw) {
    if (raw) return inflate(data);
    if (data.length < 8 || (data[0] & 15) !== 8 || (data[0] >>> 4) > 7 ||
        ((data[0] << 8) | data[1]) % 31 || (data[1] & 32))
        throw new RangeError("En-tête zlib invalide.");
    const output = inflate(data.subarray(2, data.length - 4));
    if (new DataView(data.buffer, data.byteOffset, data.byteLength).getUint32(data.length - 4) !== adler32(output))
        throw new RangeError("Somme de contrôle zlib invalide.");
    return output;
}

const maxLzmaBytes = 0x02000000;
export function compressLzma(data) {
    if (data.length > maxLzmaBytes) throw new RangeError("Données LZMA trop grandes.");
    return Uint8Array.from(lzma.compress(data, 4));
}

export function uncompressLzma(data) {
    if (data.length < 18 || data[0] > 224) throw new RangeError("En-tête LZMA invalide.");
    const header = new DataView(data.buffer, data.byteOffset, data.byteLength);
    const size = header.getBigUint64(5, true), unknown = size === 0xffffffffffffffffn;
    if (header.getUint32(1, true) > maxLzmaBytes || (!unknown && size > BigInt(maxLzmaBytes)))
        throw new RangeError("Données LZMA trop grandes.");
    if (size === 0n && data.length === 18 && data.subarray(13).every(byte => byte === 0)) return new Uint8Array();
    const output = lzma.decompress(data, undefined, undefined, unknown ? maxLzmaBytes : Number(size));
    if (!unknown && output.length !== Number(size)) throw new RangeError("Longueur LZMA incohérente.");
    return output;
}
)JS";
}
