#pragma once

#include <string_view>

namespace flash::web
{
inline constexpr std::string_view shader_runtime = R"JS(
// PBJ kernels are decoded once. Operands refer to packed four-lane registers.
// There is no generated executable source and branches can only jump forward.
export function shaderRuntime({tag, bytesType, bitmapOf, dispatcher, complete, errors}) {
    const programs = new WeakMap();
    const invalid = (message = "Programme Pixel Bender invalide.", id = 2004) => {
        throw new errors.ArgumentError(message, id);
    };
    const types = ["", "float", "float2", "float3", "float4", "matrix2x2", "matrix3x3", "matrix4x4",
        "int", "int2", "int3", "int4", "string", "bool", "bool2", "bool3", "bool4"];
    const sizes = [0, 1, 2, 3, 4, 4, 9, 16, 1, 2, 3, 4, 0, 1, 2, 3, 4];
    class ShaderParameter {
        #index; #type; #value = null;
        constructor(index = 0, type = null) {
            this.#index = index;
            this.#type = type;
            tag(this, "ShaderParameter");
        }
        get index() { return this.#index; }
        get type() { return this.#type; }
        get value() { return this.#value; }
        set value(value) {
            if (value != null && (!Array.isArray(value) || this.#type && value.length !== sizes[types.indexOf(this.#type)]))
                invalid("Taille du paramètre de shader incorrecte.");
            this.#value = value;
        }
    }
    class ShaderInput {
        #index; #channels; #input = null; #width = 0; #height = 0;
        constructor(index = 0, channels = 0) {
            this.#index = index;
            this.#channels = channels;
            tag(this, "ShaderInput");
        }
        get index() { return this.#index; }
        get channels() { return this.#channels; }
        get input() { return this.#input; }
        set input(value) {
            if (value != null && !bitmapOf(value) && !(value instanceof bytesType) && !Array.isArray(value))
                invalid("Entrée de shader incorrecte.");
            this.#input = value;
        }
        get width() { return this.#width; }
        set width(n) { this.#width = n | 0; }
        get height() { return this.#height; }
        set height(n) { this.#height = n | 0; }
    }

    function parse(code) {
        if (!(code instanceof bytesType) || code.length > 1048576) invalid();
        const raw = code.bytes(), view = new DataView(raw.buffer, raw.byteOffset, raw.length);
        const decoder = new TextDecoder(), fields = Object.create(null), params = [], inputs = [], ops = [], scopes = [];
        const registers = new Map();
        let pos = 0, metadata = fields, output, coord;
        const take = count => {
            if (pos + count > raw.length) invalid();
            pos += count;
            return pos - count;
        };
        const octet = () => raw[take(1)];
        const word = () => view.getUint16(take(2), true);
        const integer = () => view.getInt32(take(4), true);
        const real = () => view.getFloat32(take(4));
        const text = count => {
            const start = pos;
            if (count === undefined) {
                const end = raw.indexOf(0, pos);
                if (end < 0) invalid();
                pos = end + 1;
                return decoder.decode(raw.subarray(start, end));
            }
            take(count);
            return decoder.decode(raw.subarray(start, pos));
        };
        const reg = id => {
            if (!registers.has(id)) registers.set(id, registers.size * 4);
            return registers.get(id);
        };
        const dest = (id, mask) => [0,1,2,3].filter(i => mask & (8 >> i)).map(i => reg(id) + i);
        const source = count => {
            const base = reg(word()), order = octet();
            return Array.from({length: count}, (_, i) => base + ((order >> (6 - 2 * i)) & 3));
        };
        const expose = (target, key, value) => {
            if (!key || Object.hasOwn(target, key) || key in target) invalid();
            Object.defineProperty(target, key, {value, enumerable: true, writable: true, configurable: true});
        };
        reg(0x8000);
        while (pos < raw.length) {
            const op = octet();
            if (op === 0xa5) { fields.version = integer(); continue; }
            if (op === 0xa4) { fields.name = text(word()); continue; }
            if (op === 0xa1) {
                const direction = octet(), type = octet(), id = word(), mask = octet(), name = text();
                if (!sizes[type]) invalid();
                const slots = type >= 5 && type <= 7 ?
                    Array.from({length: sizes[type]}, (_, i) => reg(id + Math.floor(i / (type - 3))) + i % (type - 3)) :
                    dest(id, mask);
                if (slots.length !== sizes[type]) invalid();
                if (direction === 2) {
                    if (output || slots.length > 4) invalid();
                    output = slots;
                    metadata = Object.create(null);
                } else if (direction !== 1) invalid();
                else if (name === "_OutCoord") coord = slots;
                else {
                    metadata = new ShaderParameter(params.length, types[type]);
                    expose(fields, name, metadata);
                    params.push({slots, parameter: metadata});
                }
                continue;
            }
            if (op === 0xa3) {
                const unit = octet(), channels = octet(), name = text();
                if (channels < 1 || channels > 4 || inputs[unit]) invalid();
                inputs[unit] = metadata = new ShaderInput(unit, channels);
                expose(fields, name, metadata);
                continue;
            }
            if (op === 0xa0 || op === 0xa2) {
                const type = octet(), key = text();
                if (!types[type]) invalid();
                const value = type === 12 ? text() : Array.from({length: sizes[type]}, () =>
                    type < 8 ? real() : view.getInt16(take(2), true));
                expose(op === 0xa0 ? fields : metadata, key, value);
                if (op === 0xa2 && key === "defaultValue" && metadata instanceof ShaderParameter) metadata.value = value.slice();
                continue;
            }
            if (!op) { take(7); continue; }
            if (op > 0x3e) invalid("Instruction Pixel Bender inconnue : " + op);
            const id = word(), flags = octet(), d = dest(id, flags >> 4), count = (flags & 3) + 1;
            const instruction = {op, d, int: !!(id & 0x8000)};
            if (op === 0x32) instruction.constant = instruction.int ? integer() : real();
            else {
                const matrix = (flags >> 2) & 3;
                if (matrix && op >= 0x20 && op <= 0x22) {
                    const base = word(), size = matrix + 1;
                    take(1);
                    instruction.size = size;
                    instruction.s = Array.from({length: size * size}, (_, i) => reg(base + Math.floor(i / size)) + i % size);
                    if (op === 0x20) instruction.d = instruction.s.map((_, i) => reg(id + Math.floor(i / size)) + i % size);
                } else instruction.s = source(count);
                instruction.unit = octet();
                if (op === 0x33) {
                    instruction.yes = source(d.length); take(1);
                    instruction.no = source(d.length); take(1);
                }
                if (op === 0x34) scopes.push(instruction);
                if (op === 0x35 || op === 0x36) {
                    const open = scopes.pop();
                    if (!open || op === 0x35 && open.op !== 0x34) invalid();
                    open.jump = ops.length;
                    if (op === 0x35) scopes.push(instruction);
                }
            }
            ops.push(instruction);
        }
        if (!output || !ops.length || scopes.length || registers.size > 4096) invalid();
        code.position = pos;
        programs.set(fields, {ops, inputs, params, output, coord, length: registers.size * 4});
        return tag(fields, "ShaderData");
    }

    class Shader {
        #data = null; #hint = "full";
        constructor(code = null) { if (code != null) this.byteCode = code; }
        set byteCode(code) { this.#data = parse(code); }
        get data() { return this.#data; }
        set data(value) {
            if (value != null && !programs.has(value)) invalid();
            this.#data = value;
        }
        get precisionHint() { return this.#hint; }
        set precisionHint(value) {
            if (value !== "fast" && value !== "full") invalid();
            this.#hint = value;
        }
    }

    function sampler(input) {
        const texture = input.input, bitmap = bitmapOf(texture), channels = input.channels;
        const width = bitmap?.width ?? input.width, height = bitmap?.height ?? input.height;
        if (width <= 0 || height <= 0 || !texture) invalid("Entrée de texture manquante.");
        let data;
        if (bitmap) data = bitmap.context.getImageData(0, 0, width, height).data;
        else if (texture instanceof bytesType) {
            const bytes = texture.bytes();
            data = new DataView(bytes.buffer, bytes.byteOffset, bytes.length);
        } else data = texture;
        if (!bitmap && width * height * channels > (data instanceof DataView ? data.byteLength / 4 : data.length)) invalid();
        const read = (x, y, i) => {
            if (x < 0 || y < 0 || x >= width || y >= height || i >= channels) return 0;
            const at = (y * width + x) * (bitmap ? 4 : channels) + i;
            return bitmap ? data[at] / 255 : data instanceof DataView ? data.getFloat32(at * 4, texture.endian === "littleEndian") : data[at];
        };
        return (u, v, i, linear) => {
            if (!linear) return read(Math.floor(u), Math.floor(v), i);
            const x = Math.floor(u - .5), y = Math.floor(v - .5), dx = u - .5 - x, dy = v - .5 - y;
            return (read(x,y,i) * (1-dx) + read(x+1,y,i) * dx) * (1-dy) +
                (read(x,y+1,i) * (1-dx) + read(x+1,y+1,i) * dx) * dy;
        };
    }

)JS" R"JS(    const scalar = [
        null, (a,b) => a+b, (a,b) => a-b, (a,b) => a*b, (_,b) => 1/b, (a,b) => a/b,
        Math.atan2, Math.pow, (a,b) => a-b*Math.floor(a/b), Math.min, Math.max, (a,b) => +(b >= a),
        ...[Math.sin, Math.cos, Math.tan, Math.asin, Math.acos, Math.atan, Math.exp, x => 2**x,
            Math.log, Math.log2, Math.sqrt, x => 1/Math.sqrt(x), Math.abs, Math.sign, Math.floor,
            Math.ceil, x => x-Math.floor(x), x => x, Math.trunc, Number].map(fn => (_,b) => fn(b)),
    ];
    scalar[0x2c] = (_,b) => +!b;
    scalar[0x2d] = (a,b) => +(!!a && !!b);
    scalar[0x2e] = (a,b) => +(!!a || !!b);
    scalar[0x2f] = (a,b) => +(!!a !== !!b);
    for (let op = 0x37; op <= 0x3a; op++) scalar[op] = (_,b) => +!!b;

    function prepare(program, overrides) {
        const {length, inputs, params, coord, output, ops} = program;
        const textures = inputs.map((input, i) => sampler(overrides?.[i] ?
            {input: overrides[i], channels: input.channels} : input));
        const values = new Float32Array(length), registers = new Float32Array(length), temp = new Float32Array(16);
        for (const {parameter, slots} of params) {
            const value = parameter.value;
            if (value) slots.forEach((lane,i) => { values[lane] = value[i]; });
        }
        // Fold uniform-only kernels to a single execution for solid fills.
        const usesCoord = lanes => lanes?.some(lane => coord.includes(lane));
        const uniform = !coord || (!usesCoord(output) &&
            !ops.some(inst => usesCoord(inst.s) || usesCoord(inst.d) || usesCoord(inst.yes) || usesCoord(inst.no)));
        let computed = false;
        return (x, y) => {
            if (uniform && computed) return registers;
            computed = true;
            registers.set(values);
            if (coord) { registers[coord[0]] = x + .5; registers[coord[1]] = y + .5; }
            for (let pc = 0; pc < ops.length; ++pc) {
                const {op, d, s, constant, unit, int, size, jump, yes, no} = ops[pc];
                const fn = scalar[op];
                if (fn) {
                    for (let i = 0; i < d.length; ++i) temp[i] = fn(registers[d[i]], registers[s[i % s.length]]);
                } else if (op === 0x32) temp.fill(constant, 0, d.length);
                else if (op === 0x30 || op === 0x31) {
                    const read = textures[unit];
                    if (!read) invalid();
                    for (let i = 0; i < d.length; ++i) temp[i] = read(registers[s[0]], registers[s[1]], i, op === 0x31);
                } else if (op === 0x34 || op === 0x35) {
                    if (op === 0x35 || !registers[s[0]]) pc = jump;
                    continue;
                } else if (op === 0x36) continue;
                else if (op === 0x33) {
                    const chosen = registers[s[0]] ? yes : no;
                    for (let i = 0; i < d.length; ++i) temp[i] = registers[chosen[i]];
                } else if (op >= 0x20 && op <= 0x22) {
                    if (!size) invalid();
                    for (let i = 0; i < d.length; i++) {
                        let sum = 0;
                        for (let j = 0; j < size; j++) {
                            const a = op === 0x20 ? d[j * size + i % size] : d[j];
                            const b = op === 0x22 ? s[j * size + i] : s[Math.floor(i / (op === 0x20 ? size : 1)) * size + j];
                            sum += registers[a] * registers[b];
                        }
                        temp[i] = sum;
                    }
                } else if (op === 0x27) {
                    for (let i = 0; i < 3; i++) {
                        const a = (i+1)%3, b = (i+2)%3;
                        temp[i] = registers[d[a]] * registers[s[b]] - registers[d[b]] * registers[s[a]];
                    }
                } else if (op >= 0x23 && op <= 0x26) {
                    let total = 0;
                    for (let i = 0; i < s.length; ++i) {
                        const a = registers[d[i]], b = registers[s[i]];
                        total += op === 0x26 ? a*b : op === 0x25 ? (a-b)**2 : b*b;
                    }
                    if (op === 0x23) {
                        const norm = Math.sqrt(total);
                        for (let i = 0; i < d.length; i++) temp[i] = registers[s[i]] / norm;
                    } else temp.fill(op === 0x26 ? total : Math.sqrt(total), 0, d.length);
                } else if (op >= 0x28 && op <= 0x2b) {
                    const a = registers[d[0]], b = registers[s[0]];
                    registers[0] = +(op === 0x28 ? a === b : op === 0x29 ? a !== b : op === 0x2a ? a < b : a <= b);
                    continue;
                } else if (op === 0x3b || op === 0x3c) {
                    const same = d.every((lane, i) => registers[lane] === registers[s[i]]);
                    registers[0] = +(op === 0x3b ? same : !same);
                    continue;
                } else if (op === 0x3d || op === 0x3e) temp[0] = +(op === 0x3d ?
                    s.some(lane => registers[lane]) : s.every(lane => registers[lane]));
                else invalid();
                for (let i = 0; i < d.length; ++i) registers[d[i]] = int ? temp[i] | 0 : temp[i];
            }
            return registers;
        };
    }

    function computation(shader, target, width, height, overrides) {
        if (!shader || !target) throw new errors.TypeError("Shader ou destination manquante.", 2007);
        const program = programs.get(shader.data);
        if (!program) invalid();
        const bitmap = bitmapOf(target), byteArray = target instanceof bytesType;
        const {output} = program, channels = output.length;
        if (bitmap) { width = bitmap.width; height = bitmap.height; }
        const count = width * height;
        if (width <= 0 || height <= 0 || count > 16777216 || count * (program.ops.length + program.length / 4) > 268435456)
            invalid("Calcul de shader trop volumineux.");
        if (!bitmap && ((!byteArray && !Array.isArray(target)) || target.length < count * channels * (byteArray ? 4 : 1)))
            invalid("Taille de la destination du shader incorrecte.", 2172);
        const kernel = prepare(program, overrides);
        const image = bitmap?.context.createImageData(width, height);
        const data = image?.data ?? new Float32Array(count * channels);
        let cursor = 0;
        return {
            get progress() { return cursor / count; },
            step(limit) {
                const end = Math.min(count, cursor + limit);
                for (; cursor < end; cursor++) {
                    const registers = kernel(cursor % width, Math.floor(cursor / width));
                    if (bitmap) {
                        const at = cursor * 4;
                        for (let i = 0; i < channels; i++) data[at+i] = registers[output[i]] * 255;
                        if (channels < 4) data[at+3] = 255;
                    } else for (let i = 0; i < channels; i++) data[cursor * channels + i] = registers[output[i]];
                }
                if (cursor < count) return false;
                if (bitmap) {
                    bitmap.context.putImageData(image, 0, 0);
                    bitmap.update();
                } else if (byteArray) {
                    target.position = 0;
                    for (const value of data) target.writeFloat(value);
                } else for (let i = 0; i < data.length; i++) target[i] = data[i];
                return true;
            },
        };
    }

    function job(shader = null, target = null, width = 0, height = 0) {
        let pending, timer, progress = NaN, started = false;
        const view = dispatcher();
        return Object.defineProperties(view, {
            shader: {get: () => shader, set: value => { shader = value; }},
            target: {get: () => target, set: value => { target = value; }},
            width: {get: () => width | 0, set: value => { width = value | 0; }},
            height: {get: () => height | 0, set: value => { height = value | 0; }},
            progress: {get: () => progress},
            cancel: {value() { clearTimeout(timer); pending = null; }},
            start: {value(waitForCompletion = false) {
                if (started) invalid("Cette tâche a déjà été lancée.", 2172);
                const destination = target;
                const task = computation(shader, target, width | 0, height | 0);
                started = true;
                if (waitForCompletion) { task.step(Infinity); progress = 1; return; }
                progress = 0;
                pending = task;
                const run = () => {
                    if (pending !== task) return;
                    const deadline = performance.now() + 6;
                    do {
                        const done = task.step(256);
                        progress = task.progress;
                        if (done) {
                            pending = null;
                            complete(view, destination);
                            return;
                        }
                    } while (performance.now() < deadline);
                    timer = setTimeout(run, 0);
                };
                timer = setTimeout(run, 0);
            }},
        });
    }
    return {
        Shader, ShaderInput, ShaderParameter, parse, job,
        inputs: shader => programs.get(shader?.data)?.inputs ?? [],
        draw(shader, bitmap, overrides) { computation(shader, bitmap, 0, 0, overrides).step(Infinity); },
    };
}
)JS";
}
