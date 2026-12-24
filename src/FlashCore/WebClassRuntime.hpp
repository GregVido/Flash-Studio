#pragma once

#include <string_view>

namespace flash::web
{
inline constexpr std::string_view class_runtime = R"JS(const owns = (object, key) => Object.hasOwn(object, key);
const originalNumber = Number;
const originalMath = Math;
const mathIntrinsics = ["abs", "ceil", "floor", "trunc", "sqrt", "min", "max"]
    .map(name => [name, Math[name]]);
function nativeMathAvailable(mask) {
    if (Math !== originalMath) return false;
    for (let index = 0; mask; ++index, mask >>>= 1) {
        if (!(mask & 1)) continue;
        const [name, intrinsic] = mathIntrinsics[index];
        if (Object.getOwnPropertyDescriptor(Math, name)?.value !== intrinsic) return false;
    }
    return true;
}
const classNames = new WeakMap();
const classObjects = new WeakSet();
const sharedPrototypes = new Set([Object.prototype, Function.prototype, Boolean.prototype, String.prototype, Number.prototype]);
const prototypes = new WeakMap();
const methodReceivers = new WeakMap();
const emptyArguments = [];
export function as3Object(value) { return value ?? {}; }
as3Object.prototype = Object.prototype;
export const instrumentation = {trace:null, allocation:null};
as3Object._init = () => { classPrototype(as3Object); };
export function as3Function(value) {
    if (arguments.length === 0) return as3Function.createEmptyFunction();
    if (typeof value !== "function") throw new TypeError("Function attendue.");
    return value;
}
as3Function.createEmptyFunction = () => function () {};
as3Function.prototype = Function.prototype;
export function registerClass(value) { classObjects.add(value); return value; }
function classPrototype(value) {
    if (!classObjects.has(value))
        return value != null && typeof value !== "function" && owns(Object(value), "prototype") ? value.prototype : undefined;
    const prototype = value.prototype;
    if (!sharedPrototypes.has(prototype)) return prototype;
    if (!prototypes.has(value)) {
        const descriptors = Object.getOwnPropertyDescriptors(prototype);
        delete descriptors.constructor;
        prototypes.set(value, Object.create(null, descriptors));
    }
    return prototypes.get(value);
}
export function as3Class(value) {
    if (new.target || (value != null && !classObjects.has(value)))
        throw new TypeError("Conversion ActionScript invalide vers Class.");
    return value ?? null;
}
Object.defineProperty(as3Class, Symbol.hasInstance, {value: value => classObjects.has(value)});
Object.defineProperty(as3Class.prototype, "prototype", {get() { return classPrototype(this); }});
const dictionaries = new WeakMap();
const referenceKey = key => (typeof key === "object" && key !== null) || typeof key === "function";

export function scriptDictionary(weak) {
    const strong = new Map(), references = weak ? new WeakMap() : null, weakKeys = weak ? new Set() : null;
    const collected = weak ? new FinalizationRegistry(reference => weakKeys.delete(reference)) : null;
    const table = {
        get(key) { return references && referenceKey(key) ? references.get(key)?.value : strong.get(key); },
        has(key) { return references && referenceKey(key) ? references.has(key) : strong.has(key); },
        set(key, value) {
            if (references && referenceKey(key)) {
                const entry = references.get(key);
                if (entry) entry.value = value;
                else {
                    const reference = new WeakRef(key);
                    references.set(key, {reference, value});
                    weakKeys.add(reference);
                    collected.register(key, reference, reference);
                }
            } else strong.set(key, value);
            return value;
        },
        delete(key) {
            if (references && referenceKey(key)) {
                const entry = references.get(key);
                if (entry) {
                    weakKeys.delete(entry.reference);
                    collected.unregister(entry.reference);
                    references.delete(key);
                }
            } else strong.delete(key);
            return true;
        },
        *keys() {
            yield* strong.keys();
            if (weakKeys) for (const reference of weakKeys) {
                const key = reference.deref();
                if (key !== undefined) yield key;
            }
        },
    };
    const view = new Proxy({}, {
        get: (target, key) => table.has(key) ? table.get(key) : target[key],
        set: (_, key, value) => (table.set(key, value), true),
        has: (_, key) => table.has(key),
        deleteProperty: (_, key) => table.delete(key),
        ownKeys: () => [...strong.keys()].filter(key => typeof key === "string"),
        getOwnPropertyDescriptor: (_, key) => table.has(key) ?
            {configurable: true, enumerable: true, writable: true, value: table.get(key)} : undefined,
    });
    dictionaries.set(view, table);
    return view;
}

function getIndex(object, key) {
    const dictionary = dictionaries.get(object);
    if (dictionary) return dictionary.get(key);
    if (key === "prototype") return classPrototype(object);
    const value = object[key];
    if (typeof key === "string" && Array.isArray(object) && !vectors.has(object) && owns(arrayMethods, key)) {
        const method = value === undefined && !owns(object, key) || key === "sort" && value === Array.prototype.sort ?
            arrayMethods[key] : value;
        if (typeof method === "function" && method === arrayMethods[key]) return method.bind(object);
    }
    return value;
}
function setIndex(object, key, value) {
    const dictionary = dictionaries.get(object);
    return dictionary ? dictionary.set(key, value) : (object[key] = value);
}
function enumerable(value, each) {
    if (value == null) return emptyArguments;
    const dictionary = dictionaries.get(value);
    const keys = dictionary ? dictionary.keys() : Object.keys(value);
    if (!each) return keys;
    return function* () { for (const key of keys) yield dictionary ? dictionary.get(key) : value[key]; }();
}

function enumerationNext(state, object, index) {
    if (object == null) return 0;
    if (!index || !state.keys) state.keys = Array.from(enumerable(object, false));
    const dictionary = dictionaries.get(object);
    while (index < state.keys.length) {
        const key = state.keys[index++];
        if (dictionary ? dictionary.has(key) : Object.hasOwn(Object(object), key)) return index;
    }
    state.keys = null;
    return 0;
}
export const convertedClassName = value => classNames.get(value)?.name;
export function convertedDescription(value) {
    const record = classNames.get(value);
    return record?.registry.describe(record.name, record.staticAccess);
}
// AS3 slots live outside the proxy target. Keep them out of for..in and expose
// a separate public trait layout for AMF, shared by instances of the same class.
const storageLayouts = new WeakMap();
export function convertedStorageLayout(value) {
    const record = classNames.get(value);
    if (!record || record.staticAccess) return null;
    const prototype = Object.getPrototypeOf(record.view);
    let layout = storageLayouts.get(prototype);
    if (!layout) {
        const fields = new Set(), declared = new Set();
        const description = record.registry.describe(record.name, false);
        for (const trait of description.traits) {
            declared.add(trait.name);
            if (trait.kind !== "variable" && trait.access !== "readwrite") continue;
            if (!trait.metadata?.some(([name]) => name === "Transient")) fields.add(trait.name);
        }
        layout = {fields, declared, dynamic: !description.sealed};
        storageLayouts.set(prototype, layout);
    }
    return layout;
}
export const convertedMethodReceiver = value => methodReceivers.get(value)?.deref();
// Look up an existing closure for the same AVM2 method on a different
// instance. Do not bind a new method or compare names across loader domains.
export function boundMethodOn(callback, instance) {
    const source = classNames.get(convertedMethodReceiver(callback));
    const target = classNames.get(instance);
    if (!source || !target || source.registry !== target.registry || source.name !== target.name) return;
    for (const [definition, bound] of source.members)
        if (bound === callback) return target.members?.get(definition);
}

const objectMethods = {
    valueOf: Object.prototype.valueOf,
    isPrototypeOf: Object.prototype.isPrototypeOf,
    hasOwnProperty(key) {
        return Object.prototype.hasOwnProperty.call(this, key) || !!convertedStorageLayout(this)?.declared.has(String(key));
    },
    propertyIsEnumerable: Object.prototype.propertyIsEnumerable,
    toString() {
        const name = convertedClassName(this);
        return name ? "[object " + name.slice(name.lastIndexOf(".") + 1) + "]" : Object.prototype.toString.call(this);
    },
};

const nativeBases = new Set(["", "Object", "flash.accessibility.AccessibilityImplementation", "flash.events.Event", "flash.events.EventDispatcher", "flash.display.DisplayObject",
    "flash.display.InteractiveObject", "flash.display.DisplayObjectContainer", "flash.display.Sprite", "flash.display.MovieClip",
    "flash.display.SimpleButton", "flash.display.Shape", "flash.display.Loader", "flash.display.Bitmap", "flash.display.BitmapData",
    "flash.text.TextField", "flash.text.Font", "flash.net.Socket", "flash.net.XMLSocket",
    "flash.net.URLLoader", "flash.net.LocalConnection", "flash.media.Sound", "flash.utils.ByteArray", "flash.utils.Timer",
    "Error", "EvalError", "RangeError", "ReferenceError", "SyntaxError", "TypeError", "URIError",
    "ArgumentError", "DefinitionError", "SecurityError", "UninitializedError", "VerifyError"]);

function defaultValue(type) {
    if (type === "*") return undefined;
    if (type === "Boolean") return false;
    if (type === "int" || type === "uint") return 0;
    if (type === "Number") return NaN;
    return null;
}

function coerce(type, value) {
    if (type === "int") return value | 0;
    if (type === "uint") return value >>> 0;
    if (type === "Number") return Number(value);
    if (type === "Boolean") return Boolean(value);
    if (type === "String") return value == null ? null : String(value);
    if (type !== "*" && value === undefined) return null;
    return value;
}

const vectors = new WeakMap();
const vectorBase = Object.freeze({});
const toInt = value => value | 0;
const toUint = value => value >>> 0;
const defineInteger = (convert, minimum, maximum) => Object.defineProperties(convert, {
    MIN_VALUE: {value: minimum, enumerable: true},
    MAX_VALUE: {value: maximum, enumerable: true},
    [Symbol.hasInstance]: {value: value => Number.isInteger(value) && value >= minimum && value <= maximum},
});
export const integerTypes = {int: defineInteger(toInt, -2147483648, 2147483647), uint: defineInteger(toUint, 0, 4294967295)};
const vectorIndex = /^(0|[1-9]\d*)$/;

export function typedVector(type, initial, fixed, elementAt = null) {
    const items = [];
    const keyType = type.slice(type.lastIndexOf(".") + 1);
    const append = value => items.push(coerce(keyType, value));
    if (typeof initial === "number") {
        const size = initial >>> 0;
        if (size > 0x1000000) throw new RangeError("Taille de Vector invalide.");
        items.length = size;
        // Native producers can populate a fresh vector before it becomes
        // observable. Preserve the same element coercion as indexed writes.
        if (elementAt) {
            for (let i = 0; i < size; ++i) items[i] = coerce(keyType, elementAt(i));
        } else items.fill(keyType === "Number" ? 0 : defaultValue(keyType));
    } else for (const value of initial ?? []) append(value);
    let oldMethods;
    const view = new Proxy(items, {
        get(target, key, receiver) {
            if (key === "fixed") return fixed;
            if (typeof key === "string" && key.charCodeAt(0) <= 57 && vectorIndex.test(key)) {
                if (Number(key) >= items.length) throw new RangeError("Indice de Vector hors limites.");
                return Reflect.get(target, key, receiver);
            }
            if (key === "push" || key === "pop" || key === "shift" || key === "unshift" || key === "splice") {
                oldMethods ??= new Map();
                if (!oldMethods.has(key)) oldMethods.set(key, (...args) => {
                    if (key === "push" || key === "unshift") args = args.map(value => coerce(keyType, value));
                    if (key === "splice") {
                        const tail = Math.trunc(Number(args[0])) || 0;
                        const start = tail < 0 ? Math.max(0, items.length + tail) : Math.min(items.length, tail);
                        const removed = args.length === 0 ? 0 : args.length === 1 ? items.length - start :
                            Math.min(items.length - start, Math.max(0, Math.trunc(Number(args[1])) || 0));
                        if (fixed && removed !== Math.max(0, args.length - 2)) throw new RangeError("Vector de taille fixe.");
                        args = args.slice(0, 2).concat(args.slice(2).map(value => coerce(keyType, value)));
                        return typedVector(type, items.splice(...args), false);
                    }
                    if (fixed && (key === "push" || key === "unshift" ? args.length : items.length))
                        throw new RangeError("Vector de taille fixe.");
                    return Reflect.apply(Array.prototype[key], items, args);
                });
                return oldMethods.get(key);
            }
            return Reflect.get(target, key, receiver);
        },
        set(target, key, value) {
            if (key === "fixed") { fixed = Boolean(value); return true; }
            if (key === "length") {
                const count = value >>> 0, old = items.length;
                if (count > 0x1000000 || (fixed && count !== old)) throw new RangeError("Taille de Vector invalide.");
                items.length = count;
                if (count > old) items.fill(keyType === "Number" ? 0 : defaultValue(keyType), old);
                return true;
            }
            if (typeof key !== "string" || !vectorIndex.test(key)) return false;
            const index = Number(key);
            if (index > items.length || (fixed && index === items.length)) throw new RangeError("Indice de Vector hors limites.");
            return Reflect.set(target, key, coerce(keyType, value));
        },
        deleteProperty(_, key) {
            if (typeof key === "string" && vectorIndex.test(key) && Number(key) < items.length) return false;
            return true;
        },
    });
    vectors.set(view, type);
    return view;
}

const arrayMethods = {
    sort(compare, flags = 0) {
        const items = this;
        if (typeof compare === "number") { flags = compare; compare = undefined; }
        if (!flags) return Array.prototype.sort.call(items, compare);
        const order = (left, right) => {
            let a = left, b = right;
            if (flags & 16) { a = Number(a); b = Number(b); }
            else {
                a = String(a); b = String(b);
                if (flags & 1) { a = a.toLowerCase(); b = b.toLowerCase(); }
            }
            const result = compare ? Number(compare(left, right)) || 0 : a < b ? -1 : a > b ? 1 : 0;
            return flags & 2 ? -result : result;
        };
        const entries = items.map((value, index) => ({value, index})).sort((a, b) => order(a.value, b.value));
        if ((flags & 4) && entries.some((entry, index) => index && order(entries[index - 1].value, entry.value) === 0)) return 0;
        if (flags & 8) return entries.map(item => item.index);
        entries.forEach((entry, index) => { items[index] = entry.value; });
        return items;
    },
    sortOn(fields, options = 0) { return sortOn(this, fields, options); },
    insertAt(index, value) { Array.prototype.splice.call(this, index | 0, 0, value); },
    removeAt(index) { return Array.prototype.splice.call(this, index | 0, 1)[0]; },
};

export function as3Array(...args) {
    return Reflect.construct(Array, args, new.target ?? as3Array);
}
as3Array.prototype = Object.create(Array.prototype, {
    constructor: {value: as3Array, writable: true, configurable: true},
    ...Object.fromEntries(Object.entries(arrayMethods).map(([name, method]) =>
        [name, {value: method, writable: true, configurable: true}])),
});
Object.defineProperty(as3Array, Symbol.hasInstance, {value: value => Array.isArray(value) && !vectors.has(value)});

function sortOn(items, fields, options = 0) {
    if (!Array.isArray(items)) throw new TypeError("Tableau ActionScript requis.");
    const names = Array.isArray(fields) ? fields : [fields];
    const flags = Array.isArray(options) ? options : names.map(() => options);
    const compare = ([left], [right]) => {
        for (const [index, name] of names.entries()) {
            const settings = flags[index] | 0;
            let a = left?.[name], b = right?.[name];
            if (settings & 16) {
                a = Number(a); b = Number(b);
                if (Number.isNaN(a)) a = Infinity;
                if (Number.isNaN(b)) b = Infinity;
            } else {
                a = String(a); b = String(b);
                if (settings & 1) { a = a.toLowerCase(); b = b.toLowerCase(); }
            }
            const order = a < b ? -1 : a > b ? 1 : 0;
            if (order) return settings & 2 ? -order : order;
        }
        return 0;
    };
    const rows = items.map((value, index) => [value, index]).sort(compare);
    if ((flags[0] & 4) && rows.some((row, index) => index && compare(rows[index - 1], row) === 0)) return 0;
    if (flags[0] & 8) return rows.map(([, index]) => index);
    rows.forEach(([value], index) => { items[index] = value; });
    return items;
}

export class ConvertedClasses {
    #definitions;
    #hooks;
    #records = new WeakMap();
    #types = new Map();
    #parents = new Map();
    #ancestry = new Map();
    #members = new Map();
    #prototypes = new Map();
    #depth = 0;
    #activeOwner = "";

