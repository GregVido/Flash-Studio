#pragma once

#include <string_view>

namespace flash::web
{
inline constexpr std::string_view stage3d_runtime = R"JS(
const lanes = "xyzw";
function translateAGAL(data, fragment, samplers) {
    const bytes = data.bytes();
    const code = new DataView(bytes.buffer, bytes.byteOffset, bytes.byteLength);
    if (bytes.length < 31 || bytes[0] !== 0xa0 || bytes[5] !== 0xa1 || bytes[6] !== Number(fragment) ||
        code.getUint32(1, true) !== 1 || (bytes.length - 7) % 24 !== 0 || bytes.length > 7 + 24 * 200)
        throw new Error("Programme AGAL 1 invalide.");
    const external = new Set(), temporary = new Set(), instructions = [];
    const reg = (kind, index) => {
        if (kind === 3 && index === 0) return fragment ? "gl_FragColor" : "gl_Position";
        const name = ["a", fragment ? "fc" : "vc", "t", null, "v"][kind];
        if (!name || index > (kind === 1 ? (fragment ? 27 : 127) : 7) || (fragment && kind === 0))
            throw new Error("Registre AGAL non pris en charge.");
        const register = name + index;
        if (kind === 2) temporary.add(register);
        else external.add((kind === 0 ? "attribute" : kind === 1 ? "uniform" : "varying") + " vec4 " + register + ";");
        return register;
    };
    const source = (offset, row = 0) => {
        if (bytes[offset + 7] & 0x80) throw new Error("Adressage AGAL indirect non pris en charge.");
        const name = reg(bytes[offset + 4] & 15, code.getUint16(offset, true) + row);
        const mask = bytes[offset + 3];
        return name + "." + [...lanes].map((_, i) => lanes[(mask >>> (2 * i)) & 3]).join("");
    };
    const operands = {
        0x00: a => a, 0x01: (a, b) => a + " + " + b, 0x02: (a, b) => a + " - " + b,
        0x03: (a, b) => a + " * " + b, 0x04: (a, b) => a + " / " + b, 0x05: a => "vec4(1.0) / " + a,
        0x06: (a, b) => "min(" + a + ", " + b + ")", 0x07: (a, b) => "max(" + a + ", " + b + ")",
        0x08: a => "fract(" + a + ")", 0x09: a => "sqrt(" + a + ")", 0x0a: a => "inversesqrt(" + a + ")",
        0x0b: (a, b) => "pow(" + a + ", " + b + ")", 0x0c: a => "log2(" + a + ")", 0x0d: a => "exp2(" + a + ")",
        0x0f: a => "sin(" + a + ")", 0x10: a => "cos(" + a + ")",
        0x12: (a, b) => "vec4(dot((" + a + ").xyz, (" + b + ").xyz))",
        0x13: (a, b) => "vec4(dot(" + a + ", " + b + "))",
        0x14: a => "abs(" + a + ")", 0x15: a => "-" + a, 0x16: a => "clamp(" + a + ", 0.0, 1.0)",
        0x0e: a => "vec4(normalize((" + a + ").xyz), 1.0)",
        0x11: (a,b) => "vec4(cross((" + a + ").xyz, (" + b + ").xyz), 1.0)",
        0x29: (a,b) => "vec4(greaterThanEqual(" + a + "," + b + "))",
        0x2a: (a,b) => "vec4(lessThan(" + a + "," + b + "))",
        0x2c: (a,b) => "vec4(equal(" + a + "," + b + "))",
        0x2d: (a,b) => "vec4(notEqual(" + a + "," + b + "))",
    };
    for (let offset = 7; offset < bytes.length; offset += 24) {
        const opcode = code.getUint32(offset, true), expression = operands[opcode];
        const left = source(offset + 8);
        if (opcode === 0x27 && fragment) {
            instructions.push("if (any(lessThan(" + left + ",vec4(0.0)))) discard;");
            continue;
        }
        const mask = [...lanes].filter((_, lane) => bytes[offset + 6] & (1 << lane)).join("");
        if (!mask) throw new Error("Masque de destination AGAL invalide.");
        const target = reg(bytes[offset + 7] & 15, code.getUint16(offset + 4, true));
        let value;
        if (opcode === 0x28 && fragment) {
            const unit = code.getUint16(offset + 16, true), flags = code.getUint32(offset + 20, true);
            const dimension = (flags >>> 12) & 15, cube = dimension === 1;
            if ((flags & 15) !== 5 || unit >= 8 || dimension > 2 || (samplers.has(unit) && samplers.get(unit).cube !== cube))
                throw new Error("Échantillonneur AGAL incorrect.");
            const name = "fs" + unit, bias = code.getInt8(offset + 18) / 8;
            samplers.set(unit, {cube, wrap: (flags >>> 20) & 15, mip: (flags >>> 24) & 15, filter: flags >>> 28});
            external.add("uniform sampler" + (cube ? "Cube" : "2D") + " " + name + ";");
            value = (cube ? "textureCube" : "texture2D") + "(" + name + ", (" + left + ")." +
                (cube ? "xyz" : "xy") + ", " + bias.toFixed(3) + ")";
        } else if (opcode >= 0x17 && opcode <= 0x19) {
            const fields = opcode === 0x17 ? ".xyz" : "";
            const dots = Array.from({length: opcode === 0x18 ? 4 : 3}, (_, i) =>
                "dot((" + left + ")" + fields + ", (" + source(offset + 16, i) + ")" + fields + ")");
            if (dots.length === 3) dots.push("1.0");
            value = "vec4(" + dots.join(",") + ")";
        } else {
            if (!expression) throw new Error("Instruction AGAL non prise en charge : 0x" + opcode.toString(16));
            value = expression.length === 2 ? expression(left, source(offset + 16)) : expression(left);
        }
        instructions.push(target + "." + mask + " = (" + value + ")." + mask + ";");
    }
    if (!fragment) {
        external.add("uniform float targetY;");
        instructions.push("gl_Position.y *= targetY;", "gl_Position.z = gl_Position.z * 2.0 - gl_Position.w;");
    }
    return ["precision highp float;", ...external, "void main() {",
        ...[...temporary].map(name => "vec4 " + name + " = vec4(0.0);"), ...instructions, "}"].join("\n");
}

)JS" R"JS(
// ATF raw-compressed streams carry independent blocks for each GPU family.
// Decode the desktop BC1/BC3 block when S3TC is unavailable in the browser.
function decodeBlocks(blocks, width, height, alpha) {
    const pitch = alpha ? 16 : 8;
    if (blocks.length !== Math.ceil(width / 4) * Math.ceil(height / 4) * pitch)
        throw new RangeError("Longueur de texture DXT incorrecte.");
    const result = new Uint8Array(width * height * 4), colors = new Uint8Array(16), opacity = new Uint8Array(8);
    const color = (n, offset) => {
        colors[offset] = Math.round((n >> 11) * 255 / 31);
        colors[offset+1] = Math.round((n >> 5 & 63) * 255 / 63);
        colors[offset+2] = Math.round((n & 31) * 255 / 31);
        colors[offset+3] = 255;
    };
    let cursor = 0;
    for (let y = 0; y < height; y += 4) for (let x = 0; x < width; x += 4, cursor += pitch) {
        const c = cursor + (alpha ? 8 : 0);
        const first = blocks[c] | blocks[c+1] << 8, second = blocks[c+2] | blocks[c+3] << 8;
        color(first, 0); color(second, 4);
        for (let i = 0; i < 4; i++) {
            const a = colors[i], b = colors[4+i];
            colors[8+i] = alpha || first > second ? (2*a+b)/3 : (a+b)/2;
            colors[12+i] = alpha || first > second ? (2*b+a)/3 : 0;
        }
        if (alpha) {
            const a = opacity[0] = blocks[cursor], b = opacity[1] = blocks[cursor+1];
            const steps = a > b ? 7 : 5;
            opacity[6] = 0; opacity[7] = 255;
            for (let i = 1; i < steps; i++) opacity[i+1] = (a*(steps-i) + b*i)/steps;
        }
        for (let j = 0; j < 4 && y+j < height; j++) for (let i = 0; i < 4 && x+i < width; i++) {
            const out = ((y+j)*width + x+i)*4, base = (blocks[c+4+j] >> (2*i) & 3)*4;
            result[out] = colors[base]; result[out+1] = colors[base+1]; result[out+2] = colors[base+2];
            const bit = (j*4+i)*3, offset = cursor+2+(bit >> 3);
            result[out+3] = alpha ? opacity[(blocks[offset] | blocks[offset+1]<<8) >> (bit&7) & 7] : colors[base+3];
        }
    }
    return result;
}

function readATF(data, offset, texture) {
    const invalid = () => { throw new RangeError("Conteneur ATF incorrect ou format de compression non pris en charge."); };
    if (offset < 0 || offset+10 > data.length) invalid();
    const raw = data.bytes(offset), records = [];
    let cursor = 0, end = raw.length;
    const take = n => {
        if (cursor+n > end) invalid();
        let value = 0;
        for (let i = 0; i < n; i++) value = value * 256 + raw[cursor++];
        return value;
    };
    if (take(3) !== 0x415446) invalid();
    let version = 0;
    if (raw[6] === 255) { cursor = 7; version = take(1); }
    const length = take(version ? 4 : 3);
    if (length > end-cursor) invalid();
    end = cursor + length;
    const flags = take(1), format = flags & 127, width = 2 ** take(1), height = 2 ** take(1), levels = take(1);
    if (version > 3 || (format !== 3 && format !== 5) || !!(flags & 128) !== texture.cube ||
        texture.format !== (format === 3 ? "compressed" : "compressedAlpha") ||
        width !== texture.width || height !== texture.height || levels < 1 || levels > texture.levels) invalid();
    for (let face = 0; face < (texture.cube ? 6 : 1); face++) for (let level = 0; level < levels; level++) {
        for (let family = 0; family < (version >= 3 ? 4 : 3); family++) {
            const n = take(version ? 4 : 3);
            if (n > end-cursor) invalid();
            if (!family) {
                const w = Math.max(1,width >> level), h = Math.max(1,height >> level);
                if (n !== Math.ceil(w/4)*Math.ceil(h/4)*(format === 3 ? 8 : 16)) invalid();
                records.push({face, level, blocks: raw.subarray(cursor,cursor+n), w, h});
            }
            cursor += n;
        }
    }
    return records;
}

function byteRegion(bytes, offset, length) {
    if (!bytes || !Number.isInteger(offset) || offset < 0 || length < 0 || offset+length > bytes.length)
        throw new RangeError("Données Stage3D tronquées.");
    return bytes.bytes(offset, offset+length);
}

export function createContext(canvas, onDispose, tag, profile = "baseline", host = {}) {
    const gl = canvas.getContext("webgl", {alpha:true, depth:true, stencil:true, preserveDrawingBuffer:true});
    return gl ? contextViews(canvas, gl, onDispose, tag, profile, host).context : null;
}

export function stage3DViews() {
    const views = contextViews(null, null);
    const samples = {
        Context3D: views.context, Program3D: views.program(),
        VertexBuffer3D: views.buffer(0, 0, false), IndexBuffer3D: views.buffer(0, 0, true),
    };
    for (const kind of ["TextureBase", "Texture", "RectangleTexture", "CubeTexture", "VideoTexture"])
        samples[kind] = views.texture(kind);
    return samples;
}

function contextViews(canvas, gl, onDispose, tag, profile = "baseline", host = {}) {
    const resources = new Set(), buffers = new WeakMap(), programs = new WeakMap(), textures = new WeakMap();
    const slots = new Map(), enabled = new Set(), units = new Map(), samplerStates = new Map();
    const constants = {vertex: new Float32Array(128*4), fragment: new Float32Array(28*4)};
    const half = gl?.getExtension("OES_texture_half_float"), anisotropic = gl?.getExtension("EXT_texture_filter_anisotropic");
    const compressed = gl?.getExtension("WEBGL_compressed_texture_s3tc");
    const pow2 = n => n > 0 && (n & (n-1)) === 0;
    let active = null, disposed = false, memory = 0, renderTarget = null, backDepth = true, stencil = false;
    const check = () => { if (disposed) throw new Error("Contexte Stage3D libéré."); };
    const numberOfSlot = n => {
        if (!Number.isInteger(n) || n < 0 || n > 7) throw new RangeError("Registre Stage3D hors limites.");
        return n;
    };
    function textureView(kind, state) {
        const view = host.dispatcher?.() ?? {};
        const cube = kind === "CubeTexture", rectangle = kind === "RectangleTexture";
        const validate = () => {
            if (!textures.has(view)) throw new Error("Texture Stage3D libérée.");
        };
        view.dispose = () => {
            if (!textures.delete(view)) return;
            if (renderTarget === state) context.setRenderToBackBuffer();
            state.detach?.();
            for (const [slot, value] of units) if (value === state) units.delete(slot);
            if (state.depth) gl.deleteRenderbuffer(state.depth);
            if (state.frame) gl.deleteFramebuffer(state.frame);
            gl.deleteTexture(state.handle);
            memory -= state.bytes;
            resources.delete(view);
        };
        if (kind === "VideoTexture") {
            function attach(source, camera) {
                validate();
                state.detach?.();
                state.video = null;
                state.detach = null;
                state.lastFrame = -1;
                if (!source) return;
                const feed = camera ? host.camera(source) : host.stream(source);
                if (!feed) throw new TypeError("Source vidéo incorrecte.");
                const video = state.video = camera ? document.createElement("video") : feed.video;
                const ready = () => {
                    if (state.video === video && textures.has(view)) host.ready(view, true);
                };
                if (camera) {
                    video.autoplay = video.muted = video.playsInline = true;
                    feed.attach(video);
                }
                if (video.readyState >= 2) queueMicrotask(ready);
                else video.addEventListener("loadeddata", ready, {once:true});
                state.detach = () => {
                    video.removeEventListener("loadeddata", ready);
                    if (camera) feed.detach(video);
                    state.video = null;
                };
            }
            Object.defineProperties(view, {
                videoWidth: {get: () => state?.video?.videoWidth ?? 0},
                videoHeight: {get: () => state?.video?.videoHeight ?? 0},
            });
            view.attachCamera = camera => attach(camera, true);
            view.attachNetStream = stream => attach(stream, false);
        } else if (kind !== "TextureBase") {
            const transfer = (source, offset, side, mip) => {
                validate();
                const face = cube ? side : 0, level = rectangle ? 0 : cube ? mip : side;
                if (!Number.isInteger(level) || level < 0 || level >= state.levels || !Number.isInteger(face) || face < 0 || face >= 6)
                    throw new RangeError("Face ou niveau de texture invalide.");
                const width = Math.max(1,state.width >> level), height = Math.max(1,state.height >> level);
                const target = cube ? gl.TEXTURE_CUBE_MAP_POSITIVE_X + face : gl.TEXTURE_2D;
                gl.bindTexture(state.target, state.handle);
                gl.pixelStorei(gl.UNPACK_ALIGNMENT, 1);
                if (offset == null) {
                    const image = host.bitmap?.(source) ?? source;
                    if (!image?.canvas || image.width !== width || image.height !== height) throw new RangeError("Dimensions bitmap incorrectes.");
                    gl.pixelStorei(gl.UNPACK_PREMULTIPLY_ALPHA_WEBGL, true);
                    try { gl.texImage2D(target, level, state.internal, state.internal, state.type, image.canvas); }
                    finally { gl.pixelStorei(gl.UNPACK_PREMULTIPLY_ALPHA_WEBGL, false); }
                } else {
                    const bytes = byteRegion(source, offset, width * height * state.bpp);
                    if (state.bpp === 4) for (let i = 0; i < bytes.length; i += 4) {
                        const b = bytes[i]; bytes[i] = bytes[i+2]; bytes[i+2] = b;
                    }
                    const pixels = state.bpp === 4 ? bytes : new Uint16Array(bytes.buffer);
                    if (state.format === "bgraPacked4444") for (let i = 0; i < pixels.length; i++)
                        pixels[i] = ((pixels[i] << 4) | pixels[i] >>> 12) & 65535;
                    gl.texImage2D(target, level, state.internal, width, height, 0, state.internal, state.type, pixels);
                }
                account(state, face, level, width*height*state.bpp);
                state.changed = true;
            };
            view.uploadFromBitmapData = (image, side = 0, level = 0) => transfer(image, null, side, level);
            view.uploadFromByteArray = (data, offset, side = 0, level = 0) => transfer(data, offset, side, level);
            if (!rectangle) view.uploadCompressedTextureFromByteArray = (data, offset, async = false) => {
                validate();
                const records = readATF(data, offset, state);
                const run = () => {
                    if (!textures.has(view)) return;
                    gl.bindTexture(state.target, state.handle);
                    for (const {face, level, w, h, blocks} of records) {
                        const target = cube ? gl.TEXTURE_CUBE_MAP_POSITIVE_X + face : gl.TEXTURE_2D;
                        const alpha = state.format === "compressedAlpha";
                        account(state, face, level, compressed ? blocks.byteLength : w*h*4);
                        if (compressed) gl.compressedTexImage2D(target, level, alpha ?
                            compressed.COMPRESSED_RGBA_S3TC_DXT5_EXT : compressed.COMPRESSED_RGB_S3TC_DXT1_EXT, w, h, 0, blocks);
                        else gl.texImage2D(target, level, gl.RGBA, w, h, 0, gl.RGBA, gl.UNSIGNED_BYTE, decodeBlocks(blocks, w, h, alpha));
                    }
                    state.changed = false;
                    if (async) host.ready(view, false);
                };
                if (async) setTimeout(run, 0); else run();
            };
        }
        return view;
    }
)JS" R"JS(    function makeTexture(kind, width, height, format, render = false) {
        check();
        const cube = kind === "CubeTexture", rectangle = kind === "RectangleTexture";
        const limit = gl.getParameter(cube ? gl.MAX_CUBE_MAP_TEXTURE_SIZE : gl.MAX_TEXTURE_SIZE);
        if (!Number.isInteger(width) || !Number.isInteger(height) || width < 1 || height < 1 || width > limit || height > limit ||
            width * height * (cube ? 6 : 1) > 0x1000000 || (!rectangle && (!pow2(width) || !pow2(height))))
            throw new RangeError("Dimensions de texture Stage3D invalides.");
        const formats = new Map([
            ["bgra", [gl.RGBA, gl.UNSIGNED_BYTE, 4]], ["bgrPacked565", [gl.RGB, gl.UNSIGNED_SHORT_5_6_5, 2]],
            ["bgraPacked4444", [gl.RGBA, gl.UNSIGNED_SHORT_4_4_4_4, 2]],
            ["rgbaHalfFloat", [gl.RGBA, half?.HALF_FLOAT_OES, 8]],
            ["compressed", [gl.RGBA, gl.UNSIGNED_BYTE, 4]], ["compressedAlpha", [gl.RGBA, gl.UNSIGNED_BYTE, 4]],
        ]);
        if (!formats.get(format)?.[1]) throw new RangeError("Format de texture indisponible.");
        const [internal, type, bpp] = formats.get(format);
        const target = cube ? gl.TEXTURE_CUBE_MAP : gl.TEXTURE_2D, handle = gl.createTexture();
        const state = {target, handle, width, height, cube, format, internal, type, bpp, render,
            levels: rectangle ? 1 : 1 + Math.floor(Math.log2(Math.max(width,height))), sizes: new Map(), bytes: 0};
        const view = textureView(kind, state);
        gl.bindTexture(target, handle);
        gl.texParameteri(target, gl.TEXTURE_MIN_FILTER, gl.NEAREST);
        gl.texParameteri(target, gl.TEXTURE_MAG_FILTER, gl.NEAREST);
        gl.texParameteri(target, gl.TEXTURE_WRAP_S, gl.CLAMP_TO_EDGE);
        gl.texParameteri(target, gl.TEXTURE_WRAP_T, gl.CLAMP_TO_EDGE);
        if (!format.startsWith("compressed")) {
            for (let i=0; i<(cube ? 6 : 1); ++i) {
                gl.texImage2D(cube ? gl.TEXTURE_CUBE_MAP_POSITIVE_X+i : target, 0, internal, width, height, 0, internal, type, null);
                account(state, i, 0, width*height*bpp);
            }
        }
        textures.set(view, state);
        resources.add(view);
        return tag(view, kind);
    }
    function account(state, face, level, bytes) {
        const key = face * 32 + level, delta = bytes - (state.sizes.get(key) ?? 0);
        state.sizes.set(key, bytes);
        memory += delta;
        state.bytes += delta;
    }
    function sample(program) {
        for (const [unit, spec] of program.samplers) {
            const state = units.get(unit);
            if (!state || state.cube !== spec.cube || state === renderTarget)
                throw new Error("Texture Stage3D absente ou incompatible au registre " + unit);
            const {target, handle, video} = state;
            gl.activeTexture(gl.TEXTURE0 + unit);
            gl.bindTexture(target, handle);
            if (video?.readyState >= 2 && state.lastFrame !== video.currentTime) {
                gl.texImage2D(target, 0, gl.RGBA, gl.RGBA, gl.UNSIGNED_BYTE, video);
                state.width = video.videoWidth;
                state.height = video.videoHeight;
                account(state, 0, 0, state.width*state.height*4);
                state.lastFrame = video.currentTime;
            }
            const params = samplerStates.get(unit) ?? spec;
            const canRepeat = pow2(state.width) && pow2(state.height) && state.levels > 1;
            const mip = canRepeat ? params.mip : 0;
            if (mip && state.changed && !state.format.startsWith("compressed")) {
                if (!state.sizes.has(1)) {
                    gl.generateMipmap(target);
                    for (let level = 1; level < state.levels; ++level)
                        account(state, -1, level, Math.max(1,state.width>>level)*Math.max(1,state.height>>level)*state.bpp*(state.cube?6:1));
                }
                state.changed = false;
            }
            if (state.params !== params || state.repeat !== canRepeat) {
                const {wrap, filter} = params;
                gl.texParameteri(target, gl.TEXTURE_WRAP_S, canRepeat && (wrap===1 || wrap===3) ? gl.REPEAT : gl.CLAMP_TO_EDGE);
                gl.texParameteri(target, gl.TEXTURE_WRAP_T, canRepeat && (wrap===1 || wrap===2) ? gl.REPEAT : gl.CLAMP_TO_EDGE);
                const scaling = filter ? gl.LINEAR : gl.NEAREST;
                gl.texParameteri(target, gl.TEXTURE_MAG_FILTER, scaling);
                gl.texParameteri(target, gl.TEXTURE_MIN_FILTER, !mip ? scaling : mip === 1 ?
                    (filter ? gl.LINEAR_MIPMAP_NEAREST : gl.NEAREST_MIPMAP_NEAREST) :
                    (filter ? gl.LINEAR_MIPMAP_LINEAR : gl.NEAREST_MIPMAP_LINEAR));
                if (anisotropic) gl.texParameterf(target, anisotropic.TEXTURE_MAX_ANISOTROPY_EXT,
                    Math.min(1 << Math.max(0,filter-1), gl.getParameter(anisotropic.MAX_TEXTURE_MAX_ANISOTROPY_EXT)));
                state.params = params;
                state.repeat = canRepeat;
            }
        }
    }

    const lookup = (table, name) => {
        if (!Object.hasOwn(table, name)) throw new RangeError("Valeur Stage3D incorrecte : " + name);
        return table[name];
    };
    const factors = {zero:"ZERO", one:"ONE", sourceColor:"SRC_COLOR", oneMinusSourceColor:"ONE_MINUS_SRC_COLOR",
        destinationColor:"DST_COLOR", oneMinusDestinationColor:"ONE_MINUS_DST_COLOR", sourceAlpha:"SRC_ALPHA",
        oneMinusSourceAlpha:"ONE_MINUS_SRC_ALPHA", destinationAlpha:"DST_ALPHA", oneMinusDestinationAlpha:"ONE_MINUS_DST_ALPHA"};
    const compare = {always:"ALWAYS", equal:"EQUAL", greater:"GREATER", greaterEqual:"GEQUAL", less:"LESS",
        lessEqual:"LEQUAL", never:"NEVER", notEqual:"NOTEQUAL"};
    const actions = {keep:"KEEP", zero:"ZERO", set:"REPLACE", incrementSaturate:"INCR", decrementSaturate:"DECR",
        invert:"INVERT", incrementWrap:"INCR_WRAP", decrementWrap:"DECR_WRAP"};
    const faces = ["FRONT", "BACK"].map(face => ({face, mode:"always"}));
    let reference = 0, readMask = 255, writeMask = 255;
    function applyStencil() {
        for (const {face,mode} of faces) gl.stencilFuncSeparate(gl[face], gl[lookup(compare,mode)], reference, readMask);
        gl.stencilMask(writeMask);
    }
    function switchBuffer(texture, depth) {
        renderTarget = texture;
        gl.bindFramebuffer(gl.FRAMEBUFFER, texture?.frame ?? null);
        gl.viewport(0,0,texture?.width ?? backBufferWidth, texture?.height ?? backBufferHeight);
        gl.frontFace(texture ? gl.CW : gl.CCW);
        if (depth) gl.enable(gl.DEPTH_TEST); else gl.disable(gl.DEPTH_TEST);
        if (depth && stencil) gl.enable(gl.STENCIL_TEST); else gl.disable(gl.STENCIL_TEST);
        if (active) gl.uniform1f(programs.get(active).y, texture ? -1 : 1);
    }
    function writeRegisters(stage, first, values, n) {
        check();
        const bank = lookup(constants, stage);
        if (!Number.isInteger(first) || first < 0 || !Number.isInteger(n) || n < 0 || first+n > bank.length/4 || values.length < n*4)
            throw new RangeError("Plage de constantes Stage3D invalide.");
        for (let i=0; i<n*4; ++i) bank[first*4+i] = values[i];
        if (active) syncConstants(programs.get(active), stage, first, first+n);
    }
    function syncConstants(program, stage, first, end) {
        const bank = constants[stage];
        for (const [index,location] of program[stage])
            if (index >= first && index < end) gl.uniform4fv(location, bank.subarray(index*4, index*4+4));
    }
    function useProgram(program) {
        active = program;
        const entry = programs.get(program);
        gl.useProgram(entry.handle);
        gl.uniform1f(entry.y, renderTarget ? -1 : 1);
        for (const [unit, spec] of entry.samplers) gl.uniform1i(spec.location, unit);
        syncConstants(entry,"vertex",0,128);
        syncConstants(entry,"fragment",0,28);
    }
)JS" R"JS(    function upload(type, source) {
        const shader = gl.createShader(type);
        gl.shaderSource(shader, source);
        gl.compileShader(shader);
        if (!gl.getShaderParameter(shader, gl.COMPILE_STATUS)) {
            const error = gl.getShaderInfoLog(shader);
            gl.deleteShader(shader);
            throw new Error(error);
        }
        return shader;
    }
    function bufferView(count, stride, index, target, handle) {
        const width = index ? 2 : 4;
        const buffer = {
            uploadFromVector(input, start, size) {
                if (!buffers.has(buffer)) throw new Error("Tampon Stage3D libéré.");
                start |= 0; size |= 0;
                if (start < 0 || size < 0 || start + size > count || input.length < size * stride)
                    throw new RangeError("Plage de tampon Stage3D invalide.");
                const data = new (index ? Uint16Array : Float32Array)(size * stride);
                for (let i = 0; i < data.length; ++i) data[i] = input[i];
                gl.bindBuffer(target, handle);
                gl.bufferSubData(target, start * stride * width, data);
            },
            uploadFromByteArray(bytes, offset, start, size) {
                if (!buffers.has(buffer)) throw new Error("Tampon Stage3D libéré.");
                if (!Number.isInteger(start) || !Number.isInteger(size) || start < 0 || size < 0 || start + size > count)
                    throw new RangeError("Plage de tampon Stage3D invalide.");
                const data = byteRegion(bytes, offset, size*stride*width);
                gl.bindBuffer(target,handle);
                gl.bufferSubData(target, start*stride*width, data);
            },
            dispose() {
                if (!buffers.delete(buffer)) return;
                for (const [slot, entry] of slots) if (entry.buffer === buffer) slots.delete(slot);
                gl.deleteBuffer(handle);
                memory -= count*stride*width;
                resources.delete(buffer);
            },
        };
        return buffer;
    }
    function makeBuffer(count, stride, index, usage) {
        check();
        count |= 0; stride |= 0;
        if (count < 1 || stride < 1 || stride > 64 || count * stride > 0x400000)
            throw new RangeError("Taille de tampon Stage3D invalide.");
        const target = index ? gl.ELEMENT_ARRAY_BUFFER : gl.ARRAY_BUFFER;
        const handle = gl.createBuffer();
        gl.bindBuffer(target, handle);
        const bytes = count * stride * (index ? 2 : 4);
        gl.bufferData(target, bytes, usage === "dynamicDraw" ? gl.DYNAMIC_DRAW : gl.STATIC_DRAW);
        memory += bytes;
        const buffer = bufferView(count, stride, index, target, handle);
        resources.add(buffer);
        buffers.set(buffer, {handle, count, stride, index});
        return tag(buffer, index ? "IndexBuffer3D" : "VertexBuffer3D");
    }
    function programView() {
            const program = {
                upload(vertex, fragment) {
                    if (!resources.has(program)) throw new Error("Programme Stage3D libéré.");
                    const samplers = new Map();
                    const vertexCode = translateAGAL(vertex, false, samplers), fragmentCode = translateAGAL(fragment, true, samplers);
                    const next = gl.createProgram(), shaders = [];
                    try {
                        shaders.push(upload(gl.VERTEX_SHADER, vertexCode));
                        shaders.push(upload(gl.FRAGMENT_SHADER, fragmentCode));
                        for (const shader of shaders) gl.attachShader(next, shader);
                        gl.linkProgram(next);
                        if (!gl.getProgramParameter(next, gl.LINK_STATUS)) throw new Error(gl.getProgramInfoLog(next));
                        const entry = {handle:next, samplers, vertex:new Map(), fragment:new Map(), attributes:[],
                            y:gl.getUniformLocation(next,"targetY")};
                        for (let i=0; i<gl.getProgramParameter(next,gl.ACTIVE_UNIFORMS); i++) {
                            const {name} = gl.getActiveUniform(next,i), m = /^([vf])c(\d+)$/.exec(name);
                            if (m) entry[m[1] === "f" ? "fragment" : "vertex"].set(+m[2], gl.getUniformLocation(next,name));
                        }
                        for (const [unit,spec] of samplers) spec.location = gl.getUniformLocation(next,"fs"+unit);
                        for (let i=0; i<8; i++) entry.attributes.push(gl.getAttribLocation(next,"a"+i));
                        if (programs.has(program)) gl.deleteProgram(programs.get(program).handle);
                        programs.set(program, entry);
                        if (active === program) useProgram(program);
                    } catch (error) {
                        gl.deleteProgram(next);
                        throw error;
                    } finally { for (const shader of shaders) gl.deleteShader(shader); }
                },
                dispose() {
                    if (active === program) { active = null; gl.useProgram(null); }
                    if (programs.has(program)) gl.deleteProgram(programs.get(program).handle);
                    programs.delete(program);
                    resources.delete(program);
                },
            };
            return program;
    }
)JS" R"JS(    let backBufferWidth = 0, backBufferHeight = 0;
    const context = {
        profile,
        enableErrorChecking: false,
        get totalGPUMemory() { return memory; },
        get backBufferWidth() { return backBufferWidth; },
        get backBufferHeight() { return backBufferHeight; },
        get maxBackBufferWidth() { return gl.getParameter(gl.MAX_RENDERBUFFER_SIZE); },
        get maxBackBufferHeight() { return gl.getParameter(gl.MAX_RENDERBUFFER_SIZE); },
        get driverInfo() { return gl.getParameter(gl.RENDERER); },
        configureBackBuffer(width, height, antialias = 0, depth = true) {
            check();
            const limit = gl.getParameter(gl.MAX_RENDERBUFFER_SIZE);
            if (width < 1 || height < 1 || width > limit || height > limit || width * height > 0x1000000)
                throw new RangeError("Dimensions Stage3D invalides.");
            canvas.width = width; canvas.height = height;
            backBufferWidth = width; backBufferHeight = height;
            backDepth = depth;
            switchBuffer(null,backDepth);
        },
        clear(red = 0, green = 0, blue = 0, alpha = 1, depth = 1, stencil = 0, mask = 7) {
            gl.clearColor(red, green, blue, alpha);
            gl.clearDepth(depth);
            gl.clearStencil(stencil);
            gl.clear((mask & 1 ? gl.COLOR_BUFFER_BIT : 0) | (mask & 2 ? gl.DEPTH_BUFFER_BIT : 0) |
                (mask & 4 ? gl.STENCIL_BUFFER_BIT : 0));
        },
        createProgram() {
            const program = programView();
            resources.add(program);
            return tag(program, "Program3D");
        },
        createVertexBuffer: (count, stride, usage) => makeBuffer(count, stride, false, usage),
        createIndexBuffer: (count, usage) => makeBuffer(count, 1, true, usage),
        createTexture: (w,h,f,render) => makeTexture("Texture",w,h,f,render),
        createRectangleTexture: (w,h,f,render) => makeTexture("RectangleTexture",w,h,f,render),
        createCubeTexture: (n,f,render) => makeTexture("CubeTexture",n,n,f,render),
        createVideoTexture: () => makeTexture("VideoTexture",1,1,"bgra"),
        setTextureAt(slot, value) {
            numberOfSlot(slot);
            if (value == null) { units.delete(slot); return; }
            if (!textures.has(value)) throw new TypeError("Texture invalide ou libérée.");
            units.set(slot,textures.get(value));
        },
        setSamplerStateAt(slot, wrap, filter, mip) {
            samplerStates.set(numberOfSlot(slot), {
                wrap: lookup({clamp:0,repeat:1,clamp_u_repeat_v:2,repeat_u_clamp_v:3},wrap),
                filter: lookup({nearest:0,linear:1,anisotropic2x:2,anisotropic4x:3,anisotropic8x:4,anisotropic16x:5},filter),
                mip: lookup({mipnone:0,mipnearest:1,miplinear:2},mip),
            });
        },
        setRenderToBackBuffer() { check(); switchBuffer(null,backDepth); },
        setRenderToTexture(value, depth = false, antialias = 0, face = 0, colorOutputIndex = 0) {
            const state = textures.get(value);
            if (!state?.render || colorOutputIndex !== 0 || state.format.startsWith("compressed") ||
                !Number.isInteger(face) || face < 0 || face >= (state.cube ? 6 : 1))
                throw new RangeError("Cible de rendu incompatible.");
            state.frame ??= gl.createFramebuffer();
            gl.bindFramebuffer(gl.FRAMEBUFFER, state.frame);
            gl.framebufferTexture2D(gl.FRAMEBUFFER, gl.COLOR_ATTACHMENT0,
                state.cube ? gl.TEXTURE_CUBE_MAP_POSITIVE_X + face : gl.TEXTURE_2D, state.handle, 0);
            if (depth && !state.depth) {
                state.depth = gl.createRenderbuffer();
                gl.bindRenderbuffer(gl.RENDERBUFFER, state.depth);
                gl.renderbufferStorage(gl.RENDERBUFFER, gl.DEPTH_STENCIL, state.width, state.height);
                account(state, -2, 0, state.width*state.height*4);
            }
            gl.framebufferRenderbuffer(gl.FRAMEBUFFER, gl.DEPTH_STENCIL_ATTACHMENT, gl.RENDERBUFFER, depth ? state.depth : null);
            if (gl.checkFramebufferStatus(gl.FRAMEBUFFER) !== gl.FRAMEBUFFER_COMPLETE) {
                gl.bindFramebuffer(gl.FRAMEBUFFER, renderTarget?.frame ?? null);
                throw new Error("Cible de rendu Stage3D incomplète.");
            }
            state.changed = true;
            switchBuffer(state,depth);
        },
        setProgramConstantsFromVector(stage, first, values, n = -1) {
            writeRegisters(stage,first,values,n === -1 ? Math.floor(values.length/4) : n);
        },
        setProgramConstantsFromByteArray(stage, first, n, data, offset) {
            const bytes = byteRegion(data,offset,n*16);
            writeRegisters(stage,first,new Float32Array(bytes.buffer),n);
        },
        setProgramConstantsFromMatrix(stage, first, matrix, transpose = false) {
            const raw = matrix.rawData;
            writeRegisters(stage,first,transpose ? Array.from({length:16}, (_,i) => raw[(i%4)*4+(i>>2)]) : raw,4);
        },
        setBlendFactors(source, destination) {
            gl.blendFunc(gl[lookup(factors,source)],gl[lookup(factors,destination)]);
            if (source === "one" && destination === "zero") gl.disable(gl.BLEND); else gl.enable(gl.BLEND);
        },
        setStencilActions(face = "frontAndBack", mode = "always", pass = "keep", depthFail = "keep", fail = "keep") {
            const side = lookup({front:"FRONT",back:"BACK",frontAndBack:"FRONT_AND_BACK"},face);
            lookup(compare,mode);
            gl.stencilOpSeparate(gl[side],gl[lookup(actions,fail)],gl[lookup(actions,depthFail)],gl[lookup(actions,pass)]);
            for (const entry of faces) if (entry.face === side || side === "FRONT_AND_BACK") entry.mode = mode;
            stencil = true;
            gl.enable(gl.STENCIL_TEST);
            applyStencil();
        },
        setStencilReferenceValue(value, read = 255, write = 255) {
            reference = value & 255; readMask = read & 255; writeMask = write & 255;
            applyStencil();
        },
        setProgram(program) {
            const handle = programs.get(program);
            if (!handle) throw new Error("Programme Stage3D non chargé.");
            useProgram(program);
        },
        setCulling(mode) {
            if (mode === "none") gl.disable(gl.CULL_FACE);
            else {
                gl.enable(gl.CULL_FACE);
                gl.cullFace(({front: gl.FRONT, back: gl.BACK, frontAndBack: gl.FRONT_AND_BACK})[mode] ?? gl.BACK);
            }
        },
        setColorMask(red, green, blue, alpha) { gl.colorMask(red, green, blue, alpha); },
        setDepthTest(enabled, comparison) {
            gl.depthMask(enabled);
            gl.depthFunc(({always: gl.ALWAYS, equal: gl.EQUAL, greater: gl.GREATER, greaterEqual: gl.GEQUAL,
                less: gl.LESS, lessEqual: gl.LEQUAL, never: gl.NEVER, notEqual: gl.NOTEQUAL})[comparison] ?? gl.LESS);
        },
        setScissorRectangle(rect) {
            if (rect == null) gl.disable(gl.SCISSOR_TEST);
            else {
                gl.enable(gl.SCISSOR_TEST);
                gl.scissor(rect.x, renderTarget ? rect.y : backBufferHeight - rect.y - rect.height, rect.width, rect.height);
            }
        },
        setVertexBufferAt(slot, buffer, offset = 0, format = "float4") {
            numberOfSlot(slot);
            if (buffer == null) { slots.delete(slot); return; }
            const value = buffers.get(buffer), size = /^float([1-4])$/.exec(format)?.[1];
            const packed = format === "bytes4";
            if ((!packed && !size) || !value || value.index || offset < 0 || (packed ? 1 : Number(size)) + offset > value.stride)
                throw new TypeError("Attribut Stage3D invalide.");
            slots.set(slot, {buffer, offset, packed, size: packed ? 4 : Number(size)});
        },
        drawTriangles(indices, first = 0, triangles = -1) {
            const program = programs.get(active), index = buffers.get(indices);
            if (!program || !index?.index) throw new Error("Programme ou index Stage3D manquant.");
            sample(program);
            for (const location of enabled) gl.disableVertexAttribArray(location);
            enabled.clear();
            for (const [slot, entry] of slots) {
                const location = program.attributes[slot], vertex = buffers.get(entry.buffer);
                if (location < 0 || !vertex) continue;
                gl.bindBuffer(gl.ARRAY_BUFFER, vertex.handle);
                gl.enableVertexAttribArray(location);
                enabled.add(location);
                gl.vertexAttribPointer(location, entry.size, entry.packed ? gl.UNSIGNED_BYTE : gl.FLOAT,
                    entry.packed, vertex.stride * 4, entry.offset * 4);
            }
            const count = triangles < 0 ? Math.floor((index.count - first) / 3) * 3 : triangles * 3;
            if (first < 0 || count < 0 || first + count > index.count) throw new RangeError("Triangles Stage3D hors limites.");
            gl.bindBuffer(gl.ELEMENT_ARRAY_BUFFER, index.handle);
            gl.drawElements(gl.TRIANGLES, count, gl.UNSIGNED_SHORT, first * 2);
            if (context.enableErrorChecking) {
                const error = gl.getError();
                if (error) throw new Error("Erreur WebGL 0x"+error.toString(16));
            }
        },
        drawToBitmapData(bitmap) {
            if (!bitmap?.context) throw new TypeError("BitmapData attendu.");
            const width = Math.min(renderTarget?.width ?? canvas.width, bitmap.width);
            const height = Math.min(renderTarget?.height ?? canvas.height, bitmap.height);
            if (width < 1 || height < 1) return;
            const image = bitmap.context.createImageData(width, height), bytes = new Uint8Array(image.data.length);
            gl.readPixels(0, renderTarget ? 0 : canvas.height - height, width, height, gl.RGBA, gl.UNSIGNED_BYTE, bytes);
            for (let y = 0; y < height; ++y)
                image.data.set(bytes.subarray((renderTarget ? y : height-1-y)*width*4, (renderTarget ? y+1 : height-y)*width*4), y*width*4);
            bitmap.context.putImageData(image, 0, 0);
            bitmap.update();
        },
        present() { gl.flush(); },
        dispose() {
            if (disposed) return;
            if (renderTarget) context.setRenderToBackBuffer();
            disposed = true;
            backBufferWidth = backBufferHeight = 0;
            for (const resource of resources) resource.dispose();
            canvas.width = canvas.height = 1;
            onDispose();
        },
    };
    return {context, program: programView, buffer: bufferView, texture: textureView};
}
)JS";
}
