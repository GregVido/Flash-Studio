#pragma once

#include <string_view>

namespace flash::web
{
inline constexpr std::string_view media_runtime = R"JS(import { compressBytes, uncompressBytes, compressLzma, uncompressLzma } from "./compression.js";
import { as3Date } from "./builtins.js";

const byteIndex = /^(0|[1-9]\d*)$/;
const domainSubscription = Symbol("ActionScript domain memory subscription");
const domainBytes = Symbol("ActionScript domain memory access");
export const minDomainMemoryLength = 1024;
export class IOError extends Error {
    constructor(message = "", id = 0) { super(message); this.name = "IOError"; this.errorID = id | 0; }
    getStackTrace() { return this.stack ?? null; }
}
export class EOFError extends IOError {
    constructor(message = "", id = 0) { super(message, id); this.name = "EOFError"; }
}
const utf8Encoder = new TextEncoder();
const utf8Decoder = new TextDecoder();

export class ByteArray {
    #bytes = new Uint8Array(32);
    #view = new DataView(this.#bytes.buffer);
    #length = 0;
    #position = 0;
    #shared = false;
    #domains;
    endian = "bigEndian";
    objectEncoding = 3;

    constructor(input, shared = false) {
        if (input != null) {
            const bytes = input instanceof Uint8Array ? input : new Uint8Array(input);
            if (shared) {
                if (bytes.byteLength > 0x10000000) throw new RangeError("Taille ByteArray invalide.");
                this.#bytes = bytes;
                this.#view = new DataView(bytes.buffer, bytes.byteOffset, bytes.byteLength);
                this.#length = bytes.byteLength;
                this.#shared = true;
            } else this.append(bytes);
        }
        const methods = new Map();
        return new Proxy(this, {
            get: (target, key) => {
                if (typeof key === "string" && byteIndex.test(key))
                    return Number(key) < target.length ? target.#bytes[Number(key)] : undefined;
                const value = Reflect.get(target, key, target);
                if (typeof value !== "function") return value;
                let bound = methods.get(value);
                if (!bound) { bound = value.bind(target); methods.set(value, bound); }
                return bound;
            },
            set: (target, key, value) => {
                if (typeof key === "string" && byteIndex.test(key)) {
                    const index = Number(key);
                    target.#reserve(index + 1);
                    if (index >= target.#length) target.length = index + 1;
                    target.#bytes[index] = value;
                    return true;
                }
                return Reflect.set(target, key, value, target);
            },
        });
    }
    #reserve(size) {
        if (!Number.isSafeInteger(size) || size < 0 || size > 0x10000000) throw new RangeError("Taille ByteArray invalide.");
        if (size > this.#bytes.length || this.#shared) {
            const capacity = size > this.#bytes.length ? Math.max(size, Math.min(this.#bytes.length * 2, 0x10000000)) : this.#length;
            const bytes = new Uint8Array(Math.max(size, capacity));
            bytes.set(this.#bytes.subarray(0, this.#length));
            this.#bytes = bytes;
            this.#view = new DataView(bytes.buffer);
            this.#shared = false;
        }
    }
    get length() { return this.#length; }
    set length(size) {
        size = Number(size);
        this.#validateDomainLength(size);
        this.#reserve(size);
        if (size > this.#length) this.#bytes.fill(0, this.#length, size);
        this.#length = size;
        this.#position = Math.min(this.#position, size);
    }
    get position() { return this.#position; }
    set position(value) { this.#position = Number(value) >>> 0; }
    get bytesAvailable() { return Math.max(0, this.#length - this.#position); }
    clear() {
        this.#validateDomainLength(0);
        this.#length = this.#position = 0;
    }
    #validateDomainLength(length) {
        if (length >= minDomainMemoryLength || !this.#domains) return;
        for (const reference of this.#domains) {
            if (reference.deref()) throw new RangeError("Mémoire de domaine inférieure à 1 024 octets.");
            this.#domains.delete(reference);
        }
    }
    [domainSubscription](reference, subscribe) {
        if (subscribe) (this.#domains ??= new Set()).add(reference);
        else this.#domains?.delete(reference);
    }
    [domainBytes](method, width, address, write, value) {
        if (address < 0 || address + width > this.#length)
            throw new RangeError("Adresse hors de la mémoire du domaine.");
        if (!write) return this.#view[method](address, true);
        if (this.#shared) this.#reserve(this.#length);
        this.#view[method](address, value, true);
    }
    append(input) {
        this.#reserve(this.#length + input.length);
        this.#bytes.set(input, this.#length);
        this.#length += input.length;
    }
    bytes(offset = 0, end = this.#length) { return this.#bytes.slice(offset, end); }
    #out(data) {
        const end = this.#position + data.length;
        this.#reserve(end);
        if (this.#position > this.#length) this.#bytes.fill(0, this.#length, this.#position);
        this.#bytes.set(data, this.#position);
        this.#length = Math.max(this.#length, end);
        this.#position = end;
    }
    #in(size) {
        if (size > this.bytesAvailable) throw new EOFError("Fin du ByteArray.", 2030);
        const start = this.#position;
        this.#position += size;
        return this.#bytes.subarray(start, start + size);
    }
    #write(method, width, value) {
        const end = this.#position + width;
        this.#reserve(end);
        if (this.#position > this.#length) this.#bytes.fill(0, this.#length, this.#position);
        this.#view[method](this.#position, value, this.endian === "littleEndian");
        this.#length = Math.max(this.#length, end);
        this.#position = end;
    }
    #read(method, width) {
        if (width > this.bytesAvailable) throw new EOFError("Fin du ByteArray.", 2030);
        const value = this.#view[method](this.#position, this.endian === "littleEndian");
        this.#position += width;
        return value;
    }
    writeBoolean(value) { this.writeByte(value ? 1 : 0); }
    writeByte(value) { this.#write("setInt8", 1, value); }
    writeShort(value) { this.#write("setInt16", 2, value); }
    writeInt(value) { this.#write("setInt32", 4, value); }
    writeUnsignedInt(value) { this.#write("setUint32", 4, value); }
    writeFloat(value) { this.#write("setFloat32", 4, value); }
    writeDouble(value) { this.#write("setFloat64", 8, value); }
    writeUTF(value) {
        const data = utf8Encoder.encode(String(value));
        if (data.length > 65535) throw new RangeError("Chaîne UTF trop longue.");
        this.writeShort(data.length);
        this.#out(data);
    }
    writeUTFBytes(value) { this.#out(utf8Encoder.encode(String(value))); }
    writeMultiByte(value, encoding) {
        const text = String(value), name = new TextDecoder(encoding).encoding;
        if (name === "utf-8") this.writeUTFBytes(text);
        else if (name === "utf-16le" || name === "utf-16be") {
            const bytes = new Uint8Array(text.length * 2), view = new DataView(bytes.buffer);
            for (let i = 0; i < text.length; ++i) view.setUint16(i * 2, text.charCodeAt(i), name === "utf-16le");
            this.#out(bytes);
        } else if (name === "windows-1252") {
            this.#out(Uint8Array.from(text, character => {
                const code = character.codePointAt(0);
                return code < 128 || (code >= 160 && code <= 255) ? code :
                    windows1252.get(character) ?? 63;
            }));
        } else throw new RangeError("Encodage d’écriture ByteArray non pris en charge : " + name);
    }
    writeBytes(value, offset = 0, length = 0) {
        if (typeof value?.bytes !== "function") throw new TypeError("ByteArray attendu.");
        offset = Number(offset) >>> 0;
        length = (Number(length) >>> 0) || value.length - offset;
        if (offset + length > value.length || length < 0) throw new RangeError("Plage ByteArray invalide.");
        this.#out(value.bytes(offset, offset + length));
    }
    readBoolean() { return this.readUnsignedByte() !== 0; }
    readByte() { return this.#read("getInt8", 1); }
    readUnsignedByte() { return this.#read("getUint8", 1); }
    readShort() { return this.#read("getInt16", 2); }
    readUnsignedShort() { return this.#read("getUint16", 2); }
    readInt() { return this.#read("getInt32", 4); }
    readUnsignedInt() { return this.#read("getUint32", 4); }
    readFloat() { return this.#read("getFloat32", 4); }
    readDouble() { return this.#read("getFloat64", 8); }
    readUTF() { return this.readUTFBytes(this.readUnsignedShort()); }
    readUTFBytes(length) { return utf8Decoder.decode(this.#in(Number(length) >>> 0)); }
    readMultiByte(length, encoding) { return new TextDecoder(encoding).decode(this.#in(Number(length) >>> 0)); }
    readBytes(destination, offset = 0, length = 0) {
        if (typeof destination?.writeBytes !== "function") throw new TypeError("ByteArray attendu.");
        const data = this.#in((Number(length) >>> 0) || this.bytesAvailable);
        const previous = destination.position;
        destination.position = offset;
        try { destination.writeBytes(new ByteArray(data)); }
        finally { destination.position = previous; }
    }
    writeObject(value) {
        const output = new ByteArray();
        if (this.objectEncoding === 0) writeAmf0(output, value);
        else if (this.objectEncoding === 3) writeAmf3(output, value);
        else throw new RangeError("Encodage AMF inconnu.");
        this.writeBytes(output);
    }
    readObject() {
        const endian = this.endian;
        this.endian = "bigEndian";
        try {
            if (this.objectEncoding === 0) return readAmf0(this);
            if (this.objectEncoding === 3) return readAmf3(this);
            throw new RangeError("Encodage AMF inconnu.");
        }
        finally { this.endian = endian; }
    }
    #replace(bytes, atEnd) {
        this.#validateDomainLength(bytes.length);
        this.#bytes = bytes;
        this.#view = new DataView(bytes.buffer, bytes.byteOffset, bytes.byteLength);
        this.#length = bytes.length;
        this.#position = atEnd ? bytes.length : 0;
        this.#shared = false;
    }
    compress(algorithm = "zlib") {
        const data = this.#bytes.subarray(0, this.#length);
        if (algorithm === "lzma") this.#replace(compressLzma(data), true);
        else if (algorithm === "zlib" || algorithm === "deflate") this.#replace(compressBytes(data, algorithm === "deflate"), true);
        else throw new RangeError("Algorithme ByteArray non pris en charge : " + algorithm);
    }
    uncompress(algorithm = "zlib") {
        const data = this.#bytes.subarray(0, this.#length);
        if (algorithm === "lzma") this.#replace(uncompressLzma(data), false);
        else if (algorithm === "zlib" || algorithm === "deflate") this.#replace(uncompressBytes(data, algorithm === "deflate"), false);
        else throw new RangeError("Algorithme ByteArray non pris en charge : " + algorithm);
    }
    deflate() { this.compress("deflate"); }
    inflate() { this.uncompress("deflate"); }
    toString() { return utf8Decoder.decode(this.#bytes.subarray(0, this.#length)); }
}

)JS" R"JS(const windows1252 = new Map(Array.from({length: 32}, (_, offset) => {
    const byte = 128 + offset;
    return [new TextDecoder("windows-1252").decode(Uint8Array.of(byte)), byte];
}));

)JS" R"JS(export function createDomainMemory() {
    let active = null, scratch;
    const bytes = () => active ?? (scratch ??= new ByteArray(new Uint8Array(minDomainMemoryLength), true));
    const access = (method, width) => address => {
        const index = address | 0;
        return bytes()[domainBytes](method, width, index, false);
    };
    const store = (method, width, integer = true) => (value, address) => {
        const number = integer ? value | 0 : Number(value), index = address | 0;
        bytes()[domainBytes](method, width, index, true, number);
    };
    const result = {
        get active() { return active; },
        set active(value) {
            if (value != null && typeof value[domainSubscription] !== "function")
                throw new TypeError("La mémoire du domaine exige un ByteArray.");
            if (value != null && value.length < minDomainMemoryLength)
                throw new RangeError("Mémoire de domaine inférieure à 1 024 octets.");
            if (value === active) return;
            active?.[domainSubscription](reference, false);
            active = value ?? null;
            active?.[domainSubscription](reference, true);
        },
        operations: {
            li8: access("getUint8", 1), li16: access("getUint16", 2), li32: access("getInt32", 4),
            lf32: access("getFloat32", 4), lf64: access("getFloat64", 8),
            si8: store("setInt8", 1), si16: store("setInt16", 2), si32: store("setInt32", 4),
            sf32: store("setFloat32", 4, false), sf64: store("setFloat64", 8, false),
        },
    };
    const reference = new WeakRef(result);
    return result;
}

)JS" R"JS(function writeU29(output, value) {
    if (value >= 0x200000) {
        output.writeByte((value >>> 22) | 0x80);
        output.writeByte((value >>> 15) | 0x80);
        output.writeByte((value >>> 8) | 0x80);
        output.writeByte(value);
        return;
    }
    if (value >= 0x4000) output.writeByte((value >>> 14) | 0x80);
    if (value >= 0x80) output.writeByte((value >>> 7) | 0x80);
    output.writeByte(value & 0x7f);
}

function readU29(input) {
    let value = 0;
    for (let i = 0; i < 3; ++i) {
        const byte = input.readUnsignedByte();
        value = (value << 7) | (byte & 0x7f);
        if (byte < 0x80) return value;
    }
    return (value << 8) | input.readUnsignedByte();
}

function writeAmf3(output, input) {
    const strings = new Map(), values = new Map(), encoder = new TextEncoder();
    const header = (length, flag) => {
        if (length > 0xfffffff) throw new RangeError("Valeur AMF3 trop grande.");
        writeU29(output, (length << 1) | flag);
    };
    const text = value => {
        if (strings.has(value)) return header(strings.get(value), 0);
        const bytes = encoder.encode(value);
        header(bytes.length, 1);
        if (bytes.length) {
            strings.set(value, strings.size);
            output.writeBytes(new ByteArray(bytes, true));
        }
    };
    const entry = (value, depth) => {
        if (depth > 256) throw new RangeError("Objet AMF3 trop imbriqué.");
        if (value === undefined || value === null || typeof value === "boolean") {
            output.writeByte(value === undefined ? 0 : value === null ? 1 : value ? 3 : 2);
            return;
        }
        if (typeof value === "number") {
            const integer = Number.isInteger(value) && value >= -0x10000000 && value < 0x10000000;
            output.writeByte(integer ? 4 : 5);
            if (integer) writeU29(output, value & 0x1fffffff);
            else output.writeDouble(value);
            return;
        }
        if (typeof value === "string") { output.writeByte(6); text(value); return; }
        if (typeof value !== "object") throw new TypeError("Type AMF3 non pris en charge.");
        const tag = value instanceof Date ? 8 : Array.isArray(value) ? 9 : value instanceof ByteArray ? 12 : 10;
        output.writeByte(tag);
        if (values.has(value)) return header(values.get(value), 0);
        values.set(value, values.size);
        if (tag === 8) { header(0, 1); output.writeDouble(Number(value)); return; }
        if (tag === 12) { header(value.length, 1); output.writeBytes(value); return; }
        if (tag === 9) header(value.length, 1);
        else {
            writeU29(output, 0x0b); // Anonymous object with dynamic members.
            text("");
        }
        for (const key of Object.keys(value)) {
            if (!key || (tag === 9 && byteIndex.test(key) && Number(key) < value.length)) continue;
            text(key);
            entry(value[key], depth + 1);
        }
        text("");
        if (tag === 9) for (let index = 0; index < value.length; ++index) entry(value[index], depth + 1);
    };
    entry(input, 0);
}

function readAmf3(input) {
    const strings = [], objects = [], traits = [];
    const reference = (table, index) => {
        if (index >= table.length) throw new RangeError("Référence AMF3 invalide.");
        return table[index];
    };
    const text = () => {
        const header = readU29(input), length = header >>> 1;
        if (!(header & 1)) return reference(strings, length);
        if (!length) return "";
        const value = input.readUTFBytes(length);
        strings.push(value);
        return value;
    };
    const field = (target, key, value) => {
        if (Array.isArray(target) && key === "length") throw new RangeError("Champ de tableau AMF3 invalide.");
        Object.defineProperty(target, key, { value, writable: true, enumerable: true, configurable: true });
    };
    const entry = depth => {
        if (depth > 256) throw new RangeError("Objet AMF3 trop imbriqué.");
        const tag = input.readUnsignedByte();
        if (tag === 0) return undefined;
        if (tag === 1) return null;
        if (tag === 2 || tag === 3) return tag === 3;
        if (tag === 4) return (readU29(input) << 3) >> 3;
        if (tag === 5) return input.readDouble();
        if (tag === 6) return text();
        if (tag !== 8 && tag !== 9 && tag !== 10 && tag !== 12)
            throw new RangeError("Marqueur AMF3 non pris en charge : " + tag);
        const header = readU29(input), length = header >>> 1;
        if (!(header & 1)) return reference(objects, length);
        if (tag === 8 || tag === 12) {
            if (tag === 12 && length > input.bytesAvailable) throw new RangeError("Fin des données AMF3.");
            const object = tag === 8 ? new as3Date(input.readDouble()) : new ByteArray();
            if (tag === 12 && length) input.readBytes(object, 0, length);
            objects.push(object);
            return object;
        }
        const object = tag === 9 ? [] : {};
        objects.push(object);
        if (tag === 9) {
            if (length > input.bytesAvailable) throw new RangeError("Fin des données AMF3.");
        } else {
            let trait;
            if (!(header & 2)) trait = reference(traits, header >>> 2);
            else {
                if (header & 4) throw new TypeError("Objet AMF3 externalisable non pris en charge.");
                if ((header >>> 4) >= input.bytesAvailable) throw new RangeError("Traits AMF3 tronqués.");
                text(); // Class alias; unregistered types decode as objects.
                const names = Array.from({length: header >>> 4}, text);
                trait = {dynamic: Boolean(header & 8), names};
                traits.push(trait);
            }
            for (const name of trait.names) field(object, name, entry(depth + 1));
            if (!trait.dynamic) return object;
        }
        for (let name; (name = text());) field(object, name, entry(depth + 1));
        if (tag === 9) for (let i = 0; i < length; ++i) object[i] = entry(depth + 1);
        return object;
    };
    return entry(0);
}

)JS" R"JS(function writeAmf0(output, input) {
    const references = new Map();
    const entry = (value, depth) => {
        if (depth > 256) throw new RangeError("Objet AMF0 trop imbriqué.");
        if (value === undefined || value === null) { output.writeByte(value === null ? 5 : 6); return; }
        if (typeof value === "number") { output.writeByte(0); output.writeDouble(value); return; }
        if (typeof value === "boolean") { output.writeByte(1); output.writeBoolean(value); return; }
        if (typeof value === "string") {
            const bytes = utf8Encoder.encode(value);
            const short = bytes.length <= 65535;
            output.writeByte(short ? 2 : 12);
            if (short) output.writeShort(bytes.length);
            else output.writeUnsignedInt(bytes.length);
            output.writeBytes(new ByteArray(bytes, true));
            return;
        }
        if (typeof value !== "object") throw new TypeError("Type AMF0 non pris en charge.");
        if (references.has(value)) { output.writeByte(7); output.writeShort(references.get(value)); return; }
        if (references.size >= 65536) throw new RangeError("Trop de références AMF0.");
        if (value instanceof ByteArray) {
            output.writeByte(17);
            writeAmf3(output, value);
            return;
        }
        const array = Array.isArray(value);
        references.set(value, references.size);
        if (value instanceof Date) { output.writeByte(11); output.writeDouble(Number(value)); output.writeShort(0); return; }
        if (array && Object.keys(value).length === value.length && value.every((_, index) => Object.hasOwn(value, index))) {
            output.writeByte(10);
            output.writeUnsignedInt(value.length);
            for (const item of value) entry(item, depth + 1);
            return;
        }
        output.writeByte(array ? 8 : 3);
        if (array) output.writeUnsignedInt(value.length);
        for (const key of Object.keys(value)) { output.writeUTF(key); entry(value[key], depth + 1); }
        output.writeShort(0);
        output.writeByte(9);
    };
    entry(input, 0);
}

function readAmf0(input) {
    const references = [];
    const entry = (depth, tag = input.readUnsignedByte()) => {
        if (depth > 256) throw new RangeError("Objet AMF0 trop imbriqué.");
        if (tag === 0) return input.readDouble();
        if (tag === 1) return input.readBoolean();
        if (tag === 2) return input.readUTF();
        if (tag === 5) return null;
        if (tag === 6 || tag === 13) return undefined;
        if (tag === 7) {
            const index = input.readUnsignedShort();
            if (index >= references.length) throw new RangeError("Référence AMF0 invalide.");
            return references[index];
        }
        if (tag === 11) {
            const date = new as3Date(input.readDouble());
            input.readShort(); // UTC offset is legacy metadata.
            references.push(date);
            return date;
        }
        if (tag === 12) return input.readUTFBytes(input.readUnsignedInt());
        if (tag === 17) return readAmf3(input);
        if (![3, 8, 10, 16].includes(tag)) throw new RangeError("Marqueur AMF0 non pris en charge : " + tag);
        const object = tag === 8 || tag === 10 ? [] : {};
        references.push(object);
        if (tag === 10) {
            const count = input.readUnsignedInt();
            if (count > input.bytesAvailable) throw new EOFError("Tableau AMF0 tronqué.", 2030);
            for (let i = 0; i < count; ++i) object.push(entry(depth + 1));
            return object;
        }
        if (tag === 8) input.readUnsignedInt(); // Advisory count; the terminator delimits the fields.
        if (tag === 16) input.readUTF(); // Decode unknown class aliases as dynamic objects.
        for (;;) {
            const name = input.readUTF(), kind = input.readUnsignedByte();
            if (name === "" && kind === 9) break;
            if (Array.isArray(object) && name === "length") throw new RangeError("Champ de tableau AMF0 invalide.");
            Object.defineProperty(object, name, {value: entry(depth + 1, kind), writable: true, enumerable: true, configurable: true});
        }
        return object;
    };
    return entry(0);
}

export class URLRequest {
    constructor(url = "") {
        this.url = url;
        this.method = "GET";
        this.requestHeaders = [];
        this.contentType = "application/x-www-form-urlencoded";
        this.data = null;
    }
}

export class URLRequestHeader {
    constructor(name = "", value = "") { Object.assign(this, { name, value }); }
}

export class URLVariables {
    constructor(source) { if (source != null) this.decode(source); }
    decode(source) {
        for (const [key, value] of new URLSearchParams(source)) {
            if (["__proto__", "constructor", "prototype", "decode", "toString"].includes(key)) continue;
            this[key] = Object.hasOwn(this, key) ? [].concat(this[key], value) : value;
        }
    }
    toString() {
        const entries = new URLSearchParams();
        for (const [key, value] of Object.entries(this))
            for (const item of [].concat(value)) entries.append(key, String(item));
        return entries.toString();
    }
}

export class SoundTransform {
    constructor(volume = 1, pan = 0) { Object.assign(this, { volume, pan }); }
}

function downloadBlob(blob, name) {
    const url = URL.createObjectURL(blob);
    const link = document.createElement("a");
    link.href = url;
    link.download = name;
    link.click();
    setTimeout(() => URL.revokeObjectURL(url), 1000);
}

export function syncTimelineAudio(stream, time, discontinuity = false, now = performance.now()) {
    const audio = stream.audio;
    stream.seekPending ||= discontinuity;
    if (audio.readyState < 1 || audio.seeking) return;
    const target = Number.isFinite(audio.duration) ? Math.min(time, audio.duration) : time;
    const drift = target - audio.currentTime;
    if (stream.seekPending) {
        stream.seekPending = false;
        stream.correctedAt = now;
        audio.playbackRate = 1;
        if (Math.abs(drift) > 0.01) audio.currentTime = target;
        return;
    }
    if (audio.paused || audio.ended || audio.readyState < 3 || now - (stream.correctedAt ?? -Infinity) < 160) return;
    stream.correctedAt = now;
    if (Math.abs(drift) > 0.5) {
        audio.playbackRate = 1;
        audio.currentTime = target;
    } else {
        // Correct small drift gradually so the decoder keeps its buffered audio.
        const rate = Math.abs(drift) < 0.04 ? 1 : 1 + Math.max(-0.06, Math.min(0.06, drift * 0.3));
        if (Math.abs(audio.playbackRate - rate) > 0.005) audio.playbackRate = rate;
    }
}

function connectEnvelope(context, source, output, envelope, startedAt) {
    const schedule = (gain, level) => {
        gain.setValueAtTime(level(envelope[0]), startedAt);
        for (const point of envelope) {
            const value = level(point), time = startedAt + point[0] / 44100;
            if (point[0]) gain.linearRampToValueAtTime(value, time);
            else gain.setValueAtTime(value, time);
        }
    };
    if (source.buffer.numberOfChannels === 1) {
        const mono = context.createGain();
        schedule(mono.gain, ([, left, right]) => Math.min(1, (left + right) / 65536));
        source.connect(mono).connect(output);
        return [mono];
    }
    const splitter = context.createChannelSplitter(2), merger = context.createChannelMerger(2);
    const gains = [context.createGain(), context.createGain()];
    source.connect(splitter);
    gains.forEach((gain, index) => {
        schedule(gain.gain, point => Math.min(1, point[index + 1] / 32768));
        splitter.connect(gain, index);
        gain.connect(merger, 0, index);
    });
    merger.connect(output);
    return [splitter, merger, ...gains];
}

export function soundChannelView(view, position, transform, setTransform, stop) {
    view.stop = stop;
    return Object.defineProperties(view, {
        position: { get: position },
        soundTransform: { get: transform, set: setTransform },
    });
}

export function mediaAdapters({ dispatcher, emit, resolve, socketEndpoint, problem }) {
    const openConnections = new Map(), channels = new Set();
    const soundChannels = new WeakSet();
    const messageId = () => Array.from(crypto.getRandomValues(new Uint32Array(4)), n => n.toString(16)).join("-");
    const requestOptions = (request, address = resolve) => {
        const url = address(request?.url ?? request);
        const method = String(request?.method ?? "GET").toUpperCase();
        const headers = new Headers();
        for (const header of request?.requestHeaders ?? []) headers.append(header.name, header.value);
        let body = request?.data;
        if (body != null && typeof body !== "string" && !(body instanceof ByteArray)) body = String(body);
        if (body != null && (method === "GET" || method === "HEAD")) {
            for (const [key, value] of new URLSearchParams(String(body))) url.searchParams.append(key, value);
            body = undefined;
        } else if (body != null) {
            if (!headers.has("content-type") && request.contentType) headers.set("content-type", request.contentType);
            if (body instanceof ByteArray) body = body.bytes();
        }
        return [url, { method, headers, body: body ?? undefined, credentials: "same-origin" }];
    };

)JS" R"JS(    function fileReference(address) {
        const view = dispatcher();
        let file = null, pending = null, data = null;
        const complete = (size, type = "complete", detail) => {
            emit(view, "progress", {bytesLoaded: size, bytesTotal: size});
            emit(view, type, detail);
        };
        const withFile = action => {
            if (!file) throw new Error("Aucun fichier sélectionné.");
            const selected = file;
            return transfer(signal => action(selected, signal));
        };
        const transfer = async action => {
            if (pending) throw new Error("Une opération sur le fichier est déjà en cours.");
            const controller = new AbortController();
            pending = controller;
            try {
                emit(view, "open");
                await action(controller.signal);
            } catch (error) {
                if (!controller.signal.aborted) emit(view, "ioError", {text: error.message});
            } finally { if (pending === controller) pending = null; }
        };
        const select = selected => {
            file = selected;
            data = null;
            emit(view, "select");
        };
        Object.defineProperties(view, {
            name: {get: () => file?.name ?? null},
            size: {get: () => file?.size ?? 0},
            type: {get: () => file?.name.match(/\.[^.]+$/)?.[0] ?? null},
            extension: {get: () => file?.name.match(/\.([^.]+)$/)?.[1] ?? null},
            modificationDate: {get: () => file ? new as3Date(file.lastModified) : null},
            data: {get: () => data},
        });
        return Object.assign(view, {
            browse(filters = null) {
                if (pending) throw new Error("Une opération sur le fichier est déjà en cours.");
                if (navigator.userActivation && !navigator.userActivation.isActive) return false;
                const picker = document.createElement("input");
                picker.type = "file";
                picker.accept = (filters ?? []).flatMap(filter => String(filter.extension ?? "").split(";"))
                    .map(extension => extension.trim().replace(/^\*/, "")).filter(extension => extension.startsWith(".")).join(",");
                picker.addEventListener("change", () => { if (picker.files[0]) select(picker.files[0]); }, {once: true});
                picker.addEventListener("cancel", () => emit(view, "cancel"), {once: true});
                picker.click();
                return true;
            },
            load() {
                void withFile(async (selected, signal) => {
                    const bytes = await selected.arrayBuffer();
                    if (signal.aborted) return;
                    data = new ByteArray(bytes);
                    complete(bytes.byteLength);
                });
            },
            save(value, name = "download") {
                if (pending) throw new Error("Une opération sur le fichier est déjà en cours.");
                if (navigator.userActivation && !navigator.userActivation.isActive)
                    throw new Error("FileReference.save exige une action utilisateur.");
                const blob = new Blob([value instanceof ByteArray ? value.bytes() : String(value)]);
                const filename = String(name || "download");
                downloadBlob(blob, filename);
                queueMicrotask(() => {
                    select(new File([blob], filename));
                    emit(view, "open");
                    complete(blob.size);
                });
            },
            download(request, name = null) {
                void transfer(async signal => {
                    const [url, options] = requestOptions(request, address);
                    const filename = String(name || url.pathname.split("/").pop() || "download");
                    const response = await fetch(url, {...options, signal});
                    if (!response.ok) throw new Error("HTTP " + response.status);
                    const blob = await response.blob();
                    if (signal.aborted) return;
                    select(new File([blob], filename, {type: blob.type}));
                    downloadBlob(blob, filename);
                    complete(blob.size);
                });
            },
            upload(request, field = "Filedata", testUpload = false) {
                void withFile(async (selected, signal) => {
                    const [url, options] = requestOptions(request, address);
                    const form = new FormData();
                    for (const [key, value] of new URLSearchParams(String(request?.data ?? ""))) form.append(key, value);
                    if (!testUpload) form.append(String(field), selected);
                    options.headers.delete("content-type");
                    const response = await fetch(url, {...options, method: "POST", body: form, signal});
                    if (!response.ok) throw new Error("HTTP " + response.status);
                    const reply = await response.text();
                    if (signal.aborted) return;
                    complete(selected.size);
                    emit(view, "uploadCompleteData", {data: reply});
                });
            },
            cancel() { pending?.abort(); pending = null; },
        });
    }

)JS" R"JS(    function urlLoader(request, address, movieForUrl, linkedMovieReference) {
        const view = dispatcher();
        let pending;
        const loader = Object.assign(view, {
            data: null, dataFormat: "text", bytesLoaded: 0, bytesTotal: 0,
            close() { pending?.abort(); pending = null; },
            async load(request) {
                loader.close();
                loader.data = null;
                loader.bytesLoaded = loader.bytesTotal = 0;
                const operation = new AbortController();
                pending = operation;
                try {
                    const [url, options] = requestOptions(request, address);
                    const movie = loader.dataFormat === "binary" && options.method === "GET" ?
                        movieForUrl?.(request, url) : null;
                    if (movie) {
                        const {scene, bytes, status} = await linkedMovieReference(movie, url, operation.signal);
                        if (pending !== operation) return;
                        loader.data = bytes;
                        loader.bytesLoaded = loader.bytesTotal = scene.byteSize;
                        emit(view, "open");
                        emit(view, "httpStatus", { status });
                        emit(view, "progress", { bytesLoaded: loader.bytesLoaded, bytesTotal: loader.bytesTotal });
                        emit(view, "complete");
                        return;
                    }
                    const response = await fetch(url, { ...options, signal: operation.signal });
                    if (pending !== operation) return;
                    emit(view, "open");
                    emit(view, "httpStatus", { status: response.status });
                    if (!response.ok) throw new Error("HTTP " + response.status + " · " + url);
                    loader.bytesTotal = Number(response.headers.get("content-length")) || 0;
                    const bytes = new Uint8Array(await response.arrayBuffer());
                    if (pending !== operation) return;
                    loader.bytesLoaded = bytes.length;
                    loader.bytesTotal ||= bytes.length;
                    emit(view, "progress", { bytesLoaded: loader.bytesLoaded, bytesTotal: loader.bytesTotal });
                    const text = loader.dataFormat === "binary" ? null : new TextDecoder().decode(bytes);
                    loader.data = loader.dataFormat === "variables" ? new URLVariables(text) : text ?? new ByteArray(bytes);
                    emit(view, "complete");
                } catch (error) {
                    if (pending === operation && error.name !== "AbortError") emit(view, "ioError", { text: error.message });
                } finally { if (pending === operation) pending = null; }
            },
        });
        if (request) queueMicrotask(() => loader.load(request));
        return loader;
    }

    function urlStream(address) {
        const view = dispatcher();
        const buffer = new ByteArray();
        let pending, connected = false;
        Object.defineProperties(view, {
            connected: { get: () => connected },
            bytesAvailable: { get: () => buffer.bytesAvailable },
            endian: { get: () => buffer.endian, set: value => { buffer.endian = value; } },
            objectEncoding: { get: () => buffer.objectEncoding, set: value => { buffer.objectEncoding = value; } },
            position: { get: () => buffer.position, set: value => { buffer.position = value; } },
        });
        for (const method of ["readBoolean", "readByte", "readUnsignedByte", "readShort", "readUnsignedShort", "readInt",
            "readUnsignedInt", "readFloat", "readDouble", "readUTF", "readUTFBytes", "readMultiByte", "readBytes", "readObject"])
            view[method] = buffer[method];
        view.close = () => { pending?.abort(); pending = undefined; connected = false; };
        view.load = async request => {
            view.close();
            buffer.clear();
            const operation = pending = new AbortController();
            let reader;
            try {
                const [url, options] = requestOptions(request, address);
                const response = await fetch(url, { ...options, signal: operation.signal });
                if (pending !== operation) return;
                connected = true;
                emit(view, "open");
                if (pending !== operation) return;
                emit(view, "httpStatus", { status: response.status });
                if (pending !== operation) return;
                if (!response.ok) throw new Error("HTTP " + response.status + " · " + url);
                const bytesTotal = Number(response.headers.get("content-length")) || 0;
                reader = response.body?.getReader();
                if (reader) {
                    for (;;) {
                        const chunk = await reader.read();
                        if (chunk.done || pending !== operation) break;
                        buffer.append(chunk.value);
                        emit(view, "progress", { bytesLoaded: buffer.length, bytesTotal });
                    }
                }
                if (pending === operation) { connected = false; emit(view, "complete"); }
            } catch (error) {
                if (pending === operation && error.name !== "AbortError") {
                    connected = false;
                    emit(view, "ioError", { text: error.message });
                }
            } finally {
                reader?.releaseLock();
                if (pending === operation) { pending = undefined; connected = false; }
            }
        };
        return view;
    }

    function localConnection() {
        const view = dispatcher();
        let name, listener, leaseTimer;
        const token = messageId();
        const key = value => "flashstudio:local:" + value;
        const storage = (method, ...args) => {
            try { return localStorage[method](...args); }
            catch { return null; }
        };
        const lease = value => {
            try { return JSON.parse(storage("getItem", key(value))); } catch { return null; }
        };
        const claim = () => storage("setItem", key(name), JSON.stringify({ token, until: Date.now() + 180000 }));
        const notify = (success, code) => emit(view, "status", { level: success ? "status" : "error", code });
        const receive = (method, params) => {
            if (typeof method !== "string" || !/^[A-Za-z_$][\w$]*$/.test(method) ||
                ["constructor", "prototype", "__proto__", "connect", "close", "send", "bindView", "dispatchEvent",
                    "addEventListener", "removeEventListener", "hasEventListener"].includes(method) || !Array.isArray(params)) return false;
            const handler = view.client?.[method];
            if (typeof handler !== "function") return false;
            try { handler.apply(view.client, params); return true; }
            catch (error) { emit(view, "asyncError", { text: error.message }); return false; }
        };
        Object.assign(view, {
            client: view, domain: location.hostname, isPerUser: true,
            connect(value) {
                value = String(value);
                if (!value || value.includes(":") || name || openConnections.has(value) || lease(value)?.until > Date.now())
                    throw new TypeError("Port LocalConnection déjà utilisé ou invalide : " + value);
                name = value;
                openConnections.set(name, receive);
                claim();
                leaseTimer = setInterval(claim, 30000);
                listener = new BroadcastChannel(key(name));
                listener.onmessage = ({ data }) => {
                    if (data?.id && Array.isArray(data.params))
                        listener.postMessage({ reply: data.id, ok: receive(data.method, data.params) });
                };
                window.addEventListener("pagehide", view.close);
            },
            close() {
                if (!name) return;
                listener?.close();
                clearInterval(leaseTimer);
                if (lease(name)?.token === token) storage("removeItem", key(name));
                openConnections.delete(name);
                name = null;
                window.removeEventListener("pagehide", view.close);
            },
            send(recipient, method, ...params) {
                recipient = String(recipient);
                if (recipient.includes(":")) {
                    emit(view, "securityError", { text: "LocalConnection est limité à la même origine web." });
                    return;
                }
                const target = openConnections.get(recipient);
                if (target) {
                    queueMicrotask(() => { const ok = target(method, params); notify(ok, "LocalConnection.Send." + (ok ? "Success" : "Failed")); });
                    return;
                }
                const channel = new BroadcastChannel(key(recipient)), id = messageId();
                const done = success => { clearTimeout(timeout); channel.close(); notify(success, "LocalConnection.Send." + (success ? "Success" : "Failed")); };
                const timeout = setTimeout(() => done(false), 1200);
                channel.onmessage = ({ data }) => { if (data?.reply === id) done(data.ok); };
                try { channel.postMessage({ id, method, params }); }
                catch (error) { done(false); emit(view, "asyncError", { text: error.message }); }
            },
        });
        return view;
    }
)JS" R"JS(
    function socket(xml = false) {
        const view = dispatcher();
        let ws, incoming = new ByteArray(), outgoing = new ByteArray(), xmlPending = "";
        const xmlDecoder = new TextDecoder();
        const failed = text => {
            emit(view, "ioError", { text });
            problem(new Error(text));
        };
        Object.assign(view, {
            timeout: 20000, endian: "bigEndian",
            connect(host, port = 0) {
                if (ws) view.close();
                incoming.clear(); outgoing.clear(); xmlPending = "";
                try {
                    const endpoint = socketEndpoint(host, port);
                    if (!endpoint) throw new Error("Route WebSocket manquante pour " + host + ":" + port + " dans network.json.");
                    const connection = new WebSocket(endpoint);
                    ws = connection;
                    connection.binaryType = "arraybuffer";
                    const expiry = setTimeout(() => {
                        if (ws === connection && connection.readyState === WebSocket.CONNECTING) {
                            connection.close();
                            failed("Délai de connexion WebSocket dépassé · " + endpoint);
                        }
                    }, view.timeout);
                    connection.onopen = () => { clearTimeout(expiry); if (ws === connection) emit(view, "connect"); };
                    connection.onclose = () => { clearTimeout(expiry); if (ws === connection) { ws = null; emit(view, "close"); } };
                    connection.onerror = () => { if (ws === connection) failed("Échec de connexion WebSocket · " + endpoint); };
                    connection.onmessage = ({ data }) => {
                        if (ws !== connection) return;
                        if (xml) {
                            xmlPending += typeof data === "string" ? data : xmlDecoder.decode(data, { stream: true });
                            if (xmlPending.length > 0x100000) { view.close(); emit(view, "ioError", { text: "Trame XMLSocket trop grande." }); return; }
                            const messages = xmlPending.split("\0");
                            xmlPending = messages.pop();
                            for (const text of messages) emit(view, "data", { text, data: text });
                        } else {
                            const bytes = typeof data === "string" ? new TextEncoder().encode(data) : new Uint8Array(data);
                            if (incoming.position) incoming = new ByteArray(incoming.bytes(incoming.position));
                            incoming.append(bytes);
                            emit(view, "socketData", { bytesLoaded: bytes.length, bytesTotal: incoming.bytesAvailable });
                        }
                    };
                } catch (error) { queueMicrotask(() => failed(error.message)); }
            },
            close() { ws?.close(); },
            flush() {
                if (!view.connected) throw new Error("Socket déconnecté.");
                if (outgoing.length) { ws.send(outgoing.bytes()); outgoing.clear(); }
            },
        });
        if (xml) view.send = value => {
            if (!view.connected) throw new Error("Socket déconnecté.");
            ws.send(String(value) + "\0");
        };
        Object.defineProperties(view, {
            connected: { get: () => ws?.readyState === WebSocket.OPEN },
            bytesAvailable: { get: () => incoming.bytesAvailable },
            bytesPending: { get: () => outgoing.length + (ws?.bufferedAmount ?? 0) },
        });
        for (const key of Object.getOwnPropertyNames(ByteArray.prototype)) {
            if (key.startsWith("read")) view[key] = (...args) => { incoming.endian = view.endian; return incoming[key](...args); };
            if (key.startsWith("write")) view[key] = (...args) => { outgoing.endian = view.endian; return outgoing[key](...args); };
        }
        return view;
    }

    const decodedSounds = new Map();
    const audioBudget = 24 * 1024 * 1024;
    const mediaVolumes = new Map();
    const blockedAudio = new Map();
    const volumeOf = value => Math.max(0, Math.min(1, Number(value?.volume) || 0));
    let context, masterGain, analysers, masterTransform = new SoundTransform(), decodedBytes = 0;
    function openAudio() {
        if (typeof AudioContext !== "function") return null;
        if (!context) {
            context = new AudioContext();
            masterGain = context.createGain();
            masterGain.gain.value = volumeOf(masterTransform);
            masterGain.connect(context.destination);
        }
        if (context.state === "suspended") context.resume().catch(() => {});
        return context;
    }
    function soundBuffer(url, ctx) {
        const cached = decodedSounds.get(url);
        if (cached) {
            decodedSounds.delete(url);
            decodedSounds.set(url, cached);
            return cached.result;
        }
        const entry = { bytes: 0 };
        const maxEncodedSize = 4 * 1024 * 1024;
        entry.result = fetch(url, { signal: AbortSignal.timeout?.(2500) }).then(response => {
            const length = Number(response.headers.get("Content-Length"));
            if (!response.ok || !(length > 0 && length <= maxEncodedSize)) {
                response.body?.cancel().catch(() => {});
                throw new Error("Le son est indisponible pour le décodage local.");
            }
            return response.arrayBuffer();
        }).then(bytes => ctx.decodeAudioData(bytes)).then(buffer => {
            if (decodedSounds.get(url) !== entry) return buffer;
            entry.bytes = buffer.length * buffer.numberOfChannels * 4;
            decodedBytes += entry.bytes;
            while (decodedBytes > audioBudget || decodedSounds.size > 64) {
                const first = decodedSounds.keys().next().value;
                decodedBytes -= decodedSounds.get(first).bytes;
                decodedSounds.delete(first);
            }
            return buffer;
        }, error => {
            if (decodedSounds.get(url) === entry) decodedSounds.delete(url);
            throw error;
        });
        decodedSounds.set(url, entry);
        return entry.result;
    }

    function computeSpectrum(output, fft = false, stretch = 0) {
        if (!(output instanceof ByteArray)) throw new TypeError("ByteArray attendu pour le spectre.");
        if (context && !analysers) {
            const splitter = context.createChannelSplitter(2);
            masterGain.connect(splitter);
            analysers = [0, 1].map(channel => {
                const analyser = context.createAnalyser();
                splitter.connect(analyser, channel);
                return analyser;
            });
        }
        const samples = new Float32Array(256);
        const stride = 2 ** Math.max(0, Math.min(3, stretch | 0));
        output.clear();
        for (let channel = 0; channel < 2; ++channel) {
            const analyser = analysers?.[channel];
            if (analyser) {
                analyser.fftSize = 512 * stride;
                const values = new Float32Array(fft ? analyser.frequencyBinCount : analyser.fftSize);
                if (fft) analyser.getFloatFrequencyData(values);
                else analyser.getFloatTimeDomainData(values);
                for (let i = 0; i < samples.length; ++i)
                    samples[i] = fft ? Math.min(1, 10 ** (values[i * stride] / 20)) : values[i * stride];
            }
            for (const value of samples) output.writeFloat(value);
        }
        output.position = 0;
    }

    function generatedChannel(sound, transform) {
        if (!sound.hasEventListener("sampleData") || !openAudio()) return null;
        const channel = dispatcher(), gain = context.createGain(), scheduled = new Set();
        const sampleRate = 44100;
        let next = context.currentTime, position = 0, pending, ended = false, stopped = false;
        let settings = transform;
        gain.gain.value = volumeOf(settings);
        gain.connect(masterGain);
        const stop = () => {
            if (stopped) return;
            stopped = true;
            clearTimeout(pending);
            for (const source of scheduled) { source.stop(); source.disconnect(); }
            scheduled.clear();
            gain.disconnect();
            channels.delete(channel);
        };
        const startedAt = next;
        soundChannelView(channel, () => Math.min(position / sampleRate, Math.max(0, context.currentTime - startedAt)) * 1000,
            () => settings, value => { settings = value; gain.gain.value = volumeOf(settings); }, stop);
        const finish = () => { channel.stop(); emit(channel, "soundComplete"); };
        const pump = () => {
            if (stopped) return;
            while (!ended && next < context.currentTime + 0.09 && scheduled.size < 4) {
                const data = new ByteArray();
                emit(sound, "sampleData", {position, data});
                if (stopped) return;
                const frames = Math.min(8192, Math.floor(data.length / 8));
                ended = frames < 2048;
                if (!frames) break;
                data.position = 0;
                const buffer = context.createBuffer(2, frames, sampleRate);
                const left = buffer.getChannelData(0), right = buffer.getChannelData(1);
                for (let i = 0; i < frames; ++i) { left[i] = data.readFloat(); right[i] = data.readFloat(); }
                const source = context.createBufferSource();
                source.buffer = buffer;
                source.connect(gain);
                source.onended = () => {
                    scheduled.delete(source);
                    source.disconnect();
                    if (!stopped && ended && !scheduled.size) finish();
                };
                scheduled.add(source);
                next = Math.max(next, context.currentTime);
                source.start(next);
                next += buffer.duration;
                position += frames;
            }
            if (!ended) pending = setTimeout(pump, 20);
            else if (!scheduled.size) finish();
        };
        channels.add(channel);
        soundChannels.add(channel);
        queueMicrotask(pump);
        return channel;
    }

    function sound(request, address, embedded) {
        const view = dispatcher();
        let source = embedded?.url, loader, decodedLength = 0;
        const timing = embedded?.timing;
        const soundError = (audio, address, detail) => {
            const url = new URL(address);
            const reason = detail || audio.error?.message;
            emit(view, "ioError", { text: "Son illisible : " + url.origin + url.pathname + (reason ? " — " + reason : "") });
        };
        const release = audio => {
            audio.pause();
            audio.removeAttribute("src");
            audio.load();
        };
        const sound = Object.assign(view, {
            isBuffering: false,
            load(request) {
                sound.close();
                embedded = null;
                decodedLength = 0;
                const [url] = requestOptions(request, address);
                source = url.href;
                const audio = new Audio(), events = new AbortController();
                const state = loader = { audio, events, playing: false, complete: false, live: false };
                const options = { signal: events.signal };
                sound.isBuffering = true;
                audio.preload = "auto";
                const checkDownload = () => {
                    if (audio.duration === Infinity) state.live = true;
                    if (state.live || state.complete || !(audio.duration > 0) || !Number.isFinite(audio.duration)) return;
                    const buffered = audio.buffered;
                    // A playable buffer is only the beginning of a download, especially for a live radio.
                    if (buffered.length === 1 && buffered.start(0) <= 0.02 && buffered.end(0) >= audio.duration - 0.02) {
                        state.complete = true;
                        emit(view, "complete");
                    }
                };
                for (const type of ["loadedmetadata", "durationchange", "progress", "suspend", "canplaythrough"])
                    audio.addEventListener(type, checkDownload, options);
                audio.addEventListener("canplay", () => { sound.isBuffering = false; checkDownload(); }, options);
                audio.addEventListener("waiting", () => { sound.isBuffering = true; }, options);
                audio.addEventListener("playing", () => { sound.isBuffering = false; }, options);
                audio.addEventListener("error", () => {
                    sound.isBuffering = false;
                    if (!state.playing) soundError(audio, source);
                }, { ...options, once: true });
                audio.src = source;
            },
            close() {
                if (loader) {
                    const state = loader;
                    loader = null;
                    state.events.abort();
                    if (!state.playing) release(state.audio);
                }
                sound.isBuffering = false;
            },
)JS" R"JS(            play(start = 0, loops = 0, transform = new SoundTransform(), end = 0, envelope = null) {
                if (!source) return generatedChannel(view, transform);
                const channel = dispatcher(), url = new URL(source);
                soundChannels.add(channel);
                let remaining = Math.max(0, Number(loops) | 0);
                const offset = Math.max(0, (Number(start) || 0) / 1000);
                let settings = transform, stopped = false, audio, loop, gain, playedAt, duration, envelopeNodes;
                const volume = () => volumeOf(settings);
                const syncMediaVolume = () => { audio.volume = volume() * volumeOf(masterTransform); };
                const stop = () => {
                    if (stopped) return;
                    stopped = true;
                    if (audio) {
                        if (loader?.audio === audio) sound.close();
                        release(audio);
                    }
                    if (loop) { loop.disconnect(); gain.disconnect(); loop.stop(); }
                    if (envelopeNodes) for (const node of envelopeNodes) node.disconnect();
                    channels.delete(channel);
                    mediaVolumes.delete(channel);
                    blockedAudio.delete(channel);
                };
                const finish = () => { channel.stop(); emit(channel, "soundComplete"); };
                soundChannelView(channel, () => loop ? (offset + (loop.loop ? (context.currentTime - playedAt) % duration :
                    Math.min(duration, context.currentTime - playedAt))) * 1000 : (audio?.currentTime ?? offset) * 1000,
                    () => settings, value => {
                        settings = value;
                        if (audio) syncMediaVolume();
                        if (gain) gain.gain.value = volume();
                    }, stop);
                const playMedia = () => {
                    if (stopped || audio) return;
                    const reuse = loader && !loader.playing && !loader.audio.error && loader.audio.src === url.href;
                    audio = reuse ? loader.audio : new Audio(url.href);
                    if (reuse) loader.playing = true;
                    mediaVolumes.set(channel, syncMediaVolume);
                    syncMediaVolume();
                    const seek = () => { audio.currentTime = offset; };
                    const play = () => {
                        blockedAudio.delete(channel);
                        audio.play().catch(error => {
                            if (stopped) return;
                            if (error.name === "NotAllowedError") { blockedAudio.set(channel, play); return; }
                            soundError(audio, url.href, error.message);
                            channel.stop();
                        });
                    };
                    if (offset && audio.readyState >= 1) seek();
                    else if (offset) audio.addEventListener("loadedmetadata", seek, { once: true });
                    audio.addEventListener("error", () => {
                        if (stopped) return;
                        soundError(audio, url.href);
                        channel.stop();
                    }, { once: true });
                    const next = () => {
                        if (stopped) return;
                        if (remaining-- > 0) { seek(); play(); }
                        else finish();
                    };
                    audio.addEventListener("ended", next);
                    if (end > 0) audio.addEventListener("timeupdate", () => { if (audio.currentTime * 1000 >= end) next(); });
                    play();
                };
                channels.add(channel);
                if (url.origin === location.origin && (embedded || remaining > 0 || end > 0) && openAudio()) {
                    soundBuffer(url.href, context).then(buffer => {
                        if (stopped) return;
                        // Flash embeds PCM sample counts and the decoder's MP3 priming offset separately.
                        const [rate, samples, priming] = embedded && timing || [];
                        const skip = rate ? Math.max(0, priming / rate) : 0;
                        const bound = samples && rate ? Math.min(buffer.duration, skip + samples / rate) : buffer.duration;
                        const first = Math.round((skip + offset) * buffer.sampleRate) / buffer.sampleRate;
                        const last = Math.round(Math.min(bound, end > 0 ? skip + end / 1000 : bound) * buffer.sampleRate) / buffer.sampleRate;
                        decodedLength = Math.max(0, bound - skip) * 1000;
                        duration = last - first;
                        if (!(duration > 0)) { finish(); return; }
                        const source = context.createBufferSource();
                        source.buffer = buffer;
                        source.loop = remaining > 0;
                        source.loopStart = first;
                        source.loopEnd = last;
                        gain = context.createGain();
                        gain.gain.value = volume();
                        source.onended = () => { if (!stopped) finish(); };
                        playedAt = context.currentTime;
                        if (envelope?.length) envelopeNodes = connectEnvelope(context, source, gain, envelope, playedAt);
                        else source.connect(gain);
                        gain.connect(masterGain);
                        source.start(playedAt, first, duration * (remaining + 1));
                        loop = source;
                    }, playMedia).catch(playMedia);
                } else playMedia();
                return channel;
            },
        });
        Object.defineProperties(sound, {
            length: { get: () => decodedLength || (embedded && timing?.[0] ? timing[1] / timing[0] * 1000 :
                Number.isFinite(loader?.audio.duration) ? loader.audio.duration * 1000 : 0) },
            url: { get: () => source ?? null },
        });
        if (request) sound.load(request);
        return sound;
    }

    return {
        urlLoader, urlStream, localConnection, socket, sound, requestOptions, fileReference, computeSpectrum,
        get masterTransform() { return new SoundTransform(masterTransform.volume, masterTransform.pan); },
        set masterTransform(value) {
            masterTransform = new SoundTransform(value?.volume, value?.pan);
            if (masterGain) masterGain.gain.value = volumeOf(masterTransform);
            for (const sync of mediaVolumes.values()) sync();
        },
        get masterVolume() { return volumeOf(masterTransform); },
        embeddedSound(url, timing) { return sound(null, undefined, { url, timing }); },
        resumeAudio() {
            if (context) openAudio();
            for (const play of [...blockedAudio.values()]) play();
        },
        isSoundChannel(value) { return soundChannels.has(value); },
        stopAll() { for (const channel of channels) channel.stop(); },
        navigate(request, target = "_self", address) {
            try {
                const [url] = requestOptions(request, address);
                if (target === "_self") location.assign(url);
                else window.open(url.href, target, "noopener");
            } catch (error) { problem(error); }
        },
    };
}
)JS";
}