    constructor(definitions, hooks = {}) {
        this.#definitions = definitions;
        this.#hooks = hooks;
    }

    #definition(name) {
        if (!owns(this.#definitions, name)) throw new Error("Classe ActionScript indisponible : " + name);
        return this.#definitions[name];
    }

    #lineage(name) {
        const known = this.#parents.get(name);
        if (known) return known;
        const chain = [], seen = new Set();
        for (let current = name; owns(this.#definitions, current); current = this.#definition(current).base) {
            if (seen.has(current) || chain.length >= 128) throw new Error("Héritage ActionScript invalide : " + name);
            seen.add(current);
            chain.push(current);
        }
        this.#parents.set(name, chain);
        return chain;
    }

    #record(name, host, staticAccess) {
        const { sealed } = this.#definition(name);
        return { name, host, staticAccess, sealed, registry: this, layers: [], members: null,
            dynamic: Object.create(null), phase: "declared", view: null };
    }

    #prototype(name) {
        if (!this.#prototypes.has(name)) {
            for (const owner of this.#lineage(name).slice().reverse()) {
                if (this.#prototypes.has(owner)) continue;
                const parent = this.#definition(owner).base;
                this.#prototypes.set(owner, Object.create(this.#prototypes.get(parent) ?? Object.prototype));
            }
        }
        return this.#prototypes.get(name) ?? Object.prototype;
    }

