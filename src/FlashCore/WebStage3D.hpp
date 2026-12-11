#pragma once

#include <string_view>

namespace flash::web
{
inline constexpr std::string_view stage3d_runtime = R"JS(
const lanes = "xyzw";
function translateAGAL(data, fragment) {
    const bytes = data.bytes();
    const code = new DataView(bytes.buffer, bytes.byteOffset, bytes.byteLength);
    if (bytes.length < 31 || bytes[0] !== 0xa0 || bytes[5] !== 0xa1 || bytes[6] !== Number(fragment) ||
        code.getUint32(1, true) !== 1 || (bytes.length - 7) % 24 !== 0 || bytes.length > 7 + 24 * 200)
        throw new Error("Programme AGAL 1 invalide.");
    const external = new Set(), temporary = new Set(), instructions = [];
    const reg = (kind, index) => {
        if (kind === 3 && index === 0) return fragment ? "gl_FragColor" : "gl_Position";
        const name = ["a", "c", "t", null, "v"][kind];
        if (!name || index > (kind === 1 ? 127 : 7) || (fragment && kind === 0))
            throw new Error("Registre AGAL non pris en charge.");
        const register = name + index;
        if (kind === 2) temporary.add(register);
        else external.add((kind === 0 ? "attribute" : kind === 1 ? "uniform" : "varying") + " vec4 " + register + ";");
        return register;
    };
    const source = offset => {
        if (bytes[offset + 7] & 0x80) throw new Error("Adressage AGAL indirect non pris en charge.");
        const name = reg(bytes[offset + 4] & 15, code.getUint16(offset, true));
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
    };
    for (let offset = 7; offset < bytes.length; offset += 24) {
        const opcode = code.getUint32(offset, true), expression = operands[opcode];
        if (!expression) throw new Error("Instruction AGAL non prise en charge : 0x" + opcode.toString(16));
        const mask = [...lanes].filter((_, lane) => bytes[offset + 6] & (1 << lane)).join("");
        if (!mask) throw new Error("Masque de destination AGAL invalide.");
        const target = reg(bytes[offset + 7] & 15, code.getUint16(offset + 4, true));
        const left = source(offset + 8);
        const value = expression.length === 2 ? expression(left, source(offset + 16)) : expression(left);
        instructions.push(target + "." + mask + " = (" + value + ")." + mask + ";");
    }
    return ["precision highp float;", ...external, "void main() {",
        ...[...temporary].map(name => "vec4 " + name + " = vec4(0.0);"), ...instructions, "}"].join("\n");
}

export function createContext(canvas, onDispose, tag, profile = "baseline") {
    const gl = canvas.getContext("webgl", {alpha:true, depth:true, stencil:true, preserveDrawingBuffer:true});
    return gl ? contextViews(canvas, gl, onDispose, tag, profile).context : null;
}

export function stage3DViews() {
    const views = contextViews(null, null);
    return {
        Context3D: views.context,
        Program3D: views.program(),
        VertexBuffer3D: views.buffer(0, 0, false),
        IndexBuffer3D: views.buffer(0, 0, true),
    };
}

function contextViews(canvas, gl, onDispose, tag, profile = "baseline") {
    const resources = new Set(), buffers = new WeakMap(), programs = new WeakMap();
    const slots = new Map(), enabled = new Set();
    let active = null, disposed = false;
    function upload(type, source) {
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
            dispose() { if (buffers.delete(buffer)) gl.deleteBuffer(handle); resources.delete(buffer); },
        };
        return buffer;
    }
    function makeBuffer(count, stride, index) {
        count |= 0; stride |= 0;
        if (count < 1 || stride < 1 || stride > 64 || count * stride > 0x400000)
            throw new RangeError("Taille de tampon Stage3D invalide.");
        const target = index ? gl.ELEMENT_ARRAY_BUFFER : gl.ARRAY_BUFFER;
        const handle = gl.createBuffer();
        gl.bindBuffer(target, handle);
        gl.bufferData(target, count * stride * (index ? 2 : 4), gl.STATIC_DRAW);
        const buffer = bufferView(count, stride, index, target, handle);
        resources.add(buffer);
        buffers.set(buffer, {handle, count, stride, index});
        return tag(buffer, index ? "IndexBuffer3D" : "VertexBuffer3D");
    }
    function programView() {
            const program = {
                upload(vertex, fragment) {
                    if (!resources.has(program)) throw new Error("Programme Stage3D libéré.");
                    const vertexCode = translateAGAL(vertex, false), fragmentCode = translateAGAL(fragment, true);
                    const next = gl.createProgram(), shaders = [];
                    try {
                        shaders.push(upload(gl.VERTEX_SHADER, vertexCode));
                        shaders.push(upload(gl.FRAGMENT_SHADER, fragmentCode));
                        for (const shader of shaders) gl.attachShader(next, shader);
                        gl.linkProgram(next);
                        if (!gl.getProgramParameter(next, gl.LINK_STATUS)) throw new Error(gl.getProgramInfoLog(next));
                        if (programs.has(program)) gl.deleteProgram(programs.get(program));
                        programs.set(program, next);
                        if (active === program) gl.useProgram(next);
                    } catch (error) {
                        gl.deleteProgram(next);
                        throw error;
                    } finally { for (const shader of shaders) gl.deleteShader(shader); }
                },
                dispose() {
                    if (programs.has(program)) gl.deleteProgram(programs.get(program));
                    programs.delete(program);
                    resources.delete(program);
                },
            };
            return program;
    }
    let backBufferWidth = 0, backBufferHeight = 0;
    const context = {
        profile,
        get backBufferWidth() { return backBufferWidth; },
        get backBufferHeight() { return backBufferHeight; },
        get maxBackBufferWidth() { return gl.getParameter(gl.MAX_RENDERBUFFER_SIZE); },
        get maxBackBufferHeight() { return gl.getParameter(gl.MAX_RENDERBUFFER_SIZE); },
        get driverInfo() { return gl.getParameter(gl.RENDERER); },
        configureBackBuffer(width, height, antialias = 0, depth = true) {
            const limit = gl.getParameter(gl.MAX_RENDERBUFFER_SIZE);
            if (width < 1 || height < 1 || width > limit || height > limit || width * height > 0x1000000)
                throw new RangeError("Dimensions Stage3D invalides.");
            canvas.width = width; canvas.height = height;
            backBufferWidth = width; backBufferHeight = height;
            gl.viewport(0, 0, width, height);
            if (depth) gl.enable(gl.DEPTH_TEST);
            else gl.disable(gl.DEPTH_TEST);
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
        createVertexBuffer: (count, stride) => makeBuffer(count, stride, false),
        createIndexBuffer: count => makeBuffer(count, 1, true),
        setProgram(program) {
            const handle = programs.get(program);
            if (!handle) throw new Error("Programme Stage3D non chargé.");
            active = program;
            gl.useProgram(handle);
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
                gl.scissor(rect.x, backBufferHeight - rect.y - rect.height, rect.width, rect.height);
            }
        },
        setVertexBufferAt(slot, buffer, offset = 0, format = "float4") {
            if (buffer == null) { slots.delete(slot); return; }
            const value = buffers.get(buffer), size = /^float([1-4])$/.exec(format)?.[1];
            if (!size || !value || value.index || offset < 0 || Number(size) + offset > value.stride)
                throw new TypeError("Attribut Stage3D invalide.");
            slots.set(slot, {buffer, offset, size: Number(size)});
        },
        drawTriangles(indices, first = 0, triangles = -1) {
            const program = programs.get(active), index = buffers.get(indices);
            if (!program || !index?.index) throw new Error("Programme ou index Stage3D manquant.");
            for (const location of enabled) gl.disableVertexAttribArray(location);
            enabled.clear();
            for (const [slot, entry] of slots) {
                const location = gl.getAttribLocation(program, "a" + slot), vertex = buffers.get(entry.buffer);
                if (location < 0 || !vertex) continue;
                gl.bindBuffer(gl.ARRAY_BUFFER, vertex.handle);
                gl.enableVertexAttribArray(location);
                enabled.add(location);
                gl.vertexAttribPointer(location, entry.size, gl.FLOAT, false, vertex.stride * 4, entry.offset * 4);
            }
            const count = triangles < 0 ? Math.floor((index.count - first) / 3) * 3 : triangles * 3;
            if (first < 0 || count < 0 || first + count > index.count) throw new RangeError("Triangles Stage3D hors limites.");
            gl.bindBuffer(gl.ELEMENT_ARRAY_BUFFER, index.handle);
            gl.drawElements(gl.TRIANGLES, count, gl.UNSIGNED_SHORT, first * 2);
        },
        drawToBitmapData(bitmap) {
            if (!bitmap?.context) throw new TypeError("BitmapData attendu.");
            const width = Math.min(canvas.width, bitmap.width), height = Math.min(canvas.height, bitmap.height);
            if (width < 1 || height < 1) return;
            const image = bitmap.context.createImageData(width, height), bytes = new Uint8Array(image.data.length);
            gl.readPixels(0, canvas.height - height, width, height, gl.RGBA, gl.UNSIGNED_BYTE, bytes);
            for (let y = 0; y < height; ++y)
                image.data.set(bytes.subarray((height - 1 - y) * width * 4, (height - y) * width * 4), y * width * 4);
            bitmap.context.putImageData(image, 0, 0);
            bitmap.update();
        },
        present() { gl.flush(); },
        dispose() {
            if (disposed) return;
            disposed = true;
            backBufferWidth = backBufferHeight = 0;
            for (const resource of resources) resource.dispose();
            canvas.width = canvas.height = 1;
            onDispose();
        },
    };
    return {context, program: programView, buffer: bufferView};
}
)JS";
}
