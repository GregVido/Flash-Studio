#pragma once

#include <string_view>

namespace flash::web
{
inline constexpr std::string_view builtins_runtime = R"JS(
export function as3Date(...args) {
    return new.target ? Reflect.construct(Date, args, new.target) : Date(...args);
}
as3Date.prototype = Object.create(Date.prototype, {
    constructor: {value: as3Date, writable: true, configurable: true},
});
Object.assign(as3Date, {parse: Date.parse, UTC: Date.UTC});
for (const name of ["Date", "Day", "FullYear", "Hours", "Milliseconds", "Minutes", "Month", "Seconds"]) {
    const property = name[0].toLowerCase() + name.slice(1);
    for (const utc of [false, true]) {
        const method = (utc ? "UTC" : "") + name;
        const read = Date.prototype["get" + method], write = Date.prototype["set" + method];
        Object.defineProperty(as3Date.prototype, property + (utc ? "UTC" : ""), {get: read, set: write});
    }
}
Object.defineProperties(as3Date.prototype, {
    time: {get: Date.prototype.getTime, set: Date.prototype.setTime},
    timezoneOffset: {get: Date.prototype.getTimezoneOffset},
});
Object.defineProperty(as3Date, Symbol.hasInstance, {value: value => value instanceof Date});

const expressions = new WeakMap();
const regexpSource = Object.getOwnPropertyDescriptor(RegExp.prototype, "source").get;
const regexpFlags = Object.getOwnPropertyDescriptor(RegExp.prototype, "flags").get;
function compactExtendedPattern(pattern) {
    let result = "", inClass = false;
    for (let index = 0; index < pattern.length; ++index) {
        const character = pattern[index];
        if (character === "\\" && index + 1 < pattern.length) result += character + pattern[++index];
        else if (character === "[") { inClass = true; result += character; }
        else if (character === "]") { inClass = false; result += character; }
        else if (inClass || !/\s/.test(character) && character !== "#") result += character;
        else if (character === "#") while (index + 1 < pattern.length && !/[\n\r]/.test(pattern[index + 1])) ++index;
    }
    return result;
}

export function as3RegExp(pattern = "", flags) {
    if (!new.target && expressions.has(pattern) && flags === undefined) return pattern;
    const source = pattern instanceof RegExp ? pattern.source : String(pattern);
    const mode = flags === undefined && pattern instanceof RegExp ? pattern.flags : String(flags ?? "");
    const extended = mode.includes("x");
    if (mode.indexOf("x") !== mode.lastIndexOf("x")) throw new SyntaxError("Indicateur RegExp x répété.");
    const regex = Reflect.construct(RegExp, [extended ? compactExtendedPattern(source) : source, mode.replace("x", "")],
        new.target ?? as3RegExp);
    expressions.set(regex, {source: extended ? source : regexpSource.call(regex), extended});
    return regex;
}
as3RegExp.prototype = Object.create(RegExp.prototype, {
    constructor: {value: as3RegExp, writable: true, configurable: true},
    dotall: {get() { return this.dotAll; }},
    extended: {get() { return expressions.get(this)?.extended ?? false; }},
    source: {get() { return expressions.get(this)?.source ?? regexpSource.call(this); }},
    flags: {get() { return regexpFlags.call(this) + (this.extended ? "x" : ""); }},
});
Object.defineProperty(as3RegExp, Symbol.hasInstance, {value: value => value instanceof RegExp});

const errorIDs = new WeakMap();
export function initializeError(error, message = "", id = 0) {
    error.message = String(message);
    errorIDs.set(error, id | 0);
}
const errorProperties = {
    errorID: {get() { return errorIDs.get(this) ?? 0; }},
    getStackTrace: {value() { return this.stack ?? null; }, writable: true, configurable: true},
};
function errorClass(name, base, native = base) {
    const error = ({
        [name]: function(message = "", id = 0) {
            const value = Reflect.construct(native, [String(message)], new.target ?? error);
            errorIDs.set(value, id | 0);
            return value;
        },
    })[name];
    error.prototype = Object.create(base.prototype, {
        constructor: {value: error, writable: true, configurable: true},
        name: {value: name, writable: true, configurable: true},
        ...errorProperties,
    });
    if (native === base) Object.defineProperty(error, Symbol.hasInstance, {value: value => value instanceof native});
    return error;
}
export const as3Errors = Object.fromEntries([
    ["Error", Error], ["EvalError", EvalError], ["RangeError", RangeError], ["ReferenceError", ReferenceError],
    ["SyntaxError", SyntaxError], ["TypeError", TypeError], ["URIError", URIError],
].map(([name, base]) => [name, errorClass(name, base)]));
for (const name of ["ArgumentError", "DefinitionError", "SecurityError", "UninitializedError", "VerifyError"])
    as3Errors[name] = errorClass(name, as3Errors.Error, Error);
// The release player identifies errors by number; detailed strings are debugger resources.
as3Errors.Error.getErrorMessage = index => "Error #" + (index | 0);
as3Errors.Error.throwError = (type, index, ...args) => {
    const message = as3Errors.Error.getErrorMessage(index).replace(/%([1-9])/g, (_, n) => String(args[n-1]));
    throw new type(message, index);
};
)JS";
}