    #findMember(staticAccess, start, lexical, key) {
        const members = staticAccess ? "statics" : "methods";
        const slots = staticAccess ? "staticSlots" : "slots";
        const search = owner => {
            const def = this.#definition(owner);
            const field = Object.hasOwn(def[slots], key) ? def[slots][key] : null;
            const method = Object.hasOwn(def[members], key) ? def[members][key] : null;
            const getter = def[members]["get:" + key], setter = def[members]["set:" + key];
            return { owner, field, method, getter, setter };
        };
        if (lexical) {
            const entry = search(lexical);
            if (entry.field?.hidden || entry.method?.hidden || entry.getter?.hidden || entry.setter?.hidden) return entry;
        }
        let accessor = null;
        const chain = staticAccess ? [start] : this.#lineage(start);
        for (const owner of chain) {
            const entry = search(owner);
            if (entry.field && !entry.field.hidden || entry.method && !entry.method.hidden)
                return accessor ?? entry;
            if (entry.getter && !entry.getter.hidden || entry.setter && !entry.setter.hidden) {
                accessor ??= { owner };
                if (!accessor.getter && entry.getter && !entry.getter.hidden) {
                    accessor.getter = entry.getter;
                    accessor.getterOwner = owner;
                }
                if (!accessor.setter && entry.setter && !entry.setter.hidden) {
                    accessor.setter = entry.setter;
                    accessor.setterOwner = owner;
                }
                if (accessor.getter && accessor.setter) break;
            }
        }
        return accessor;
    }

