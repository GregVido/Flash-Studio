#pragma once

#include <string_view>

namespace flash::web
{
inline constexpr std::string_view media_runtime = R"JS(import { compressBytes, uncompressBytes, compressLzma, uncompressLzma } from "./compression.js";
import { as3Date, as3Errors } from "./builtins.js";
import { convertedStorageLayout } from "./as3.js";
import { streamInfo, peerStream } from "./groups.js";
import { flvPlayback, LegacyFlvCodec } from "./flv.js";
import { flvMessages, openRtmpSession, sharedEvent } from "./rtmp.js";

const byteIndex = /^(0|[1-9]\d*)$/;
const domainSubscription = Symbol("ActionScript domain memory subscription");
const domainBytes = Symbol("ActionScript domain memory access");
const workerBytes = Symbol("ActionScript shared worker bytes");
export const sharedBytes = array => array[workerBytes]();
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

const classAliases = new Map();
export function registerClassAlias(alias, type) {
    if (typeof type !== "function" || alias == null) throw new TypeError("Alias et classe AMF attendus.");
    classAliases.set(String(alias), type);
}
export function getClassByAlias(alias) {
    const type = classAliases.get(String(alias));
    if (!type) throw new ReferenceError("Alias AMF inconnu : " + alias);
    return type;
}
function amfAlias(value) {
    for (const [key, type] of classAliases) if (value instanceof type) return key;
    return "";
}
function amfField(object, key, value) {
    const layout = convertedStorageLayout(object);
    if (layout?.fields.has(key)) {
        // Restore through the AS3 slot or setter, not a shadow property on the JS proxy.
        object[key] = value;
    } else if (!layout || (layout.dynamic && !layout.declared.has(key))) {
        Object.defineProperty(object, key, {value, writable: true, enumerable: true, configurable: true});
    }
}
// Interface calls delegate to the registered AS3 object. Nested readObject/writeObject
// must share the enclosing AMF stream's tables, including a reference to the record itself.
const externalStream = Symbol("external stream");
export const IExternalizable = {
    [Symbol.hasInstance](value) {
        return value != null && "readExternal" in Object(value) && "writeExternal" in Object(value) &&
            typeof value.readExternal === "function" && typeof value.writeExternal === "function";
    },
    readExternal(object, input, read) {
        input[externalStream]("read", read, () => object.readExternal(input));
    },
    writeExternal(object, output, write) {
        output[externalStream]("write", write, () => object.writeExternal(output));
    },
};

let dynamicWriter = null;
export const ObjectEncoding = {
    AMF0: 0, AMF3: 3, DEFAULT: 3,
    get dynamicPropertyWriter() { return dynamicWriter; },
    set dynamicPropertyWriter(value) {
        if (value != null && typeof value.writeDynamicProperties !== "function") throw new TypeError("IDynamicPropertyWriter attendu.");
        dynamicWriter = value;
    },
};
export class DynamicPropertyOutput {
    #append;
    constructor(append) { this.#append = append; }
    writeDynamicProperty(key, value) {
        if (!this.#append) throw new Error("Écriture AMF terminée.");
        if (key == null || !String(key)) throw new TypeError("Clé AMF vide.");
        this.#append(String(key), value);
    }
    finish() { this.#append = null; }
}
export const dynamicProperties = {
    writeDynamicProperties(object, append) {
        const output = new DynamicPropertyOutput(append);
        try { dynamicWriter.writeDynamicProperties(object, output); }
        finally { output.finish(); }
    },
};
let byteArrayEncoding = 3;
const byteArrayTargets = new WeakMap();
export class ByteArray {
    #bytes;
    #view;
    #length = 0;
    #position = 0;
    #shared = false;
    #owned = true;
    #domains;
    #methods;
    // The proxy traps do not capture an instance. Only allocate a per-object
    // method cache when AS3 actually retrieves a bound function.
    static #handler = {
        get: (target, key) => {
            if (typeof key === "string" && key.charCodeAt(0) <= 57 && byteIndex.test(key)) {
                const index = Number(key);
                return index < target.length ? target.#bytes[index] : undefined;
            }
            const value = Reflect.get(target, key, target);
            if (typeof value !== "function") return value;
            const methods = target.#methods ??= new Map();
            let bound = methods.get(value);
            if (!bound) { bound = value.bind(target); methods.set(value, bound); }
            return bound;
        },
        set: (target, key, value) => {
            if (typeof key === "string" && key.charCodeAt(0) <= 57 && byteIndex.test(key)) {
                const index = Number(key);
                target.#reserve(index + 1);
                if (index >= target.#length) target.length = index + 1;
                target.#bytes[index] = value;
                return true;
            }
            return Reflect.set(target, key, value, target);
        },
    };
    endian = "bigEndian";
    static get defaultObjectEncoding() { return byteArrayEncoding; }
    static set defaultObjectEncoding(value) {
        value >>>= 0;
        if (value !== 0 && value !== 3) throw new RangeError("Encodage AMF invalide.");
        byteArrayEncoding = value;
    }
    objectEncoding = byteArrayEncoding;
    #shareable = false;
    get shareable() { return this.#shareable; }
    [workerBytes]() {
        if (!this.#shareable) throw new TypeError("ByteArray non partagé.");
        return this.#bytes.subarray(0,this.#length);
    }
    set shareable(value) {
        if (this.#shareable === Boolean(value)) return;
        if (value && typeof SharedArrayBuffer === "undefined")
            throw new as3Errors.ArgumentError("ByteArray.shareable indisponible.", 3806);
        this.#shareable = Boolean(value);
        this.#shared = true;
        this.#reserve(this.#length);
    }
    atomicCompareAndSwapIntAt(index, expected, replacement) {
        index |= 0;
        if (index < 0 || (index & 3) || index + 4 > this.#length) throw new RangeError("Adresse atomique invalide.");
        if (this.#shared) this.#reserve(this.#length);
        const words = new Int32Array(this.#bytes.buffer, this.#bytes.byteOffset + index, 1);
        return Atomics.compareExchange(words, 0, expected | 0, replacement | 0);
    }
    atomicCompareAndSwapLength(expected, replacement) {
        const previous = this.#length;
        if (previous === (expected >>> 0)) this.length = replacement >>> 0;
        return previous;
    }

    constructor(input, shared = false) {
        const bytes = input == null ? null : input instanceof Uint8Array ? input : new Uint8Array(input);
        if (bytes && bytes.byteLength > 0x10000000) throw new RangeError("Taille ByteArray invalide.");
        if (shared && bytes) {
            this.#owned = false;
            this.#bytes = bytes;
            this.#shareable = typeof SharedArrayBuffer !== "undefined" && bytes.buffer instanceof SharedArrayBuffer;
            this.#shared = !this.#shareable;
        } else {
            this.#bytes = new Uint8Array(Math.max(32, bytes?.length ?? 0));
            if (bytes) this.#bytes.set(bytes);
        }
        this.#length = bytes?.length ?? 0;
        this.#view = new DataView(this.#bytes.buffer, this.#bytes.byteOffset, this.#bytes.byteLength);
        const proxy = new Proxy(this, ByteArray.#handler);
        byteArrayTargets.set(proxy, this);
        return proxy;
    }
    #reserve(size) {
        if (!Number.isSafeInteger(size) || size < 0 || size > 0x10000000) throw new RangeError("Taille ByteArray invalide.");
        if (size > this.#bytes.length || this.#shared) {
            const capacity = size > this.#bytes.length ? Math.max(size, Math.min(this.#bytes.length * 2, 0x10000000)) : this.#length;
            const length = Math.max(size, capacity);
            const bytes = this.#shareable && typeof SharedArrayBuffer !== "undefined" ?
                new Uint8Array(new SharedArrayBuffer(length)) : new Uint8Array(length);
            bytes.set(this.#bytes.subarray(0, this.#length));
            this.#bytes = bytes;
            this.#view = new DataView(bytes.buffer);
            this.#shared = false;
            this.#owned = !this.#shareable;
            return true;
        }
        return false;
    }
    get length() { return this.#length; }
    set length(size) {
        size = Number(size);
        this.#validateDomainLength(size);
        // A fresh typed array is already zeroed. Only reused capacity can contain old data.
        // Large scratch arrays may shrink via length rather than clear().
        // Keep small buffers hot, and never detach borrowed or worker storage.
        if (size < this.#length && Number.isSafeInteger(size) && size >= 0 && !this.#shareable &&
            this.#bytes.length >= (size ? 1048576 : 65536) && size * 8 <= this.#bytes.length) {
            const previous = this.#bytes;
            const bytes = new Uint8Array(Math.max(size, 32));
            if (size) bytes.set(previous.subarray(0, size));
            if (this.#owned && typeof previous.buffer.transfer === "function") previous.buffer.transfer(0);
            this.#bytes = bytes;
            this.#view = new DataView(bytes.buffer);
            this.#shared = false;
            this.#owned = true;
        } else if (!this.#reserve(size) && size > this.#length) this.#bytes.fill(0, this.#length, size);
        this.#length = size;
        this.#position = Math.min(this.#position, size);
    }
    get position() { return this.#position; }
    set position(value) { this.#position = Number(value) >>> 0; }
    get bytesAvailable() { return Math.max(0, this.#length - this.#position); }
    clear() {
        this.length = 0;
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
        if (!this.#reserve(end) && this.#position > this.#length) this.#bytes.fill(0, this.#length, this.#position);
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
        if (!this.#reserve(end) && this.#position > this.#length) this.#bytes.fill(0, this.#length, this.#position);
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
        // TypedArray.set handles overlap. Externally visible bytes() still returns a copy.
        const source = byteArrayTargets.get(value);
        this.#out(source && source.bytes === ByteArray.prototype.bytes ?
            source.#bytes.subarray(offset, offset + length) : value.bytes(offset, offset + length));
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
        try {
            const target = byteArrayTargets.get(destination);
            if (target && target.writeBytes === ByteArray.prototype.writeBytes) target.#out(data);
            else destination.writeBytes(new ByteArray(data));
        } finally { destination.position = previous; }
    }
    #external;
    [externalStream](key, operation, call) {
        const previous = this.#external;
        this.#external = {[key]: operation};
        try { call(); }
        finally { this.#external = previous; }
    }
    writeObject(value) {
        if (this.#external?.write) return this.#external.write(value);
        const output = new ByteArray();
        if (this.objectEncoding === 0) writeAmf0(output, value);
        else if (this.objectEncoding === 3) writeAmf3(output, value);
        else throw new RangeError("Encodage AMF inconnu.");
        this.writeBytes(output);
    }
    readObject() {
        if (this.#external?.read) return this.#external.read();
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
        this.#owned = false;
        this.#bytes = bytes;
        this.#view = new DataView(bytes.buffer, bytes.byteOffset, bytes.byteLength);
        this.#length = bytes.length;
        this.#position = atEnd ? bytes.length : 0;
        this.#shared = this.#shareable || (bytes.byteOffset & 3) !== 0;
        if (this.#shared) this.#reserve(bytes.length);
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

function amf3Header(output, length, inline) {
    if (length > 0xfffffff) throw new RangeError("Valeur AMF3 trop grande.");
    writeU29(output, (length << 1) | inline);
}

function writeAmf3Text(output, strings, value) {
    if (strings.has(value)) return amf3Header(output, strings.get(value), 0);
    const bytes = utf8Encoder.encode(value);
    amf3Header(output, bytes.length, 1);
    if (bytes.length) {
        strings.set(value, strings.size);
        output.writeBytes(new ByteArray(bytes, true));
    }
}

function writeAmf3(output, input, {strings = new Map(), values = new Map()} = {}) {
    const header = (length, flag) => amf3Header(output, length, flag);
    const text = value => writeAmf3Text(output, strings, value);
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
        const layout = tag === 10 ? convertedStorageLayout(value) : null;
        if (tag === 9) header(value.length, 1);
        else {
            const alias = amfAlias(value);
            if (alias && value instanceof IExternalizable) {
                writeU29(output, 7); // Inline object, inline traits, external payload.
                text(alias);
                IExternalizable.writeExternal(value, output, nested => entry(nested, depth + 1));
                return;
            }
            // Inline object and traits. Declared values precede the optional dynamic tail.
            writeU29(output, ((layout?.fields.size ?? 0) << 4) | (layout && !layout.dynamic ? 3 : 11));
            text(alias);
            if (layout) {
                for (const key of layout.fields) text(key);
                for (const key of layout.fields) entry(value[key], depth + 1);
                if (!layout.dynamic) return;
            }
        }
        if (dynamicWriter && tag === 10)
            dynamicProperties.writeDynamicProperties(value, (name,item) => { text(name); entry(item, depth + 1); });
        else for (const key of Object.keys(value)) {
            if (!key || layout?.declared.has(key) || (tag === 9 && byteIndex.test(key) && Number(key) < value.length)) continue;
            text(key);
            entry(value[key], depth + 1);
        }
        text("");
        if (tag === 9) for (let index = 0; index < value.length; ++index) entry(value[index], depth + 1);
    };
    entry(input, 0);
}

function amf3Reference(table, index) {
    if (index >= table.length) throw new RangeError("Référence AMF3 invalide.");
    return table[index];
}

function readAmf3Text(input, strings) {
    const header = readU29(input), length = header >>> 1;
    if (!(header & 1)) return amf3Reference(strings, length);
    if (!length) return "";
    const value = input.readUTFBytes(length);
    strings.push(value);
    return value;
}

function readAmf3(input, {strings = [], objects = [], traits = []} = {}) {
    const text = () => readAmf3Text(input, strings);
    const field = (target, key, value) => {
        if (Array.isArray(target) && key === "length") throw new RangeError("Champ de tableau AMF3 invalide.");
        amfField(target, key, value);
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
        if (!(header & 1)) return amf3Reference(objects, length);
        if (tag === 8 || tag === 12) {
            if (tag === 12 && length > input.bytesAvailable) throw new RangeError("Fin des données AMF3.");
            const object = tag === 8 ? new as3Date(input.readDouble()) : new ByteArray();
            if (tag === 12 && length) input.readBytes(object, 0, length);
            objects.push(object);
            return object;
        }
        let object = tag === 9 ? [] : {};
        objects.push(object);
        if (tag === 9) {
            if (length > input.bytesAvailable) throw new RangeError("Fin des données AMF3.");
        } else {
            let trait;
            if (!(header & 2)) trait = amf3Reference(traits, header >>> 2);
            else {
                if ((header >>> 4) >= input.bytesAvailable) throw new RangeError("Traits AMF3 tronqués.");
                const alias = text();
                const names = Array.from({length: header >>> 4}, text);
                trait = {alias, external: Boolean(header & 4), dynamic: Boolean(header & 8), names};
                traits.push(trait);
            }
            if (trait.alias && classAliases.has(trait.alias)) {
                const type = classAliases.get(trait.alias);
                object = new type();
                objects[objects.length - 1] = object;
            }
            if (trait.external) {
                if (!(object instanceof IExternalizable)) throw new TypeError("Alias externe AMF3 inconnu : " + trait.alias);
                IExternalizable.readExternal(object, input, () => entry(depth + 1));
                return object;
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

)JS" R"JS(function writeAmf0(output, input, references = new Map(), amf3 = {strings: new Map(), values: new Map()}) {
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
            writeAmf3(output, value, amf3);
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
        const layout = array ? null : convertedStorageLayout(value);
        const alias = array ? "" : amfAlias(value);
        output.writeByte(array ? 8 : alias ? 16 : 3);
        if (array) output.writeUnsignedInt(value.length);
        if (alias) output.writeUTF(alias);
        if (layout) for (const key of layout.fields) { output.writeUTF(key); entry(value[key], depth + 1); }
        if (!layout || layout.dynamic) for (const key of Object.keys(value)) {
            if (layout?.declared.has(key)) continue;
            output.writeUTF(key);
            entry(value[key], depth + 1);
        }
        output.writeShort(0);
        output.writeByte(9);
    };
    entry(input, 0);
}

function readAmf0(input, all = false, {references = [], amf3 = {strings: [], objects: [], traits: []}} = {}) {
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
        if (tag === 17) return readAmf3(input, amf3);
        if (![3, 8, 10, 16].includes(tag)) throw new RangeError("Marqueur AMF0 non pris en charge : " + tag);
        const type = tag === 16 ? classAliases.get(input.readUTF()) : null;
        const object = tag === 8 || tag === 10 ? [] : type ? new type() : {};
        references.push(object);
        if (tag === 10) {
            const count = input.readUnsignedInt();
            if (count > input.bytesAvailable) throw new EOFError("Tableau AMF0 tronqué.", 2030);
            for (let i = 0; i < count; ++i) object.push(entry(depth + 1));
            return object;
        }
        if (tag === 8) input.readUnsignedInt(); // Advisory count; the terminator delimits the fields.
        for (;;) {
            const name = input.readUTF(), kind = input.readUnsignedByte();
            if (name === "" && kind === 9) break;
            if (Array.isArray(object) && name === "length") throw new RangeError("Champ de tableau AMF0 invalide.");
            amfField(object, name, entry(depth + 1, kind));
        }
        return object;
    };
    if (!all) return entry(0);
    const values = [];
    while (input.bytesAvailable) values.push(entry(0));
    return values;
}

)JS" R"JS(export function encodeSharedObject(name, data, encoding) {
    const output = new ByteArray();
    output.writeShort(0xbf);
    output.writeUnsignedInt(0);
    output.writeUTFBytes("TCSO");
    output.writeShort(4);
    output.writeUnsignedInt(0);
    output.writeUTF(name);
    output.writeUnsignedInt(encoding);
    const amf3 = {strings: new Map(), values: new Map()};
    const references = new Map();
    for (const key of Object.keys(data)) {
        if (encoding === 3) {
            writeAmf3Text(output, amf3.strings, key);
            writeAmf3(output, data[key], amf3);
        } else {
            output.writeUTF(key);
            writeAmf0(output, data[key], references, amf3);
        }
        output.writeByte(0);
    }
    const result = output.bytes();
    new DataView(result.buffer).setUint32(2, result.length - 6);
    return result;
}

export function decodeSharedObject(bytes) {
    const input = new ByteArray(bytes, true);
    if (input.readUnsignedShort() !== 0xbf || input.readUnsignedInt() !== bytes.length - 6 ||
        input.readUTFBytes(4) !== "TCSO" || input.readUnsignedShort() !== 4 || input.readUnsignedInt() !== 0)
        throw new IOError("En-tête de SharedObject invalide.");
    const name = input.readUTF(), encoding = input.readUnsignedInt();
    if (encoding !== 0 && encoding !== 3) throw new IOError("Encodage de SharedObject invalide.");
    const data = {};
    const amf3 = {strings: [], objects: [], traits: []}, amf0 = {references: [], amf3};
    while (input.bytesAvailable) {
        const key = encoding === 3 ? readAmf3Text(input, amf3.strings) : input.readUTF();
        const value = encoding === 3 ? readAmf3(input, amf3) : readAmf0(input, false, amf0);
        if (input.readUnsignedByte() !== 0) throw new IOError("Bloc de SharedObject invalide.");
        Object.defineProperty(data, key, {value, writable: true, enumerable: true, configurable: true});
    }
    return {name, encoding, data};
}

function encodeRtmpAmf(header, values, version) {
    const output = new ByteArray(), references = new Map();
    if (version === 3) output.writeByte(0); // Format selector for extended RTMP messages.
    for (const value of header) writeAmf0(output, value, references);
    const amf3 = {strings: new Map(), values: new Map()};
    for (const value of values) {
        if (version === 3) {
            output.writeByte(17);
            writeAmf3(output, value, amf3);
        } else writeAmf0(output, value, references);
    }
    return output.bytes();
}

)JS" R"JS(function encodeRtmpShared(name, version, persistent, events, encoding) {
    const output = new ByteArray();
    if (encoding === 3) output.writeByte(0);
    output.writeUTF(name);
    output.writeUnsignedInt(version);
    output.writeUnsignedInt(persistent ? 2 : 0);
    output.writeUnsignedInt(0);
    const amf0 = new Map(), amf3 = {strings: new Map(), values: new Map()};
    for (const event of events) {
        const body = new ByteArray();
        const writeValue = value => {
            if (encoding === 3) { body.writeByte(17); writeAmf3(body, value, amf3); }
            else writeAmf0(body, value, amf0);
        };
        if (event.type === sharedEvent.requestChange || event.type === sharedEvent.requestRemove) {
            body.writeUTF(event.name);
            if (event.type === sharedEvent.requestChange) writeValue(event.value);
        } else if (event.type === sharedEvent.send) {
            writeAmf0(body, event.name, amf0);
            for (const value of event.args) writeAmf0(body, value, amf0, amf3);
        }
        output.writeByte(event.type);
        output.writeUnsignedInt(body.length);
        if (body.length) output.writeBytes(body);
    }
    return output.bytes();
}

function decodeRtmpShared(data, type) {
    const input = new ByteArray(data, true);
    const selector = type === 16 ? input.readUnsignedByte() : 0;
    if (selector !== 0 && selector !== 3) throw new RangeError("Encodage SharedObject RTMP inconnu.");
    const amf3 = {strings: [], objects: [], traits: []};
    const amf0 = {references: [], amf3};
    const readName = stream => selector === 3 ? readAmf3Text(stream, amf3.strings) : stream.readUTF();
    const name = readName(input), version = input.readUnsignedInt(), flags = input.readUnsignedInt();
    input.readUnsignedInt();
    const events = [];
    while (input.bytesAvailable) {
        const event = input.readUnsignedByte(), length = input.readUnsignedInt();
        if (length > input.bytesAvailable) throw new EOFError("Événement SharedObject RTMP tronqué.");
        const body = new ByteArray(input.bytes(input.position, input.position + length), true);
        input.position += length;
        const readValue = () => selector === 3 ? readAmf3(body, amf3) : readAmf0(body, false, amf0);
        if (event === sharedEvent.change) {
            while (body.bytesAvailable) events.push({type: event, name: readName(body), value: readValue()});
        } else if (event === sharedEvent.success || event === sharedEvent.remove) {
            while (body.bytesAvailable) events.push({type: event, name: readName(body)});
        } else if (event === sharedEvent.send) {
            const handler = readValue(), args = [];
            if (typeof handler !== "string") throw new TypeError("Nom de rappel SharedObject invalide.");
            while (body.bytesAvailable) args.push(readValue());
            events.push({type: event, name: handler, args});
        } else if (event === sharedEvent.status) {
            const code = readName(body), level = body.bytesAvailable ? readName(body) : "error";
            events.push({type: event, code, level});
        } else if (event === sharedEvent.clear || event === sharedEvent.useSuccess) {
            events.push({type: event});
        }
    }
    return {name, version, flags, events};
}

const rtmpCodec = {
    encode: (method, transaction, object, values, version) =>
        encodeRtmpAmf([method, transaction, object], values, version),
    encodeData: (handler, values, version) => encodeRtmpAmf([handler], values, version),
    decode(data, type) {
        const input = new ByteArray(data, true);
        if (type === 17 && input.readUnsignedByte() !== 0) throw new RangeError("Format de commande RTMP inconnu.");
        return readAmf0(input, true);
    },
    metadataPrefix: Uint8Array.of(2, 0, 13, ...utf8Encoder.encode("@setDataFrame")),
    encodeShared: encodeRtmpShared,
    decodeShared: decodeRtmpShared,
};

const responseUrls = new WeakMap();
export function recordResponseUrl(request, response) {
    if (request instanceof URLRequest && response.url) responseUrls.set(request, response.url);
}
export class URLRequest {
    #digest = null;
    get digest() { return this.#digest; }
    set digest(value) {
        if (value != null && !/^[0-9a-f]{64}$/i.test(String(value))) throw new as3Errors.ArgumentError("Empreinte SHA-256 invalide.");
        this.#digest = value == null ? null : String(value).toUpperCase();
    }
    useRedirectedURL(source, wholeURL = false, pattern = null, replace = null) {
        if (!source?.url) throw new TypeError("URLRequest attendu.");
        const base = globalThis.location?.href ?? "http://localhost/";
        const target = new URL(responseUrls.get(source) ?? source.url,base);
        let value = target.href;
        if (!wholeURL) {
            const own = new URL(this.url,base);
            value = target.origin + own.pathname + own.search + own.hash;
        }
        this.url = pattern == null ? value : value.replace(pattern, replace ?? "");
    }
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

export function httpStatusFields(response) {
    return {status: response.status, redirected: response.redirected, responseURL: response.url,
        responseHeaders: Array.from(response.headers, ([name, value]) => new URLRequestHeader(name, value))};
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

function amfPacket(version, headers, method, response, args) {
    const packet = new ByteArray();
    const value = input => {
        const body = new ByteArray();
        if (version === 3) {
            body.writeByte(17);
            writeAmf3(body, input);
        } else writeAmf0(body, input);
        packet.writeUnsignedInt(body.length);
        packet.writeBytes(body);
    };
    packet.writeShort(version);
    packet.writeShort(headers.size);
    for (const [name, header] of headers) {
        packet.writeUTF(name);
        packet.writeBoolean(header.required);
        value(header.value);
    }
    packet.writeShort(1);
    packet.writeUTF(method);
    packet.writeUTF(response);
    value(args);
    return packet.bytes();
}

function readAmfPacket(bytes) {
    const packet = new ByteArray(bytes, true);
    const version = packet.readUnsignedShort();
    if (version !== 0 && version !== 3) throw new RangeError("Version de paquet AMF inconnue.");
    const value = () => {
        const length = packet.readUnsignedInt();
        if (length === 0xffffffff) return readAmf0(packet);
        if (!length || length > packet.bytesAvailable) throw new EOFError("Paquet AMF tronqué.", 2030);
        const body = new ByteArray();
        packet.readBytes(body, 0, length);
        return readAmf0(body);
    };
    const headers = [], messages = [];
    for (let count = packet.readUnsignedShort(); count; --count)
        headers.push({name: packet.readUTF(), required: packet.readBoolean(), data: value()});
    for (let count = packet.readUnsignedShort(); count; --count) {
        const target = packet.readUTF();
        packet.readUTF(); // The response URI belongs to the sender of this message.
        messages.push({target, data: value()});
    }
    return {headers, messages};
}

export class SoundTransform {
    constructor(volume = 1, pan = 0) { this.volume = Number(volume); this.pan = pan; }
    set pan(value) {
        this.leftToRight = this.rightToLeft = 0;
        this.leftToLeft = Math.sqrt(1 - Number(value));
        this.rightToRight = Math.sqrt(1 + Number(value));
    }
    get pan() { return this.leftToRight || this.rightToLeft ? 0 : 1 - this.leftToLeft * this.leftToLeft; }
    static copy(value, quantize = false) {
        const result = new SoundTransform(value?.volume, value?.pan);
        for (const key of ["leftToLeft","leftToRight","rightToLeft","rightToRight"])
            if (value?.[key] != null) result[key] = Number(value[key]);
        if (quantize) {
            for (const key of ["volume","leftToLeft","leftToRight","rightToLeft","rightToRight"])
                result[key] = Math.trunc(result[key] * 100) / 100;
        }
        return result;
    }
}

// Insert a channel matrix only when needed. Leave other connections (e.g. spectrum taps) intact.
function outputMix(ctx, input, output, initial) {
    let weights, merger, split, meters;
    input.connect(output);
    function apply(value) {
        input.gain.value = Math.max(0, Number(value.volume) || 0);
        const matrix = [value.leftToLeft, value.leftToRight, value.rightToLeft, value.rightToRight];
        if (!weights && matrix[0] === 1 && matrix[3] === 1 && !matrix[1] && !matrix[2]) return;
        if (!weights) {
            input.disconnect(output);
            input.channelCount = 2;
            input.channelCountMode = "explicit";
            split = ctx.createChannelSplitter(2);
            merger = ctx.createChannelMerger(2);
            input.connect(split);
            weights = matrix.map((_, i) => {
                const node = ctx.createGain();
                split.connect(node, i >> 1);
                node.connect(merger, 0, i & 1);
                return node;
            });
            merger.connect(output);
        }
        weights.forEach((weight,i) => { weight.gain.value = Number(matrix[i]) || 0; });
    }
    apply(initial);
    return {
        apply,
        peak(side) {
            if (!meters) {
                const splitter = ctx.createChannelSplitter(2);
                (merger ?? input).connect(splitter);
                meters = [0,1].map(index => {
                    const node = ctx.createAnalyser();
                    node.fftSize = 1024;
                    splitter.connect(node,index);
                    return {node, values:new Float32Array(node.fftSize)};
                });
            }
            const {node,values} = meters[side];
            node.getFloatTimeDomainData(values);
            let peak = 0;
            for (const value of values) peak = Math.max(peak,Math.abs(value));
            return peak;
        },
        disconnect() {
            input.disconnect();
            split?.disconnect();
            merger?.disconnect();
            for (const node of weights ?? []) node.disconnect();
            meters = null;
        },
    };
}

const setting = (n, low, high) => n === -1 ? -1 : Math.max(low, Math.min(high, Number(n) || 0));
export class VideoStreamSettings {
    #width = -1; #height = -1; #fps = -1;
    #interval = -1; #bandwidth = -1; #quality = -1;
    get codec() { return "Sorenson"; }
    get width() { return this.#width; }
    get height() { return this.#height; }
    get fps() { return this.#fps; }
    get bandwidth() { return this.#bandwidth; }
    get quality() { return this.#quality; }
    get keyFrameInterval() { return this.#interval; }
    setMode(width = -1, height = -1, fps = -1) {
        this.#width = setting(width | 0,1,1920);
        this.#height = setting(height | 0,1,1920);
        this.#fps = setting(fps,0,60);
    }
    setQuality(bandwidth = -1, quality = -1) {
        this.#bandwidth = setting(bandwidth | 0,0,0x7fffffff);
        this.#quality = setting(quality | 0,0,100);
    }
    setKeyFrameInterval(interval) { this.#interval = setting(interval | 0,1,300); }
}
export class H264VideoStreamSettings extends VideoStreamSettings {
    #profile = "baseline"; #level = "2.1";
    get codec() { return "H264Avc"; }
    get profile() { return this.#profile; }
    get level() { return this.#level; }
    setProfileLevel(profile, level) {
        if (!["baseline", "main"].includes(profile) ||
            !["1","1b","1.1","1.2","1.3","2","2.1","2.2","3","3.1","3.2","4","4.1","4.2","5","5.1"].includes(level))
            throw new RangeError("Profil ou niveau H.264 invalide.");
        this.#profile = profile;
        this.#level = level;
    }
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

export function soundChannelView(view, position, transform, setTransform, stop, peak = () => 0) {
    view.stop = stop;
    return Object.defineProperties(view, {
        position: { get: position },
        soundTransform: { get: () => SoundTransform.copy(transform()), set: value => setTransform(SoundTransform.copy(value)) },
        leftPeak: { get: () => peak(0) }, rightPeak: { get: () => peak(1) },
    });
}

function mediaPipe(address, {data, status, fail}) {
    const url = new URL(address);
    url.protocol = url.protocol === "https:" ? "wss:" : "ws:";
    const socket = new WebSocket(url);
    socket.binaryType = "arraybuffer";
    let active = true, queue = [], queued = 0;
    const close = () => {
        active = false;
        queue = [];
        queued = 0;
        socket.close();
    };
    const report = message => {
        if (!active) return;
        close();
        fail(new Error(message));
    };
    socket.addEventListener("open", () => {
        for (const payload of queue) socket.send(payload);
        queue = [];
        queued = 0;
    });
    socket.addEventListener("message", event => {
        if (!active) return;
        if (typeof event.data === "string") {
            const message = JSON.parse(event.data).event;
            if (message === "error") report("Le relais FFmpeg a interrompu le flux.");
            else {
                if (message === "end") close();
                status(message);
            }
        } else data?.(new Uint8Array(event.data));
    });
    socket.addEventListener("error", () => report("Connexion au relais média impossible."));
    socket.addEventListener("close", () => report("Le relais média a fermé la connexion."));
    const send = payload => {
        if (!active) return;
        const size = typeof payload === "string" ? payload.length : payload.byteLength ?? payload.size;
        if (queued + socket.bufferedAmount + size > 16 * 1024 * 1024) {
            report("Le relais média ne suit plus le débit de la source.");
            return;
        }
        if (socket.readyState === WebSocket.OPEN) socket.send(payload);
        else { queue.push(payload); queued += size; }
    };
    return {
        append(payload) {
            const size = payload.byteLength ?? payload.size;
            for (let offset = 0; offset < size; offset += 256 * 1024)
                send(payload.slice(offset, offset + 256 * 1024));
        },
        end: () => send("end"),
        close,
    };
}

export function mediaAdapters({ dispatcher, emit, resolve, socketEndpoint, rtmpEndpoint, rtmpSessionEndpoint, webmEndpoint, legacyEndpoint,
    capture, cameraSettings, microphoneSettings, problem, tagInfo, tag = value => value }) {
    const openConnections = new Map(), channels = new Set();
    const soundChannels = new WeakSet(), restricted = new Set();
    const netConnections = new WeakMap(), videoStreams = new WeakMap(), responders = new WeakMap();
    const monitors = new Set();
    function listStreams() {
        const result = [];
        for (const reference of monitors) {
            const stream = reference.deref();
            if (stream) result.push(stream);
            else monitors.delete(reference);
        }
        return result;
    }
    const monitorCleanup = new FinalizationRegistry(reference => monitors.delete(reference));
    let defaultObjectEncoding = 3;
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
        const options = { method, headers, body: body ?? undefined, credentials: "same-origin" };
        if (request?.digest) options.integrity = "sha256-" + btoa(String.fromCharCode(...request.digest.match(/../g).map(s=>parseInt(s,16))));
        return [url, options];
    };

)JS" R"JS(    function objectEncoding(value) {
        value >>>= 0;
        if (value !== 0 && value !== 3) throw new RangeError("Version AMF invalide.");
        return value;
    }

    function responder(result, status = null) {
        if (typeof result !== "function" || status !== null && typeof status !== "function")
            throw new TypeError("Callbacks Responder invalides.");
        const view = {};
        responders.set(view, {result, status});
        return view;
    }

    function remoteSharedObject(name, address, persistent, local) {
        const view = dispatcher(), data = local?.view.data ?? {};
        const changes = new Map(), messages = [];
        const localMethods = new Set(["clear", "close", "connect", "flush", "send", "setDirty", "setProperty",
            "addEventListener", "removeEventListener", "dispatchEvent", "hasEventListener", "willTrigger"]);
        let client = view, connection, subscription, generation = 0, version = 0, ready = false, rate = null, timer = null;
        const status = (code, level = "error", description) => emit(view, "netStatus", {info: {code, level, description}});
        const assign = (key, value) => Object.defineProperty(data, key, {value, writable: true, enumerable: true, configurable: true});
        const reset = () => { for (const key of Object.keys(data)) delete data[key]; };

        function flushUpdates() {
            clearTimeout(timer);
            timer = null;
            if (!ready || !subscription || (!changes.size && !messages.length)) return;
            subscription.send(version, [...changes.values(), ...messages]);
            changes.clear();
            messages.length = 0;
        }

        function schedule() {
            if (!ready || timer !== null || rate === 0 || !changes.size && !messages.length) return;
            timer = setTimeout(() => {
                try { flushUpdates(); }
                catch (error) { status("SharedObject.BadPersistence", "error", error.message); }
            }, rate === null ? 0 : 1000 / rate);
        }

        function close() {
            generation++;
            try { flushUpdates(); }
            finally {
                const link = subscription;
                subscription = connection = null;
                ready = false;
                try { link?.close(version); }
                finally { local?.save(false); }
            }
        }

        function receive(packet) {
            version = packet.version;
            const list = [], calls = [], statuses = [];
            let initialized = false;
            for (const event of packet.events) {
                const key = event.name;
                switch (event.type) {
                case sharedEvent.useSuccess: ready = initialized = true; break;
                case sharedEvent.clear: reset(); list.push({code: "clear"}); break;
                case sharedEvent.change: {
                    const oldValue = data[key];
                    assign(key, event.value);
                    list.push({code: "change", name: key, oldValue});
                    break;
                }
                case sharedEvent.remove: {
                    const oldValue = data[key];
                    delete data[key];
                    list.push({code: "delete", name: key, oldValue});
                    break;
                }
                case sharedEvent.success: list.push({code: "success", name: key}); break;
                case sharedEvent.status: statuses.push(event); break;
                case sharedEvent.send: calls.push(event); break;
                }
            }
            // Data queued before UseSuccess keeps its optimistic value after the initial snapshot.
            for (const request of changes.values()) {
                if (request.type === sharedEvent.requestRemove) delete data[request.name];
                else assign(request.name, request.value);
            }
            const current = generation;
            if (initialized || list.length) emit(view, "sync", {changeList: list});
            for (const event of statuses) {
                if (generation !== current) return;
                status(event.code, event.level);
            }
            for (const event of calls) {
                if (generation !== current) return;
                const key = event.name;
                try {
                    const callback = localMethods.has(key) || key in Object.prototype ? null : client[key];
                    if (typeof callback !== "function") throw new Error("Rappel SharedObject inconnu : " + key);
                    callback.apply(client, event.args);
                } catch (error) { emit(view, "asyncError", {text: String(error), error}); }
            }
            schedule();
        }

        function update(key, remove, value) {
            if (key == null) throw new as3Errors.TypeError("Nom de propriété SharedObject manquant.");
            key = String(key);
            if (remove) delete data[key];
            else assign(key, value);
            changes.set(key, {type: remove ? sharedEvent.requestRemove : sharedEvent.requestChange, name: key, value});
            schedule();
        }

        Object.defineProperties(view, {
            client: {get: () => client, set: value => {
                if (value == null) throw new as3Errors.TypeError("Client SharedObject invalide.");
                client = value;
            }},
            data: {get: () => data},
            fps: {set: value => {
                value = Number(value);
                if (!(value >= 0 && Number.isFinite(value))) throw new as3Errors.RangeError("Cadence SharedObject invalide.");
                flushUpdates();
                rate = value;
            }},
            objectEncoding: {get: () => connection?.objectEncoding ?? defaultObjectEncoding, set: () => {
                throw new as3Errors.ReferenceError("L’encodage d’un objet distant est en lecture seule.", 1074);
            }},
            size: {get: () => Object.keys(data).length ? encodeSharedObject(name, data, view.objectEncoding).length : 0},
        });
        return Object.assign(view, {
            connect(target) {
                const session = netConnections.get(target)?.session;
                if (!session) throw new as3Errors.ArgumentError("Une session NetConnection RTMP est nécessaire.");
                if (address && new URL(target.uri).href !== address)
                    throw new as3Errors.SecurityError("La connexion ne correspond pas à la portée du SharedObject.");
                if (connection === target) return;
                close();
                connection = target;
                version = 0;
                const attempt = generation;
                session.ready.then(() => {
                    if (attempt !== generation) return;
                    if (local) local.view.objectEncoding = target.objectEncoding;
                    subscription = session.subscribe(name, persistent, receive, () => {
                        if (attempt !== generation) return;
                        clearTimeout(timer);
                        timer = subscription = connection = null;
                        ready = false;
                    });
                }).catch(error => {
                    if (attempt !== generation) return;
                    connection = subscription = null;
                    status("SharedObject.BadPersistence", "error", error.message ?? error.description);
                });
            },
            close,
            clear() {
                changes.clear(); messages.length = 0;
                try { close(); }
                finally { reset(); local?.view.clear(); }
            },
            flush(minDiskSpace = 0) {
                flushUpdates();
                return local?.view.flush(minDiskSpace) ?? "flushed";
            },
            setDirty(key) { update(key, !Object.hasOwn(data, key), data[key]); },
            setProperty(key, value = null) {
                if (value != null && Object.hasOwn(data, key) && data[key] === value) return;
                update(key, value == null, value);
            },
            send(key, ...args) {
                if (typeof key !== "string" || !key || key.includes("/") || localMethods.has(key) || key in Object.prototype)
                    throw new as3Errors.ArgumentError("Nom de rappel SharedObject invalide.");
                messages.push({type: sharedEvent.send, name: key, args});
                flushUpdates();
            },
        });
    }

)JS" R"JS(    function netConnection(address = resolve, legacy = false) {
        const view = dispatcher();
        const streams = new Set();
        const transport = {streams, session:null, peer:null, maxPeers:8, peers:new Set()};
        let proxy = "none";
        netConnections.set(view, transport);
        const headers = new Map(), pending = new Set();
        let connected = false, uri = null, gateway = null, bridge = null;
        let encoding = defaultObjectEncoding, generation = 0, sequence = 0, client = view;
        const status = (code, level = "status", description) =>
            emit(view, "netStatus", {info: {code: "NetConnection." + code, level, description}});
        const disconnect = () => {
            connected = false;
            bridge = gateway = null;
            transport.peer = null;
            transport.peers.clear();
            for (const close of streams) close();
            const session = transport.session;
            transport.session = null;
            session?.close();
            for (const request of pending) request.abort();
            pending.clear();
        };
        const notify = (callbacks, key, value) => {
            const callback = callbacks?.[key];
            if (callback) {
                try { callback(value); }
                catch (error) { emit(view, "asyncError", {text: String(error), error}); }
            } else if (key === "status") {
                status("Call.Failed", "error", value?.description);
            }
        };
        async function exchange(request, url, bytes, response, callbacks) {
            try {
                const reply = await fetch(url, {method: "POST", headers: {"Content-Type": "application/x-amf"},
                    credentials: "same-origin", body: bytes, signal: request.signal});
                if (!reply.ok) throw new Error("HTTP " + reply.status);
                const reader = reply.body?.getReader();
                if (!reader) throw new Error("Réponse AMF vide.");
                const input = new ByteArray();
                try {
                    for (;;) {
                        const {value, done} = await reader.read();
                        if (done) break;
                        if (input.length + value.length > 16 * 1024 * 1024) throw new RangeError("Réponse AMF trop volumineuse.");
                        input.append(value);
                    }
                } finally { await reader.cancel().catch(() => {}); }
                if (request.signal.aborted) return;
                const packet = readAmfPacket(input.bytes());
                for (const header of packet.headers) {
                    const callback = Object.hasOwn(client, header.name) ? client[header.name] : null;
                    if (typeof callback === "function") callback.call(client, header.data);
                    else if (header.required) throw new Error("En-tête AMF obligatoire inconnu : " + header.name);
                    if (request.signal.aborted) return;
                }
                const message = packet.messages.find(item => item.target === response + "/onResult" ||
                    item.target === response + "/onStatus");
                if (!message) throw new Error("Réponse AMF sans identifiant correspondant.");
                notify(callbacks, message.target.endsWith("/onResult") ? "result" : "status", message.data);
            } catch (error) {
                if (!request.signal.aborted)
                    notify(callbacks, "status", {code: "NetConnection.Call.Failed", level: "error", description: error.message});
            } finally { pending.delete(request); }
        }
        // connect(null) creates a local playback session. AVM1 exposes two
        // zero-filled identifiers only for this mode, never for a network peer.
        const localPlayback = () => legacy && connected && uri === null;
        const unavailable = () => legacy ? undefined : null;
        const nonce = name => transport.session?.[name] ?? (localPlayback() ? "0".repeat(64) : unavailable());
        Object.defineProperties(view, {
            connected: {get: () => connected},
            ...(legacy ? {isConnected:{get:()=>connected}} : {}),
            connectedProxyType: {get: () => connected ? transport.session?.proxyType ?? "none" : null},
            proxyType: {get: () => proxy, set: value => {
                if (!["none","HTTP","CONNECT","best"].includes(value)) throw new TypeError("Proxy inconnu.");
                if (connected) throw new Error("Connexion déjà ouverte.");
                proxy = value;
            }},
            nearID: {get: () => transport.peer ?? transport.session?.nearID ?? null},
            farID: {get: () => transport.session?.farID ?? null},
            nearNonce: {get: () => nonce("nearNonce")},
            farNonce: {get: () => nonce("farNonce")},
            maxPeerConnections: {get: () => transport.maxPeers, set: n => { transport.maxPeers = Math.max(0,n|0); }},
            unconnectedPeerStreams: {get: () => [...transport.peers].filter(peer => !peer.peerStreams.length)},
            uri: {get: () => uri},
            protocol: {get: () => transport.peer ? "rtmfp" : gateway?.protocol.slice(0, -1) ?? (bridge ? new URL(uri).protocol.slice(0, -1) : localPlayback() ? "rtmp" : unavailable())},
            usingTLS: {get: () => legacy && !connected ? null : gateway?.protocol === "https:" || Boolean(bridge && /^rtmps:/i.test(uri))},
            client: {get: () => client, set: value => {
                if (value == null) throw new TypeError("Client NetConnection invalide.");
                client = value;
            }},
            objectEncoding: {get: () => encoding, set: value => {
                if (connected) throw new ReferenceError("La connexion est déjà ouverte.");
                encoding = objectEncoding(value);
            }},
        });
        return Object.assign(view, {
            connect(command = null, ...args) {
                const attempt = ++generation;
                disconnect();
                uri = command == null ? null : String(command);
                if (/^rtmfp:$/i.test(uri) && typeof BroadcastChannel !== "undefined") {
                    transport.peer = Array.from(crypto.getRandomValues(new Uint8Array(32)), n => n.toString(16).padStart(2,"0")).join("");
                    connected = true;
                    queueMicrotask(() => { if (attempt === generation) status("Connect.Success"); });
                    return;
                }
                const endpoint = uri === null ? null : rtmpSessionEndpoint(uri);
                if (endpoint) {
                    bridge = endpoint;
                    const session = openRtmpSession(endpoint, uri, encoding, args, rtmpCodec, {
                        command(method, parameters) {
                            const callback = !(method in Object.prototype) && method in Object(client) ? client[method] : null;
                            if (typeof callback === "function")
                                return callback.apply(client, parameters);
                            throw new Error("Méthode RTMP cliente inconnue : " + method);
                        },
                        status(info) { emit(view, "netStatus", {info}); },
                        closed(error) {
                            if (transport.session !== session || !connected) return;
                            transport.session = null;
                            connected = false;
                            bridge = null;
                            for (const close of streams) close();
                            status("Connect.Closed", "status", error.message);
                        },
                    });
                    transport.session = session;
                    session.ready.then(info => {
                        if (transport.session !== session) return;
                        connected = true;
                        emit(view, "netStatus", {info});
                    }, error => {
                        if (transport.session !== session) return;
                        transport.session = null;
                        bridge = null;
                        status("Connect.Failed", "error", error.description ?? error.message);
                    });
                    return;
                }
                bridge = uri === null ? null : rtmpEndpoint(uri);
                if (uri !== null && !bridge) {
                    try { gateway = address(uri); } catch { /* Unsupported transport. */ }
                }
                connected = uri === null || Boolean(bridge || gateway);
                queueMicrotask(() => {
                    if (attempt === generation)
                        status(connected ? "Connect.Success" : "Connect.Failed", connected ? "status" : "error");
                });
            },
            addHeader(name, mustUnderstand = false, value) {
                name = String(name);
                if (value === undefined) headers.delete(name);
                else headers.set(name, {required: Boolean(mustUnderstand), value});
            },
            call(method, handler, ...args) {
                const callbacks = responders.get(handler);
                if (handler != null && !callbacks) throw new TypeError("Responder ActionScript attendu.");
                if (transport.session) {
                    const attempt = generation;
                    transport.session.call(String(method), args, Boolean(callbacks)).then(result => {
                        if (attempt === generation) notify(callbacks, "result", result);
                    }, error => {
                        if (attempt === generation)
                            notify(callbacks, "status", error?.code ? error :
                                {code: "NetConnection.Call.Failed", level: "error", description: error?.message ?? String(error)});
                    });
                    return;
                }
                if (!gateway) {
                    const attempt = generation;
                    queueMicrotask(() => {
                        if (generation === attempt)
                            notify(callbacks, "status", {code: "NetConnection.Call.Failed", level: "error",
                                description: "Passerelle AMF HTTP indisponible."});
                    });
                    return;
                }
                const response = "/" + ++sequence;
                const bytes = amfPacket(encoding, headers, String(method), response, args);
                const request = new AbortController();
                pending.add(request);
                exchange(request, gateway, bytes, response, callbacks);
            },
            close() {
                const attempt = ++generation, wasConnected = connected;
                disconnect();
                uri = null;
                if (wasConnected) queueMicrotask(() => { if (attempt === generation) status("Connect.Closed"); });
            },
        });
    }

    function netStream(connection, peer, address = resolve, legacy = false) {
        let transport = netConnections.get(connection);
        if (!transport) throw new TypeError("Un NetStream nécessite un NetConnection.");
        let {streams} = transport;
        let fpsLimit = 0, lastFrame = -Infinity;
        const subscribers = new Set(), remotePeers = new Map();
        let direct = null;
        const tuning = {
            audioReliable:true, videoReliable:true, dataReliable:true, audioSampleAccess:false, videoSampleAccess:false,
            useHardwareDecoder:true, useJitterBuffer:false, multicastAvailabilitySendToAll:false,
            multicastAvailabilityUpdatePeriod:0.1, multicastFetchPeriod:0.1, multicastPushNeighborLimit:4,
            multicastRelayMarginDuration:0, multicastWindowDuration:8, maxPauseBufferTime:0,
        };
        const view = dispatcher();
        const reference = new WeakRef(view);
        monitors.add(reference);
        monitorCleanup.register(view, reference);
        const video = document.createElement("video");
        video.playsInline = true;
        video.preload = "auto";
        video.style.cssText = "width:100%;height:100%;object-fit:fill;display:block";
        const outputs = new Map(), queue = [];
        let client = view, playback = null, metadata = null, bufferTime = 0.1, policy = false;
        let backBufferTime = 30, maxBuffer = 0, inBufferSeek = false, settings = null;
        let camera = null, microphone = null, publication = null;
        let transform = new SoundTransform(), receiveAudio = true, receiveVideo = true;
        let cancelFrame = null;
        const status = (code, level = "status", details) =>
            emit(view, "netStatus", {info: {...details, code: "NetStream." + code, level}});
        const postStatus = (item, code, message) => queueMicrotask(() => {
            if (item === playback) finish(item, code, "error", message);
        });
        const syncVolume = () => {
            video.volume = volumeOf(transform) * volumeOf(masterTransform);
            video.muted = !receiveAudio || video.volume === 0;
        };
        const bufferLength = (ranges = video.buffered, behind = false) => {
            const time = video.currentTime;
            for (let i = 0; i < ranges.length; ++i)
                if (ranges.start(i) <= time && time <= ranges.end(i))
                    return behind ? time - ranges.start(i) : ranges.end(i) - time;
            return 0;
        };
        const listenForFrame = callback => {
            if (video.requestVideoFrameCallback) {
                const id = video.requestVideoFrameCallback(callback);
                return () => video.cancelVideoFrameCallback(id);
            }
            video.addEventListener("timeupdate", callback, {once: true});
            return () => video.removeEventListener("timeupdate", callback);
        };
        const mirror = () => {
            cancelFrame = null;
            if (!receiveVideo || (!fpsLimit && outputs.size < 2) || !outputs.size || !playback) return;
            const now = performance.now();
            if (fpsLimit && now - lastFrame < 1000 / fpsLimit - 1) {
                if (!playback.finished) cancelFrame = listenForFrame(mirror);
                return;
            }
            lastFrame = now;
            if (video.readyState >= 2 && video.videoWidth && video.videoHeight) {
                for (const {canvas, context} of outputs.values()) {
                    if (!context || canvas.parentNode === null) continue;
                    if (canvas.width !== video.videoWidth || canvas.height !== video.videoHeight) {
                        canvas.width = video.videoWidth;
                        canvas.height = video.videoHeight;
                    }
                    context.drawImage(video, 0, 0);
                }
            }
            if (!playback.finished) cancelFrame = listenForFrame(mirror);
        };
        const scheduleMirror = () => {
            cancelFrame?.();
            mirror();
        };
        const stop = () => {
            if (!playback) return;
            playback.events?.abort();
            playback.pipe?.close();
            playback.flv?.close();
            playback = metadata = null;
            streams.delete(close);
            blockedAudio.delete(view);
            mediaVolumes.delete(view);
            cancelFrame?.();
            cancelFrame = null;
            video.pause();
            video.removeAttribute("src");
            video.load();
            for (const {canvas, context} of outputs.values()) context?.clearRect(0, 0, canvas.width, canvas.height);
        };
)JS" R"JS(        function directChannel(name, target) {
            close();
            if (!name || (target && !/^[a-f0-9]{64}$/i.test(target))) throw new TypeError("Flux pair à pair invalide.");
            transport.peers.add(view);
            streams.add(close);
            direct = peerStream({transport, target, name:String(name), onStatus:status,
                onJoin(id) {
                    const subscriber = tag(netStream(connection,id,address),"NetStream");
                    if (!view.onPeerConnect(subscriber)) { subscriber.close(); return false; }
                    remotePeers.set(id,subscriber);
                    subscribers.add(subscriber);
                    return true;
                },
                onLeave(id) {
                    const subscriber = remotePeers.get(id);
                    if (subscriber) { subscribers.delete(subscriber); subscriber.close(); remotePeers.delete(id); }
                },
                onData(payload) {
                    try {
                        const [handler,...args] = rtmpCodec.decode(payload,payload[0] === 0 ? 17 : 18);
                        if (typeof handler === "string" && !(handler in Object.prototype) && handler in Object(client)
                            && typeof client[handler] === "function") client[handler](...args);
                    } catch (error) { emit(view,"asyncError",{text:String(error),error}); }
                }
            });
            if (direct.publishing) queueMicrotask(()=>{ if (direct?.publishing) status("Publish.Start"); });
        }
        const close = () => {
            if (direct) { direct.close(); direct = null; }
            transport.peers.delete(view);
            subscribers.clear();
            streams.delete(close);
            queue.length = 0;
            stop();
            stopPublication();
        };
        function stopPublication() {
            const item = publication;
            if (!item || item.stopping) return;
            item.stopping = true;
            if (item.recorder?.state === "recording") item.recorder.stop();
            else {
                item.controller?.abort();
                item.pipe?.close();
                item.publisher?.close();
                publication = null;
                if (!playback) streams.delete(close);
            }
            for (const track of item.media?.getTracks() ?? []) track.stop();
        }
        async function startPublication(item) {
            await Promise.resolve();
            if (publication !== item || item.stopping || item.opening || !camera && !microphone) return;
            item.opening = true;
            const fail = error => {
                item.controller?.abort();
                item.pipe?.close();
                item.publisher?.close();
                for (const track of item.media?.getTracks() ?? []) track.stop();
                if (publication === item) {
                    publication = null;
                    if (!playback) streams.delete(close);
                    status("Publish.Failed", "error", {description: error?.description ?? error?.message, details: item.name});
                }
            };
            const started = () => {
                if (publication !== item || item.startedAt != null) return;
                item.startedAt = performance.now();
                status("Publish.Start", "status", {details: item.name});
            };
            const finished = () => {
                if (publication !== item) return;
                publication = null;
                if (!playback) streams.delete(close);
                status("Unpublish.Success", "status", {details: item.name});
            };
            try {
                const constraints = cameraSettings(camera);
                if (constraints && settings) {
                    if (settings.width > 0) constraints.width = {ideal:settings.width};
                    if (settings.height > 0) constraints.height = {ideal:settings.height};
                    if (settings.fps > 0) constraints.frameRate = {ideal:settings.fps};
                }
                const media = await capture(constraints, microphoneSettings(microphone));
                if (publication !== item || item.stopping) {
                    for (const track of media.getTracks()) track.stop();
                    return;
                }
                item.media = media;
                const endpoint = new URL(item.session ? webmEndpoint : item.url);
                if (settings?.codec === "H264Avc") {
                    endpoint.searchParams.set("profile", settings.profile);
                    endpoint.searchParams.set("level", settings.level);
                }
                if (settings?.width > 0) endpoint.searchParams.set("width", settings.width);
                if (settings?.height > 0) endpoint.searchParams.set("height", settings.height);
                if (settings?.fps > 0) endpoint.searchParams.set("fps", settings.fps);
                if (settings?.keyFrameInterval > 0) endpoint.searchParams.set("gop", settings.keyFrameInterval);
                if (settings?.bandwidth > 0) endpoint.searchParams.set("kbps", Math.min(100000, Math.max(32, Math.round(settings.bandwidth / 125))));
                const format = media.getVideoTracks().length ?
                    (media.getAudioTracks().length ? "video/webm;codecs=vp8,opus" : "video/webm;codecs=vp8") : "audio/webm;codecs=opus";
                if (typeof MediaRecorder === "undefined" || !MediaRecorder.isTypeSupported(format))
                    throw new Error("Enregistreur WebM indisponible.");
                if (item.session) {
                    item.publisher = await item.session.publish(item.name, item.mode, {
                        signal: item.controller.signal,
                        fail,
                        status: info => {
                            if (publication === item) emit(view, "netStatus", {info});
                        },
                    });
                    if (publication !== item || item.stopping) {
                        item.publisher.close();
                        return;
                    }
                    const packets = flvMessages((type, timestamp, payload) => {
                        item.publisher.media(type, timestamp, payload);
                        if (type === 8 || type === 9) started();
                    });
                    item.pipe = mediaPipe(endpoint, {
                        fail,
                        data: data => {
                            try { packets.append(data); } catch (error) { fail(error); }
                        },
                        status: message => {
                            if (message !== "end") return;
                            try {
                                packets.end();
                                item.publisher.stop().then(finished, fail);
                            } catch (error) { fail(error); }
                        },
                    });
                } else {
                    item.pipe = mediaPipe(endpoint, {
                        fail,
                        status: message => {
                            if (message === "start") started();
                            if (message === "end") finished();
                        },
                    });
                }
                const bandwidth = settings?.bandwidth >= 0 ? settings.bandwidth : camera?.bandwidth;
                const quality = settings?.quality >= 0 ? settings.quality : camera?.quality;
                const interval = settings?.keyFrameInterval > 0 ? settings.keyFrameInterval : camera?.keyFrameInterval;
                item.recorder = new MediaRecorder(media, {mimeType:format,
                    videoBitsPerSecond: bandwidth > 0 ? Math.max(32000, bandwidth * 8) :
                        quality > 0 ? Math.max(32000, quality * 24000) : 1200000,
                    ...(interval > 0 ? {videoKeyFrameIntervalCount:interval} : {})});
                item.recorder.addEventListener("dataavailable", event => item.pipe.append(event.data));
                item.recorder.addEventListener("error", event => fail(event.error));
                item.recorder.addEventListener("stop", () => {
                    for (const track of media.getTracks()) track.stop();
                    item.pipe.end();
                });
                item.recorder.start(200);
            } catch (error) { fail(error); }
        }
        const play = item => {
            if (!item || item !== playback || item.paused || item.pending || item.finished) return;
            item.pending = true;
            blockedAudio.delete(view);
            video.play().catch(error => {
                if (item !== playback || item.paused || error.name === "AbortError") return;
                if (error.name === "NotAllowedError") blockedAudio.set(view, () => play(item));
                else finish(item, "Play.Failed", "error");
            }).finally(() => {
                item.pending = false;
                if (item.retry) {
                    item.retry = false;
                    if (video.paused) play(item);
                }
            });
        };
        const ready = (item, enough = false) => {
            if (video.readyState >= 3 && (item.started || enough || bufferLength() >= bufferTime)) play(item);
        };
        function finish(item, code = "Play.Stop", level = "status", message) {
            if (item !== playback || item.finished) return;
            item.finished = true;
            blockedAudio.delete(view);
            mediaVolumes.delete(view);
            video.pause();
            scheduleMirror();
            if (level === "error") {
                item.events?.abort();
                item.pipe?.close();
                item.flv?.close();
                video.removeAttribute("src");
                video.load();
            }
            status(code, level, {details: item.source, description: message});
            if (item === playback && queue.length) open(queue.shift());
        }

)JS" R"JS(        function makeFlv(item, converted = false) {
            video.removeAttribute("crossorigin");
            return flvPlayback(video, {
                backBufferTime: () => item.live || item.appendMode ? backBufferTime : Infinity,
                bufferChanged() {
                    if (item !== playback || item.finished) return;
                    if (!item.started && item.seek === null && video.currentTime === 0 && video.readyState >= 1 &&
                        video.buffered.length && video.buffered.start(0) > 0)
                        video.currentTime = video.buffered.start(0);
                    ready(item);
                },
                fail: error => {
                    if (error instanceof LegacyFlvCodec && item.prefix) {
                        const prefix = item.prefix;
                        item.prefix = null;
                        item.originalCodecs = {video: item.fileMetadata?.videocodecid, audio: item.fileMetadata?.audiocodecid};
                        try {
                            item.flv = makeFlv(item, true);
                            item.pipe = mediaPipe(legacyEndpoint, {
                                data: data => item.flv.append(data),
                                status: message => { if (message === "end") item.flv.end(); },
                                fail: failure => finish(item, "Play.Failed", "error", failure.message),
                            });
                            for (const block of prefix) item.pipe.append(block);
                        } catch (failure) { finish(item, "Play.Failed", "error", failure.message); }
                    } else finish(item, "Play.Failed", "error", error.message);
                },
                metadata: info => { item.fileMetadata = info; },
                seekPoint: item.appendMode && !converted ? (time, byteCount) => {
                    item.inSeekPoint = true;
                    try {
                        const callback = client?.onSeekPoint;
                        if (typeof callback === "function") callback.call(client, time, byteCount);
                    } catch (error) {
                        emit(view, "asyncError", {text: String(error), error});
                    } finally { item.inSeekPoint = false; }
                } : null,
                readMetadata(data) {
                    try {
                        const bytes = new ByteArray(data, true);
                        bytes.objectEncoding = 0;
                        const event = bytes.readObject();
                        if (event === "onMetaData") return bytes.readObject();
                        if (event === "onXMPData") item.xmp = bytes.readObject();
                    } catch { /* A metadata tag is optional for decoding. */ }
                    return null;
                },
            });
        }

        function appendFlv(item, data) {
            if (item.pipe) { item.pipe.append(data); return; }
            if (item.prefix) {
                item.prefix.push(data);
                if ((item.prefixSize += data.length) > 4 * 1024 * 1024) item.prefix = null;
            }
            item.flv.append(data);
            if (item.flv.configured()) item.prefix = null;
        }

        function endFlv(item) {
            if (item.pipe) item.pipe.end();
            else item.flv.end();
        }

        async function relayFlv(item, url) {
            let reader;
            try {
                const response = await fetch(url, {signal: item.events.signal});
                if (!response.ok || !response.body) {
                    finish(item, "Play.StreamNotFound", "error", "HTTP " + response.status);
                    return;
                }
                item.total = Number(response.headers.get("content-length")) || 0;
                reader = response.body.getReader();
                while (playback === item && !item.finished) {
                    const {value, done} = await reader.read();
                    if (done) {
                        item.total = item.loaded;
                        endFlv(item);
                        break;
                    }
                    item.loaded += value.length;
                    appendFlv(item, value);
                    await item.flv.drain();
                    while (playback === item && !item.finished && maxBuffer > bufferTime &&
                        bufferLength() > maxBuffer && item.seek == null)
                        await new Promise(resume => setTimeout(resume, 100));
                }
            } catch (error) {
                if (!item.events.signal.aborted) finish(item, "Play.Failed", "error", error.message);
            } finally {
                if (reader) await reader.cancel().catch(() => {});
            }
        }

        function open({source, start, length}) {
            stopPublication();
            stop();
            const item = {source, seek: start > 0 ? start : null, seekNotify: false,
                end: length >= 0 ? Math.max(start, 0) + length : Infinity, paused: false, pending: false, started: false,
                loaded: 0, total: 0, prefix: [], prefixSize: 0, appendMode: source === null && connection.uri === null};
            playback = item;
            if (!connection.connected || (peer != null && peer !== "connectToFMS")) {
                postStatus(item, "Play.Failed");
                return;
            }
            let url;
            try {
                if (connection.uri !== null) {
                    url = rtmpEndpoint(connection.uri, source);
                    if (!url) throw new TypeError();
                    item.live = start < 0;
                } else if (!item.appendMode) {
                    if (!source) throw new TypeError();
                    url = address(source);
                }
            } catch {
                postStatus(item, "Play.StreamNotFound");
                return;
            }
            item.events = new AbortController();
            const on = (name, callback) => video.addEventListener(name, callback, {signal: item.events.signal});
            item.applySeek = () => {
                if (item.seek === null) return;
                const seconds = item.seek;
                item.seek = null;
                if (seconds < 0 || seconds > video.duration) {
                    item.seekNotify = false;
                    status("Seek.InvalidTime", "error", {details: video.duration});
                } else if (seconds === video.currentTime) {
                    const notify = item.seekNotify;
                    item.seekNotify = false;
                    if (notify) status("Seek.Notify");
                } else video.currentTime = seconds;
            };
            on("loadedmetadata", () => {
                metadata = {...item.fileMetadata, width: video.videoWidth, height: video.videoHeight,
                    duration: Number.isFinite(video.duration) ? video.duration : item.fileMetadata?.duration ?? video.duration};
                item.applySeek();
                if (item !== playback) return;
                try {
                    const callback = client?.onMetaData;
                    if (typeof callback === "function") callback.call(client, {...metadata});
                } catch (error) {
                    emit(view, "asyncError", {text: String(error), error});
                }
            });
            on("canplay", () => ready(item));
            on("progress", () => { if (!item.started) ready(item); });
            on("canplaythrough", () => ready(item, true));
            on("playing", () => {
                item.frameSample = {time: performance.now(), frames: stats()?.totalVideoFrames ?? 0};
                if (!item.started) {
                    item.started = true;
                    status("Play.Start", "status", {details: source});
                    if (playback !== item) return;
                }
                if (item.waiting) {
                    item.waiting = false;
                    status("Buffer.Full");
                }
            });
            on("waiting", () => {
                if (item.started && !item.waiting && !item.paused && !item.finished) {
                    item.waiting = true;
                    status("Buffer.Empty");
                }
            });
            on("seeked", () => {
                if (item.seekNotify) {
                    item.seekNotify = false;
                    if (Math.abs(video.currentTime - item.requestedTime) <= 0.05) status("Seek.Notify");
                    else status("Seek.Failed", "error", {details: video.currentTime});
                }
            });
            on("timeupdate", () => {
                if (!video.paused && item.frameSample) {
                    const time = performance.now(), frames = stats()?.totalVideoFrames ?? 0;
                    const elapsed = time - item.frameSample.time;
                    if (elapsed >= 200) {
                        item.fps = Math.max(0, frames - item.frameSample.frames) * 1000 / elapsed;
                        item.frameSample = {time, frames};
                    }
                }
                if (video.currentTime >= item.end) finish(item);
            });
            on("ended", () => finish(item));
            on("error", () => finish(item, video.error?.code === 3 ? "Play.Failed" : "Play.StreamNotFound", "error"));
            streams.add(close);
            mediaVolumes.set(view, syncVolume);
            syncVolume();
            item.url = connection.uri === null ? url?.href : connection.uri;
            if (item.appendMode || connection.uri !== null || /\.flv$/i.test(url?.pathname ?? "")) {
                try {
                    item.flv = makeFlv(item);
                    if (url) relayFlv(item, url);
                } catch (error) {
                    postStatus(item, "Play.Failed", error.message);
                }
            } else {
                if (policy) video.crossOrigin = "anonymous";
                else video.removeAttribute("crossorigin");
                video.src = url.href;
            }
            scheduleMirror();
        }
        videoStreams.set(view, {
            video, listenForFrame,
            attach(output) {
                if (outputs.has(output)) return;
                outputs.set(output, {});
                this.refresh();
            },
            detach(output) {
                if (outputs.delete(output)) this.refresh();
            },
            refresh() {
                let primary = !fpsLimit;
                for (const [output, entry] of outputs) {
                    if (primary) {
                        entry.canvas = entry.context = null;
                    }
                    if (!primary && !entry.canvas) {
                        entry.canvas = document.createElement("canvas");
                        entry.canvas.style.cssText = video.style.cssText;
                        entry.context = entry.canvas.getContext("2d");
                    }
                    output(primary ? video : entry.canvas, receiveVideo);
                    primary = false;
                }
                if (primary) video.remove();
                scheduleMirror();
            },
        });
        const stats = () => video.getVideoPlaybackQuality?.();
        if (transport.peer) { transport.peers.add(view); streams.add(close); }
        if (legacy) {
            view.setBufferTime = value => { bufferTime = Math.max(0,Number(value) || 0); };
            if (legacy >= 10) view.getInfo = () => playback || publication ? view.info : undefined;
            if (legacy < 10) delete tuning.maxPauseBufferTime;
        }
        for (const key of Object.keys(tuning)) Object.defineProperty(view,key,{
            get: () => legacy && key === "maxPauseBufferTime" && !connection.connected ? undefined : tuning[key],
            set: value => {
                if (typeof tuning[key] === "boolean") tuning[key] = Boolean(value);
                else {
                    if (!Number.isFinite(+value) || +value < 0) throw new RangeError("Réglage NetStream invalide.");
                    tuning[key] = +value;
                }
            },
        });
        Object.defineProperties(view, {
            farID: {get: () => peer && peer !== "connectToFMS" && peer !== "directConnections" ? peer : connection.farID},
            farNonce: {get: () => connection.farNonce},
            nearNonce: {get: () => connection.nearNonce},
            peerStreams: {get: () => [...subscribers]},
            multicastInfo: {get: () => {
                if (!transport.peer) return null;
                if (direct) return tag(streamInfo(direct.info()),"NetStreamMulticastInfo");
                const rates = playback?.flv?.statistics() ?? {};
                return tag(streamInfo({...rates, bytesReceivedFromServer:playback?.loaded ?? 0}),"NetStreamMulticastInfo");
            }},
            client: {get: () => client, set: value => {
                if (value == null) throw new TypeError("Client NetStream invalide.");
                client = value;
            }},
            // AVM1 stream parameters are readable once the connection is open.
            checkPolicyFile: {get: () => legacy && !connection.connected ? undefined : policy, set: value => { policy = Boolean(value); }},
            ...(legacy ? {} : {
                bufferTime: {get: () => bufferTime, set: value => { bufferTime = Math.max(0, Number(value) || 0); }},
            }),
            bufferLength: {get: bufferLength},
            bufferTimeMax: {get: () => maxBuffer, set: v => { maxBuffer = Math.max(0, Number(v) || 0); }},
            inBufferSeek: {get: () => inBufferSeek, set: v => { inBufferSeek = connection.uri !== null && Boolean(v); }},
            liveDelay: {get: () => playback?.live && video.buffered.length ?
                Math.max(0, video.buffered.end(video.buffered.length - 1) - video.currentTime) : 0},
            videoStreamSettings: {get: () => camera ? settings : null, set: value => {
                if (value != null && !(value instanceof VideoStreamSettings)) throw new TypeError("VideoStreamSettings attendu.");
                settings = value;
            }},
            ...(!legacy || legacy >= 10 ? {backBufferTime: {
                get: () => legacy && !connection.connected ? undefined : backBufferTime,
                set: value => { backBufferTime = Math.max(0, Number(value) || 0); }
            }} : {}),
            backBufferLength: {get: () => bufferLength(video.buffered, true)},
            bytesLoaded: {get: () => playback?.loaded ?? 0},
            bytesTotal: {get: () => playback?.total ?? 0},
            videoCodec: {get: () => Number(playback?.originalCodecs?.video) ||
                (playback?.flv?.hasTrack("video") ? 7 : Number(metadata?.videocodecid) || 0)},
            audioCodec: {get: () => Number(playback?.originalCodecs?.audio) ||
                (playback?.flv?.hasTrack("audio") ? 10 : Number(metadata?.audiocodecid) || 0)},
            time: {get: () => publication?.startedAt != null ?
                (performance.now() - publication.startedAt) / 1000 : video.currentTime},
            currentFPS: {get: () => video.paused ? 0 : playback?.fps ?? 0},
            decodedFrames: {get: () => {
                const quality = stats();
                return quality ? quality.totalVideoFrames - quality.droppedVideoFrames : 0;
            }},
            objectEncoding: {get: () => {
                if (!connection.connected) throw new ReferenceError("La connexion est fermée.");
                return connection.uri === null ? defaultObjectEncoding : connection.objectEncoding;
            }},
            soundTransform: {get: () => SoundTransform.copy(transform),
                set: value => { transform = SoundTransform.copy(value); syncVolume(); }},
            info: {get: () => netStreamInfo({
                droppedFrames: stats()?.droppedVideoFrames ?? 0, metaData: metadata && {...metadata},
                uri: playback?.url ?? null, resourceName: playback?.source ?? null,
                videoBufferLength: video.videoWidth ? bufferLength() : 0, isLive: video.duration === Infinity,
                audioBufferLength: bufferLength(playback?.flv?.buffered("audio") ?? []),
                byteCount: playback?.loaded ?? 0,
                trackBytes: connection.uri !== null ? playback?.flv?.counts() : null,
                rates: connection.uri !== null ? playback?.flv?.statistics() : null, xmpData: playback?.xmp,
            })},
        });
        return Object.assign(view, {
            attach(next) {
                const nextTransport = netConnections.get(next);
                if (!nextTransport) throw new TypeError("NetConnection attendue.");
                if (next === connection) return;
                close();
                transport.peers.delete(view);
                connection = next; transport = nextTransport; streams = transport.streams;
                if (transport.peer) { transport.peers.add(view); streams.add(close); }
            },
            onPeerConnect(subscriber) {
                if (!transport.peer || !videoStreams.has(subscriber) || subscribers.size >= transport.maxPeers) return false;
                subscribers.add(subscriber);
                return true;
            },
            receiveVideoFPS(value) {
                if (!Number.isFinite(+value) || +value < 0) throw new RangeError("Cadence vidéo invalide.");
                fpsLimit = +value;
                lastFrame = -Infinity;
                videoStreams.get(view).refresh();
            },
            play(source, start = -2, length = -1, reset = true) {
                if (transport.peer) return directChannel(source,peer ?? "");
                const request = {source: source == null ? null : String(source), start: Number(start), length: Number(length)};
                if (reset) queue.length = 0;
                if (!reset && playback && !playback.finished) queue.push(request);
                else open(request);
            },
            attachCamera(value, snapshotMilliseconds = -1) {
                if (value != null && !cameraSettings(value)) throw new TypeError("Caméra ActionScript invalide.");
                if (snapshotMilliseconds >= 0) throw new RangeError("Capture RTMP ponctuelle indisponible.");
                camera = value;
                if (publication) startPublication(publication);
            },
            attachAudio(value) {
                if (value != null && !microphoneSettings(value)) throw new TypeError("Microphone ActionScript invalide.");
                microphone = value;
                if (publication) startPublication(publication);
            },
            publish(name = null, mode = "live") {
                if (transport.peer) {
                    if (name == null) return close();
                    if (mode !== "live" || camera || microphone) return status("Publish.Failed","error");
                    return directChannel(name,null);
                }
                stopPublication();
                if (name == null) return;
                name = String(name);
                mode = mode == null ? "live" : String(mode);
                const session = transport.session;
                const url = !session && mode === "live" && connection.uri && rtmpEndpoint(connection.uri, name, true);
                if (!connection.connected || !session && !url || !["live", "record", "append"].includes(mode) ||
                    !name || name.length > 512 || name.includes("\0")) {
                    status("Publish.BadName", "error", {description: "Mode ou destination de publication RTMP indisponible.", details: name});
                    return;
                }
                stop();
                publication = {name, mode, url, session, controller: new AbortController()};
                streams.add(close);
                startPublication(publication);
            },
            send(handler, ...values) {
                if (!direct?.publishing && (!publication?.publisher || publication.stopping))
                    throw new Error("NetStream.send nécessite une publication RTMP active.");
                if (typeof handler !== "string" || !handler || handler.includes("/") || handler.includes("\0"))
                    throw new TypeError("Nom de gestionnaire NetStream invalide.");
                if (direct?.publishing) direct.send(rtmpCodec.encodeData(handler,values,connection.objectEncoding));
                else publication.publisher.data(handler, values);
            },
            appendBytes(value) {
                if (!(value instanceof ByteArray)) throw new TypeError("ByteArray FLV invalide.");
                if (!playback?.appendMode || playback.finished) throw new Error("Appeler NetStream.play(null) avant appendBytes.");
                if (playback.needsReset || playback.inSeekPoint || !playback.flv) return;
                playback.loaded += value.length;
                appendFlv(playback, value.bytes());
            },
            appendBytesAction(action) {
                const item = playback;
                if (!item?.appendMode || !item.flv) throw new Error("Aucune séquence FLV ouverte.");
                switch (action) {
                    case "endSequence":
                        item.total = item.loaded;
                        endFlv(item);
                        break;
                    case "resetBegin": case "resetSeek": {
                        const configs = item.flv.configs(), origin = item.flv.origin();
                        item.pipe?.close();
                        item.pipe = null;
                        item.flv.close();
                        item.flv = makeFlv(item);
                        item.loaded = item.total = 0;
                        item.needsReset = item.finished = false;
                        mediaVolumes.set(view, syncVolume);
                        if (action === "resetSeek") item.flv.resumeAt(configs, origin);
                        else {
                            item.fileMetadata = item.xmp = null;
                            item.originalCodecs = null;
                            item.prefix = [];
                            item.prefixSize = 0;
                        }
                        break;
                    }
                    default: throw new RangeError("Action appendBytes invalide.");
                }
            },
            play2(options) {
                switch (options.transition) {
                    case null: case undefined: case "reset": case "append":
                        this.play(options.streamName, options.start, options.len, options.transition !== "append"); break;
                    case "stop": close(); break;
                    case "resume": this.resume(); break;
                    default: status("Play.Failed", "error", {details: options.streamName});
                }
            },
            pause() {
                if (!playback || playback.paused) return;
                playback.paused = true;
                blockedAudio.delete(view);
                video.pause();
                if (playback.started && !playback.finished) status("Pause.Notify");
            },
            resume() {
                if (!playback || !playback.paused) return;
                playback.paused = false;
                if (playback.pending) playback.retry = true;
                else play(playback);
                if (playback.started && !playback.finished) status("Unpause.Notify");
            },
            togglePause() { if (playback?.paused) this.resume(); else this.pause(); },
            step(frames) {
                if (!playback?.paused) return;
                const fps = Number(metadata?.framerate) || playback.fps || 30;
                const time = Math.max(0, video.currentTime + (frames | 0) / fps);
                video.currentTime = Number.isFinite(video.duration) ? Math.min(time, video.duration) : time;
            },
            seek(value) {
                const seconds = Number(value);
                if (!playback?.events || !Number.isFinite(seconds)) { status("Seek.Failed", "error"); return; }
                playback.seek = seconds;
                playback.requestedTime = seconds;
                playback.seekNotify = true;
                if (inBufferSeek && seconds >= video.currentTime - bufferLength(video.buffered, true) &&
                    seconds <= video.currentTime + bufferLength()) {
                    playback.applySeek();
                    return;
                }
                if (playback.appendMode) {
                    const item = playback;
                    item.needsReset = true;
                    item.seekNotify = false;
                    video.pause();
                    queueMicrotask(() => {
                        if (item === playback && item.needsReset) status("Seek.Notify");
                    });
                } else if (video.readyState >= 1) playback.applySeek();
            },
            close,
            dispose: close,
            receiveAudio(value) { receiveAudio = Boolean(value); syncVolume(); },
            receiveVideo(value) { receiveVideo = Boolean(value); videoStreams.get(view).refresh(); },
        });
    }

    function netStreamInfo(values = {}) {
        return tagInfo({
            get droppedFrames() { return values.droppedFrames ?? 0; },
            get byteCount() { return values.byteCount ?? 0; },
            get audioByteCount() { return values.trackBytes?.audio ?? 0; },
            get videoByteCount() { return values.trackBytes?.video ?? 0; },
            get dataByteCount() { return values.trackBytes?.data ?? 0; },
            get audioBytesPerSecond() { return values.rates?.incoming.audio ?? 0; },
            get videoBytesPerSecond() { return values.rates?.incoming.video ?? 0; },
            get dataBytesPerSecond() { return values.rates?.incoming.data ?? 0; },
            get currentBytesPerSecond() { return values.rates?.current ?? 0; },
            get maxBytesPerSecond() { return values.rates?.peak ?? 0; },
            get playbackBytesPerSecond() { return values.rates?.playback ?? 0; },
            get audioBufferByteLength() { return values.rates?.buffered.audio ?? 0; },
            get videoBufferByteLength() { return values.rates?.buffered.video ?? 0; },
            get dataBufferByteLength() { return values.rates?.buffered.data ?? 0; },
            get dataBufferLength() { return values.rates?.dataTime ?? 0; },
            // HTTP and the WebSocket bridge deliver ordered, reliable data. No RTMFP RTT or loss reports.
            get SRTT() { return 0; },
            get audioLossRate() { return 0; },
            get videoLossRate() { return 0; },
            get xmpData() { return values.xmpData ?? null; },
            get metaData() { return values.metaData ?? null; },
            get uri() { return values.uri ?? null; },
            get resourceName() { return values.resourceName ?? null; },
            get videoBufferLength() { return values.videoBufferLength ?? 0; },
            get audioBufferLength() { return values.audioBufferLength ?? 0; },
            get isLive() { return values.isLive ?? false; },
            toString() { return JSON.stringify(values); },
        });
    }

)JS" R"JS(    const legacyFiles = new WeakMap();
    function legacyFileAction(view,convert) { legacyFiles.get(view)?.(convert); }
    function fileReference(address = resolve, initial = null, legacy = false) {
        const view = dispatcher();
        let file = initial, pending = null, data = null;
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
        let original = null, converting = false;
        if (legacy) legacyFiles.set(view,convert => {
            if (!convert) {
                if (converting) pending?.abort();
                if (original) { file = original; data = original = null; }
                return;
            }
            if (!file || original || pending) return;
            const source = file;
            converting = true;
            void transfer(async signal=>{
                try {
                    const result = await convert(source,signal);
                    if (signal.aborted || source !== file || !result) return;
                    original = source;
                    data = null;
                    file = result;
                    converting = false;
                    complete(file.size);
                } finally { converting = false; }
            });
        });
        const select = selected => {
            original = null;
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
            creationDate: {get: () => file?.creationDate != null ? new as3Date(file.creationDate) : null},
            creator: {get: () => file?.creator ?? null},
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
                    if(loader.includeCredentials) options.credentials="include";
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
                    recordResponseUrl(request, response);
                    emit(view, "open");
                    emit(view, "httpStatus", httpStatusFields(response));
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
            diskCacheEnabled: { get: () => false },
            // URLStream.length counts disk-cached bytes. In-memory reads use bytesAvailable.
            length: { get: () => view.diskCacheEnabled ? buffer.length : 0 },
            bytesAvailable: { get: () => buffer.bytesAvailable },
            endian: { get: () => buffer.endian, set: value => { buffer.endian = value; } },
            objectEncoding: { get: () => buffer.objectEncoding, set: value => { buffer.objectEncoding = value; } },
            position: { get: () => buffer.position, set: value => { buffer.position = value; } },
        });
        for (const method of ["readBoolean", "readByte", "readUnsignedByte", "readShort", "readUnsignedShort", "readInt",
            "readUnsignedInt", "readFloat", "readDouble", "readUTF", "readUTFBytes", "readMultiByte", "readBytes", "readObject"])
            view[method] = buffer[method];
        view.close = () => { pending?.abort(); pending = undefined; connected = false; };
        view.stop = view.close;
        view.load = async request => {
            view.close();
            buffer.clear();
            const operation = pending = new AbortController();
            let reader;
            try {
                const [url, options] = requestOptions(request, address);
                if(view.includeCredentials) options.credentials="include";
                const response = await fetch(url, { ...options, cache: "no-store", signal: operation.signal });
                if (pending !== operation) return;
                recordResponseUrl(request, response);
                connected = true;
                emit(view, "open");
                if (pending !== operation) return;
                emit(view, "httpStatus", httpStatusFields(response));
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
        const domains = new Set([location.hostname]), insecure = new Set();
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
            allowDomain(...hosts) { for (const host of hosts.flat()) domains.add(String(host).toLowerCase()); },
            allowInsecureDomain(...hosts) { for (const host of hosts.flat()) insecure.add(String(host).toLowerCase()); },
            connect(value) {
                if (value == null) throw new as3Errors.TypeError("Nom LocalConnection manquant.", 2007);
                value = String(value);
                if (!value) throw new as3Errors.ArgumentError("Nom LocalConnection vide.", 2085);
                if (value.includes(":")) throw new as3Errors.ArgumentError("Nom LocalConnection invalide : " + value, 2004);
                // AS3 clients use catch (error:ArgumentError) to negotiate with the existing listener.
                if (name || openConnections.has(value) || lease(value)?.until > Date.now())
                    throw new as3Errors.ArgumentError("Port LocalConnection déjà utilisé : " + value, 2082);
                const channel = new BroadcastChannel(key(value));
                listener = channel;
                name = value;
                openConnections.set(name, receive);
                claim();
                leaseTimer = setInterval(claim, 30000);
                channel.onmessage = ({ data }) => {
                    if (data?.id && Array.isArray(data.params)) {
                        const ok = receive(data.method, data.params);
                        channel.postMessage({ reply: data.id, ok });
                    }
                };
                window.addEventListener("pagehide", view.close);
            },
            close() {
                if (!name) throw new as3Errors.ArgumentError("LocalConnection non connectée.", 2083);
                // A receiver can close or reconnect from inside its own AS3 callback.
                // Release the name now, but let the original channel acknowledge that call.
                const channel = listener;
                listener = null;
                channel.onmessage = null;
                queueMicrotask(() => channel.close());
                clearInterval(leaseTimer);
                if (lease(name)?.token === token) storage("removeItem", key(name));
                openConnections.delete(name);
                name = null;
                window.removeEventListener("pagehide", view.close);
            },
            send(recipient, method, ...params) {
                recipient = String(recipient);
                const prefix = recipient.split(":")[0].toLowerCase();
                if (recipient.includes(":") && prefix === location.hostname &&
                    (domains.has(prefix) || domains.has("*") || insecure.has(prefix))) recipient = recipient.slice(prefix.length+1);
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
    function socket(xml = false, secure = false, target = null) {
        const view = dispatcher(target);
        let ws, incoming = new ByteArray(), outgoing = new ByteArray(), xmlPending = "";
        const xmlDecoder = new TextDecoder();
        const failed = (text, type = "ioError") => {
            emit(view, type, { text });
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
                    if (secure && new URL(endpoint,location.href).protocol !== "wss:")
                        throw new as3Errors.SecurityError("SecureSocket requiert une route WSS vérifiée.");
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
                } catch (error) {
                    const kind = error instanceof as3Errors.SecurityError ? "securityError" : "ioError";
                    queueMicrotask(() => failed(error.message,kind));
                }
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
            objectEncoding: { get: () => outgoing.objectEncoding,
                set: value => { incoming.objectEncoding = outgoing.objectEncoding = objectEncoding(value); } },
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
    let context, masterGain, masterMix, analysers, masterTransform = new SoundTransform(), decodedBytes = 0;
    function openAudio() {
        if (typeof AudioContext !== "function") return null;
        if (!context) {
            context = new AudioContext();
            masterGain = context.createGain();
            masterMix = outputMix(context, masterGain, context.destination, masterTransform);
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
        let settings = SoundTransform.copy(transform);
        const mix = outputMix(context, gain, masterGain, settings);
        const stop = () => {
            if (stopped) return;
            stopped = true;
            clearTimeout(pending);
            for (const source of scheduled) { source.stop(); source.disconnect(); }
            scheduled.clear();
            mix.disconnect();
            channels.delete(channel);
        };
        const startedAt = next;
        soundChannelView(channel, () => Math.min(position / sampleRate, Math.max(0, context.currentTime - startedAt)) * 1000,
            () => settings, value => { settings = value; mix.apply(value); }, stop, side => stopped ? 0 : mix.peak(side));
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

)JS" R"JS(    // ID3v2.3/2.4 text frames. Keep parsing bounded by the advertised tag.
    function readID3(bytes, info) {
        const view=new DataView(bytes.buffer,bytes.byteOffset,bytes.byteLength);
        if (bytes.length<10 || view.getUint32(0)>>>8!==0x494433 || ![3,4].includes(bytes[3])) return;
        const size=i=>((bytes[i]&127)<<21)|((bytes[i+1]&127)<<14)|((bytes[i+2]&127)<<7)|(bytes[i+3]&127);
        const end=Math.min(bytes.length,10+size(6));
        const keys={TIT2:"songName",TALB:"album",TPE1:"artist",TRCK:"track",TCON:"genre",TYER:"year",TDRC:"year",COMM:"comment"};
        for(let i=10;i+10<=end;){
            const name=String.fromCharCode(...bytes.subarray(i,i+4));
            const length=bytes[3]===4?size(i+4):view.getUint32(i+4);
            i+=10;
            if(!length||i+length>end) break;
            const key=keys[name];
            if(key) {
                const enc=["windows-1252","utf-16le","utf-16be","utf-8"][bytes[i]];
                const first=i+(key==="comment"?4:1);
                if(enc && first<i+length) {
                    const text=new TextDecoder(enc).decode(bytes.subarray(first,i+length)).replace(/\0+$/,"");
                    info[key]=key==="comment"?text.slice(text.indexOf("\0")+1):text;
                }
            }
            i+=length;
        }
    }
    function sound(request, address, embedded) {
        let stored=null, prepared=null, cursor=0, byteLength=0, revision=0;
        const id3={songName:null,album:null,artist:null,track:null,genre:null,year:null,comment:null};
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
            loadPCMFromByteArray(bytes, count, format = "float", stereo = true, sampleRate = 44100) {
                const channels = stereo ? 2 : 1, step = format === "short" ? 2 : 4;
                count = Math.trunc(count);
                if (!(bytes instanceof ByteArray) || !["float","short"].includes(format) ||
                    !(count > 0) || !(sampleRate > 0) || count > 16777216 || count*channels*step > bytes.bytesAvailable)
                    throw new RangeError("Invalid PCM input");
                const rate = Number(sampleRate);
                const raw = bytes.bytes(bytes.position,bytes.position+count*channels*step);
                const input = new DataView(raw.buffer, raw.byteOffset, raw.byteLength);
                const buffer = new AudioBuffer({length:count,numberOfChannels:channels,sampleRate:rate});
                for (let channel=0;channel<channels;channel++) {
                    const track=buffer.getChannelData(channel);
                    for (let i=0,offset=channel*step;i<count;i++,offset+=channels*step) {
                        const value = step===2 ? input.getInt16(offset,true)/32768 : input.getFloat32(offset,true);
                        track[i]=Number.isFinite(value)?Math.max(-1,Math.min(1,value)):0;
                    }
                }
                bytes.position+=raw.byteLength;
                sound.close();
                embedded=null;source=null;cursor=0;
                stored=buffer; prepared=Promise.resolve(buffer); byteLength=count*channels*2;
                decodedLength=count*1000/rate;
            },
            loadCompressedDataFromByteArray(bytes, count) {
                count = Math.trunc(count);
                if (!(bytes instanceof ByteArray) || !(count > 0 && count <= bytes.bytesAvailable && count <= 67108864))
                    throw new RangeError("Invalid compressed audio");
                const chunk=bytes.bytes(bytes.position,bytes.position+count);
                bytes.position+=count;
                sound.close();
                embedded=null;source=null;cursor=0;stored=null;byteLength=count;decodedLength=0;
                readID3(chunk,id3);
                const serial=revision;
                const decoder=new OfflineAudioContext(2,1,44100);
                prepared=decoder.decodeAudioData(chunk.buffer);
                prepared.then(buffer=>{
                    if (serial!==revision)return;
                    stored=buffer;decodedLength=buffer.duration*1000;
                    emit(sound,"complete");
                }, error=>{ if (serial===revision) emit(sound,"ioError",{text:error.message}); });
            },
            extract(target, length, start = -1) {
                if (!(target instanceof ByteArray)) throw new TypeError("Expected ByteArray");
                if (!stored) return 0;
                const first = start<0 ? cursor : Math.trunc(start);
                const count = Math.max(0,Math.min(Math.trunc(length),Math.floor(stored.duration*44100)-first));
                if (!Number.isFinite(count) || count===0)return 0;
                const left=stored.getChannelData(0), right=stored.numberOfChannels>1 ? stored.getChannelData(1) : left;
                const ratio=stored.sampleRate/44100;
                for(let i=0;i<count;i++){
                    const position=(first+i)*ratio, index=Math.floor(position);
                    const next=Math.min(index+1,left.length-1), f=position-index;
                    target.writeFloat(left[index]+f*(left[next]-left[index]));
                    target.writeFloat(right[index]+f*(right[next]-right[index]));
                }
                cursor=first+count;
                return count;
            },
            load(request) {
                sound.close();
                stored=null;prepared=null;cursor=byteLength=0;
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
                revision++;
                if (loader) {
                    const state = loader;
                    loader = null;
                    state.events.abort();
                    if (!state.playing) release(state.audio);
                }
                sound.isBuffering = false;
            },
)JS" R"JS(            play(start = 0, loops = 0, transform = new SoundTransform(), end = 0, envelope = null) {
                if (!source && !prepared) return generatedChannel(view, transform);
                const channel = dispatcher(), url = source ? new URL(source) : null;
                soundChannels.add(channel);
                let remaining = Math.max(0, Number(loops) | 0);
                const offset = Math.max(0, (Number(start) || 0) / 1000);
                let settings = SoundTransform.copy(transform), stopped = false, audio, loop, gain, mix, playedAt, duration, envelopeNodes;
                const volume = () => volumeOf(settings);
                const syncMediaVolume = () => { audio.volume = volume() * volumeOf(masterTransform); };
                if (sound.isURLInaccessible) restricted.add(channel);
                const stop = () => {
                    if (stopped) return;
                    stopped = true;
                    if (audio) {
                        if (loader?.audio === audio) sound.close();
                        release(audio);
                    }
                    if (loop) { loop.disconnect(); mix.disconnect(); loop.stop(); }
                    if (envelopeNodes) for (const node of envelopeNodes) node.disconnect();
                    channels.delete(channel);
                    restricted.delete(channel);
                    mediaVolumes.delete(channel);
                    blockedAudio.delete(channel);
                };
                const finish = () => { channel.stop(); emit(channel, "soundComplete"); };
                soundChannelView(channel, () => loop ? (offset + (loop.loop ? (context.currentTime - playedAt) % duration :
                    Math.min(duration, context.currentTime - playedAt))) * 1000 : (audio?.currentTime ?? offset) * 1000,
                    () => settings, value => {
                        settings = value;
                        if (audio) syncMediaVolume();
                        mix?.apply(value);
                    }, stop, side => stopped ? 0 : mix?.peak(side) ?? 0);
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
                if ((prepared || (url.origin === location.origin && (embedded || remaining > 0 || end > 0))) && openAudio()) {
                    const serial=revision;
                    const failed = prepared ? stop : playMedia;
                    (prepared ?? soundBuffer(url.href, context)).then(buffer => {
                        if (revision===serial && !stored) stored=buffer;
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
                        mix = outputMix(context, gain, masterGain, settings);
                        source.onended = () => { if (!stopped) finish(); };
                        playedAt = context.currentTime;
                        if (envelope?.length) envelopeNodes = connectEnvelope(context, source, gain, envelope, playedAt);
                        else source.connect(gain);
                        source.start(playedAt, first, duration * (remaining + 1));
                        loop = source;
                    }, failed).catch(failed);
                } else playMedia();
                return channel;
            },
        });
        Object.defineProperties(sound, {
            bytesLoaded:{get:()=>byteLength}, bytesTotal:{get:()=>byteLength},
            id3:{get:()=>id3},
            isURLInaccessible:{get:()=>!!source && new URL(source).origin!==location.origin},
            length: { get: () => decodedLength || (embedded && timing?.[0] ? timing[1] / timing[0] * 1000 :
                Number.isFinite(loader?.audio.duration) ? loader.audio.duration * 1000 : 0) },
            url: { get: () => source ?? null },
        });
        if (request) sound.load(request);
        return sound;
    }

    return {
        urlLoader, urlStream, localConnection, socket, sound, requestOptions, fileReference, legacyFileAction, computeSpectrum, listStreams,
        netConnection, netStream, netStreamInfo, responder, remoteSharedObject,
        transport: connection => netConnections.get(connection),
        openAudio,
        streamFeed: value => videoStreams.get(value),
        get defaultObjectEncoding() { return defaultObjectEncoding; },
        set defaultObjectEncoding(value) { defaultObjectEncoding = objectEncoding(value); },
        get masterTransform() { return SoundTransform.copy(masterTransform); },
        set masterTransform(value) {
            masterTransform = SoundTransform.copy(value, true);
            masterMix?.apply(masterTransform);
            for (const sync of mediaVolumes.values()) sync();
        },
        get restrictedAudio() { return restricted.size !== 0; },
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