    #member(members, staticAccess, start, lexical, key) {
        if (typeof key !== "string") return null;
        const entry = this.#findMember(staticAccess, start, lexical, key);
        if (entry?.field) entry.layer = staticAccess ? 0 : this.#lineage(entry.owner).length - 1;
        if (entry !== null || members.size < 256) {
            members.entries[key] = entry;
            ++members.size;
        }
        return entry;
    }

    #invoke(record, owner, method, args) {
        if (!method) return undefined;
        if (method.error) throw new Error(method.error);
        const call = method.call;
        if (!call) throw new Error("Méthode ActionScript sans corps : " + owner);
        if (this.#depth >= 128) throw new RangeError("Profondeur des appels ActionScript dépassée.");
        if (instrumentation.trace) {
            const definition = this.#definition(owner);
            const table = record.staticAccess ? definition.statics : definition.methods;
            const name = Object.keys(table).find(key => table[key] === method);
            instrumentation.trace(owner, {name}, args);
        }
        const accelerated = method.wasm === undefined ? undefined : this.#hooks.wasm?.[method.wasm];
        if (accelerated && Number === originalNumber && args.length === accelerated.length &&
            (!method.wasmMath || nativeMathAvailable(method.wasmMath))) {
            let count = 0;
            while (count < args.length && typeof args[count] === "number") ++count;
            if (count === args.length) return accelerated(...args);
        }
        const previousOwner = this.#activeOwner;
        try {
            ++this.#depth;
            this.#activeOwner = owner;
            const context = this.#context(record, owner);
            switch (args.length) {
            case 0: return call(context);
            case 1: return call(context, args[0]);
            case 2: return call(context, args[0], args[1]);
            case 3: return call(context, args[0], args[1], args[2]);
            default: return call(context, ...args);
            }
        } finally {
            this.#activeOwner = previousOwner;
            --this.#depth;
        }
    }

    #bind(record, owner, method) {
        const call = method.call;
        if (method.wasm !== undefined || !call || method.error)
            return (...args) => this.#invoke(record, owner, method, args);
        // The owner layer stays stable even for detached event handlers.
        // Share its lazy lexical view between all methods of this owner.
        const layer = this.#layer(record, owner);
        return (...args) => {
            if (instrumentation.trace || this.#depth >= 128 || method.error || method.call !== call || method.wasm !== undefined)
                return this.#invoke(record, owner, method, args);
            const previousOwner = this.#activeOwner;
            try {
                ++this.#depth;
                this.#activeOwner = owner;
                return call(layer.context ?? this.#context(record, owner), ...args);
            } finally {
                this.#activeOwner = previousOwner;
                --this.#depth;
            }
        };
    }

    // Traps and the lexical lookup cache depend on the class, not the
    // instance. Keep the receiver on the handler, never in the shared cache.
    #traps(scopes, start, lexical, staticAccess, dynamicScope) {
        const registry = this;
        const cache = owner => {
            let members = scopes.get(owner);
            if (!members) { members = {entries: Object.create(null), size: 0}; scopes.set(owner, members); }
            return members;
        };
        const instanceCheck = name => value => registry.isType(value, name);
        const members = cache(lexical);
        let previousOwner = "", activeLexical = lexical, activeMembers = members;
        const find = dynamicScope ? key => {
            const owner = registry.#activeOwner;
            if (owner !== previousOwner) {
                previousOwner = owner;
                activeLexical = owner && registry.#lineage(start).includes(owner) ? owner : "";
                activeMembers = activeLexical ? cache(activeLexical) : members;
            }
            const cached = activeMembers.entries[key];
            return cached !== undefined ? cached : registry.#member(activeMembers, false, start, activeLexical, key);
        } : key => {
            const cached = members.entries[key];
            return cached !== undefined ? cached : registry.#member(members, staticAccess, start, lexical, key);
        };
        return {
            construct(_, args) { return registry.create(this.record.name, args); },
            getPrototypeOf(target) { return staticAccess ? Reflect.getPrototypeOf(target) : this.prototype; },
            has(target, key) {
                const {record, prototype} = this;
                return Reflect.has(target, key) || Boolean(find(key)) || owns(record.dynamic, key) ||
                    (record.host != null && key in record.host) || (!staticAccess && key in prototype);
            },
            get(_, key) {
                const {record, prototype} = this;
                if (key === Symbol.hasInstance && staticAccess) return instanceCheck(record.name);
                if (typeof key !== "string") return undefined;
                if (staticAccess && key === "prototype") return prototype;
                const entry = find(key);
                if (entry?.getter) return registry.#invoke(record, entry.getterOwner ?? entry.owner, entry.getter, emptyArguments);
                if (entry?.field) {
                    const value = record.layers[entry.layer]?.values?.[key];
                    return value == null ? record.host?.[key] ?? value : value;
                }
                if (entry?.method) {
                    const methods = record.members ??= new Map();
                    let method = methods.get(entry.method);
                    if (!method) {
                        method = registry.#bind(record, entry.owner, entry.method);
                        methods.set(entry.method, method);
                        if (!record.staticAccess) methodReceivers.set(method, new WeakRef(record.view));
                    }
                    return method;
                }
                if (owns(record.dynamic, key)) return record.dynamic[key];
                const value = record.host?.[key];
                if (value === undefined && !(record.host && key in record.host)) {
                    if (record.staticAccess && key === "length")
                        return Math.max(0, (registry.#definition(record.name).construct?.call?.length ?? 1) - 1);
                    if (!record.staticAccess && key in prototype) {
                        const inherited = Reflect.get(prototype, key, record.view);
                        return inherited === Object.prototype[key] && owns(objectMethods, key) ? objectMethods[key] : inherited;
                    }
                }
                if (record.sealed && !record.staticAccess && value === undefined &&
                    !(record.host && key in record.host) && key !== "then")
                    throw new ReferenceError("Propriété ActionScript introuvable : " + record.name + "." + key);
                return value;
            },
            set(_, key, value) {
                const {record} = this;
                if (record.staticAccess && key === "prototype") throw new TypeError("Prototype de classe en lecture seule.");
                const entry = find(key);
                if (entry?.setter) registry.#invoke(record, entry.setterOwner ?? entry.owner, entry.setter, [value]);
                else if (entry?.field) record.layers[entry.layer].values[key] = coerce(entry.field.type, value);
                else if (entry?.getter || entry?.method) throw new TypeError("Propriété ActionScript en lecture seule : " + String(key));
                else if (record.host) record.host[key] = value;
                else record.dynamic[key] = value;
                return true;
            },
        };
    }

    #proxy(record, start, lexical = "") {
        const registry = this;
        const scope = (record.staticAccess ? "s:" : "i:") + start;
        let group = this.#members.get(scope);
        if (!group) {
            group = {scopes: new Map(), handlers: new Map()};
            this.#members.set(scope, group);
        }
        // A super view starts at the same class as a direct instance but
        // does not inherit the currently executing method's private scope.
        const dynamicScope = !lexical && start === record.name && !record.staticAccess;
        const key = dynamicScope ? null : lexical;
        let traps = group.handlers.get(key);
        if (!traps) {
            traps = this.#traps(group.scopes, start, lexical, record.staticAccess, dynamicScope);
            group.handlers.set(key, traps);
        }
        const target = record.staticAccess ? function (value) {
            if (value == null || registry.isType(value, record.name)) return value;
            throw new TypeError("Conversion ActionScript invalide vers " + record.name);
        } : record.dynamic;
        const prototype = this.#prototype(record.name);
        if (record.staticAccess) Object.defineProperty(target, "prototype", {value: prototype, writable: false});
        const view = new Proxy(target, { record, prototype, construct: traps.construct,
            getPrototypeOf: traps.getPrototypeOf, has: traps.has, get: traps.get, set: traps.set });
        if (record.staticAccess && !lexical) {
            registerClass(view);
            Object.defineProperty(prototype, "constructor", {value: view, writable: true, configurable: true});
        }
        classNames.set(view, record);
        return view;
    }

    // Operations which depend only on this registry can be shared by every
    // activation. Keep lexical views, super calls and captured values per owner.
    #services;
    #makeServices() {
        const registry = this;
        return {
            numericLoop(index, mask) {
                if (instrumentation.trace || registry.#depth >= 128 || Number !== originalNumber ||
                    (mask && !nativeMathAvailable(mask))) return undefined;
                return registry.#hooks.wasm?.[index];
            },
            create: (name, ...args) => this.create(name, args),
            native: (name, ...args) => this.#hooks.native(name, ...args),
            nativeClass: name => this.#hooks.nativeClass(name),
            classPrototype,
            get memory() { return registry.#hooks.memory?.(); },
            int: toInt,
            uint: toUint,
            coerceObject: value => value == null ? null : value,
            nonNull: value => {
                if (value == null) throw new TypeError("Référence ActionScript nulle.");
                return value;
            },
            nativeSymbol: name => this.#hooks.nativeSymbol(name),
            vector: (type, length = 0, fixed = false) => typedVector(type, Number(length), Boolean(fixed)),
            vectorType: type => value => vectors.get(value) === type ? value : typedVector(type, value, false),
            vectorBase,
            applyType(base, item) {
                if (base !== vectorBase) throw new TypeError("Type paramétré ActionScript non pris en charge.");
                const element = item === toInt ? "int" : item === toUint ? "uint" :
                    item === null ? "*" : convertedClassName(item) ?? item?.name;
                if (!element) throw new TypeError("Type d’élément Vector invalide.");
                return function (value = 0, fixed = false) {
                    if (!new.target && vectors.get(value) === element) return value;
                    return typedVector(element, value, Boolean(fixed));
                };
            },
            vectorTest(value, type, cast) {
                const match = vectors.get(value) === type;
                return cast ? (match ? value : null) : match;
            },
            object: as3Object,
            pushWith: (scopes, value) => {
                if (value == null) throw new TypeError("Valeur de portée ActionScript nulle.");
                scopes.push(Object(value));
            },
            withGet: (object, key) => this.#hooks.xmlProperty?.(object, key) ?? object[key],
            checkFilter: value => {
                if (!this.isType(value, "XML") && !this.isType(value, "XMLList"))
                    throw new TypeError("Un filtre E4X exige un objet XML ou XMLList.");
                return value;
            },
            getIndex, setIndex, enumerable, enumerationNext,
            hasNext: (object, index) => enumerationNext({}, object, index >>> 0),
            escapeXml: (value, attribute) => {
                if (!attribute && (this.isType(value,"XML") || this.isType(value,"XMLList"))) return value.toXMLString();
                const raw = attribute ? String(value) : String(value).replace(/^[\t\n\r ]+|[\t\n\r ]+$/g, "");
                const s = raw.replaceAll("&", "&amp;").replaceAll("<", "&lt;");
                return attribute ? s.replaceAll('"', "&quot;").replaceAll("\t", "&#x9;")
                    .replaceAll("\n", "&#xA;").replaceAll("\r", "&#xD;") : s.replaceAll(">", "&gt;");
            },
            enumerationValue: (state, object, index, value) => value ? getIndex(object, state.keys[index - 1]) : state.keys[index - 1],
            deleteIndex: (object, key) => dictionaries.get(object)?.delete(key) ?? delete object[key],
            hasIndex: (key, object) => dictionaries.get(object)?.has(key) ?? (key in object),
            indexMethod: (object, key) => {
                const method = getIndex(object, key);
                return (...args) => Reflect.apply(method, object, args);
            },
            indexRef: (object, key) => ({
                get value() { return getIndex(object, key); },
                set value(value) { setIndex(object, key, value); },
            }),
            construct: (value, ...args) => value === as3Object ? as3Object(...args) : Reflect.construct(value, args),
            dynamicType: (value, type, cast) => {
                if (typeof type !== "function") throw new TypeError("Classe ActionScript invalide.");
                const matches = value != null && (type === as3Object || value instanceof type);
                return cast ? (matches ? value : null) : matches;
            },
            cast: (value, name) => {
                if (value == null || this.isType(value, name)) return value;
                throw new TypeError("Conversion ActionScript invalide vers " + name);
            },
            string: value => value == null ? null : String(value),
            isType: (value, name) => this.isType(value, name),
            asType: (value, name) => this.isType(value, name) ? value : null,
            event: (kind, ...args) => this.#hooks.event(kind, ...args),
            eventName: name => this.#hooks.eventName(name),
        };
    }

    // A class keeps the same base-first index throughout its descendants.
    // Keep slots, lexical context and the constructor guard together instead
    // of allocating two Maps and a Set for every instance. Native bindings
    // may call a method before initialize(), so layers are also created lazily.
    #layer(record, owner) {
        const index = record.staticAccess ? 0 : this.#lineage(owner).length - 1;
        return record.layers[index] ??= {values: null, context: null, constructed: false};
    }

    #context(record, owner) {
        const layer = this.#layer(record, owner);
        if (layer.context) return layer.context;
        const registry = this;
        const base = this.#definition(owner).base;
        const view = this.#proxy(record, record.name, owner);
        let superView, staticView;
        return layer.context = {
            __proto__: this.#services ??= this.#makeServices(),
            view, self: record.view,
            get superView() { return superView ??= registry.#proxy(record, base); },
            get staticView() {
                if (staticView) return staticView;
                const type = record.staticAccess ? record.name : owner;
                const target = registry.#static(type);
                const view = registry.#context(target, type).view;
                if (target.phase === "initialized") staticView = view;
                return view;
            },
            superInit: (...args) => this.#construct(record, base, args),
            type: name => {
                const target = this.#static(name);
                return name === owner ? this.#context(target, name).view : target.view;
            },
            xmlScope: this.#hooks.xmlScope,
            multiplyInt: Math.imul,
            withObject: (scopes, key, fallback) => {
                for (let index = scopes.length - 1; index >= 0; --index)
                    if (key in scopes[index]) return scopes[index];
                return fallback === record.view ? view : fallback;
            },
        };
    }

    #defaults(record, owners) {
        // Initialize all defaults before evaluating any slot expression.
        // Walk the shared derived-first lineage backwards without copying it.
        for (let i = owners.length - 1; i >= 0; --i) {
            const owner = owners[i], layer = this.#layer(record, owner);
            const def = this.#definition(owner);
            const slots = record.staticAccess ? def.staticSlots : def.slots;
            for (const key in slots) if (owns(slots, key))
                (layer.values ??= Object.create(null))[key] = defaultValue(slots[key].type);
        }
        for (let i = owners.length - 1; i >= 0; --i) {
            const owner = owners[i], values = record.layers[owners.length - 1 - i].values;
            if (!values) continue;
            const def = this.#definition(owner);
            const slots = record.staticAccess ? def.staticSlots : def.slots;
            for (const key in slots) if (owns(slots, key)) {
                const slot = slots[key];
                if (slot.value) values[key] = coerce(slot.type, slot.value(this.#context(record, owner)));
            }
        }
    }

    #static(name) {
        const existing = this.#types.get(name);
        if (existing) {
            if (existing.phase === "failed") throw existing.error;
            return existing;
        }
        const definition = this.#definition(name);
        const record = this.#record(name, null, true);
        record.view = this.#proxy(record, name);
        this.#types.set(name, record);
        this.#records.set(record.view, record);
        try {
            this.#lineage(name);
            if (owns(this.#definitions, definition.base)) this.#static(definition.base);
            this.#defaults(record, [name]);
            this.#invoke(record, name, definition.initialize, []);
            record.phase = "initialized";
            return record;
        } catch (error) {
            record.phase = "failed";
            record.error = error;
            throw error;
        }
    }
)JS" R"JS(
    #construct(record, name, args) {
        if (!owns(this.#definitions, name)) {
            if (!nativeBases.has(name)) throw new Error("API Flash héritée à porter : " + name);
            this.#hooks.initializeBase?.(name, record.host, args);
            return;
        }
        const layer = this.#layer(record, name);
        if (layer.constructed) throw new Error("Constructeur ActionScript répété : " + name);
        layer.constructed = true;
        const definition = this.#definition(name);
        if (definition.construct) this.#invoke(record, name, definition.construct, args);
        else this.#construct(record, definition.base, []);
    }

    attach(name, host = null) {
        const record = this.#record(name, host, false);
        record.view = this.#proxy(record, name);
        this.#records.set(record.view, record);
        return {
            view: record.view,
            initialize: (...args) => {
                if (record.phase !== "declared") return;
                record.phase = "initializing";
                this.#static(name);
                this.#defaults(record, this.#lineage(name));
                this.#construct(record, name, args);
                record.phase = "initialized";
                instrumentation.allocation?.(record.view, this.definition(name), name, record.layers.length * 8);
            },
        };
    }

    create(name, args = []) {
        const native = this.#hooks.host?.(this.#lineage(name), this.#definitions);
        const instance = this.attach(name, native);
        if (native) {
            native.bindView?.(instance.view);
            this.#hooks.bindNativeView?.(native, instance.view);
        }
        instance.initialize(...args);
        return instance.view;
    }

    has(name) { return owns(this.#definitions, name); }
    definitionNames() { return Object.keys(this.#definitions); }
    definition(name) { return this.#static(name).view; }

    describe(name, staticAccess) {
        const chain = this.#lineage(name);
        const traits = new Map(), interfaces = new Set();
        const prefix = staticAccess ? "static:" : "";
        for (const owner of staticAccess ? [name] : chain) {
            const definition = this.#definition(owner);
            for (const implemented of definition.interfaces) interfaces.add(implemented);
            const exposed = key => !definition.nonpublic?.includes(prefix + key);
            const metadata = key => definition.metadata?.[prefix + key];
            for (const [key, slot] of Object.entries(staticAccess ? definition.staticSlots : definition.slots))
                if (!slot.hidden && exposed(key) && !traits.has(key))
                    traits.set(key, {name: key, kind: slot.constant ? "constant" : "variable", type: slot.type, owner, metadata: metadata(key)});
            const members = staticAccess ? definition.statics : definition.methods;
            for (const [key, method] of Object.entries(members)) {
                if (method?.hidden || !exposed(key)) continue;
                const read = key.startsWith("get:"), write = key.startsWith("set:");
                if (read || write) {
                    const property = key.slice(4);
                    if (traits.has(property)) continue;
                    const opposite = (read ? "set:" : "get:") + property;
                    const dual = owns(members, opposite) && !members[opposite]?.hidden && exposed(opposite);
                    traits.set(property, {name: property, kind: "accessor", owner, access: dual ? "readwrite" : read ? "readonly" : "writeonly",
                        metadata: [...(metadata(key) ?? []), ...(dual ? metadata(opposite) ?? [] : [])]});
                } else if (!traits.has(key))
                    traits.set(key, {name: key, kind: "method", owner, metadata: metadata(key)});
            }
        }
        const base = this.#definition(chain.at(-1)).base;
        const bases = staticAccess ? ["Class", "Object"] : [...chain.slice(1), ...(base ? [base] : [])];
        return {name, bases, interfaces: [...interfaces], traits: [...traits.values()], sealed: this.#definition(name).sealed,
            staticAccess, factory: staticAccess ? this.describe(name, false) : null};
    }

    isType(value, name) {
        if (value == null) return false;
        const record = this.#records.get(value);
        if (record && !record.staticAccess) {
            let names = this.#ancestry.get(record.name);
            if (!names) {
                names = new Set();
                const pending = [record.name];
                while (pending.length) {
                    const current = pending.pop();
                    if (names.has(current)) continue;
                    names.add(current);
                    const shortName = current.slice(current.lastIndexOf(".") + 1);
                    if (!owns(this.#definitions, shortName)) names.add(shortName);
                    if (owns(this.#definitions, current)) {
                        const { base, interfaces } = this.#definition(current);
                        pending.push(base, ...interfaces);
                    }
                }
                this.#ancestry.set(record.name, names);
            }
            if (names.has(name)) return true;
        }
        switch (name) {
        case "Object": return true;
        case "Class": return classObjects.has(value);
        case "Function": return typeof value === "function" && !classObjects.has(value);
        case "Array": return Array.isArray(value) && !vectors.has(value);
        case "Vector": return vectors.has(value);
        case "int": return typeof value === "number" && value === (value | 0);
        case "uint": return typeof value === "number" && value === (value >>> 0);
        case "String": case "Number": case "Boolean": return typeof value === name.toLowerCase();
        case "Date": return value instanceof Date;
        case "RegExp": return value instanceof RegExp;
        case "Error": return value instanceof Error;
        case "TypeError": return value instanceof TypeError;
        case "RangeError": return value instanceof RangeError;
        case "ReferenceError": return value instanceof ReferenceError;
        }
        return this.#hooks.isType?.(value, name) ?? false;
    }
}
)JS";
}
