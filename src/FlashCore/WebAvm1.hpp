#pragma once
#include <string_view>

namespace flash::web
{
inline constexpr std::string_view avm1_runtime = R"JS(
const properties = ["_x", "_y", "_xscale", "_yscale", "_currentframe", "_totalframes", "_alpha", "_visible",
    "_width", "_height", "_rotation", "_target", "_framesloaded", "_name", "_droptarget", "_url", "_highquality",
    "_focusrect", "_soundbuftime", "_quality", "_xmouse", "_ymouse"];
const aliases = new Map(Object.entries({
    _x: "x", _y: "y", _rotation: "rotation", _width: "width", _height: "height", _visible: "visible",
    _name: "name", _xmouse: "mouseX", _ymouse: "mouseY",
    _xscale: "scaleX", _yscale: "scaleY", _alpha: "alpha"
}));
const percentages = new Set(["_xscale", "_yscale", "_alpha"]);
const protectedKeys = new Set(["__proto__", "constructor"]);
const has = (value, name) => value != null && Object.hasOwn(value, name);
const foldNames = clip => clip?.bundle.scene?.swfVersion <= 6;

function propertyKey(object, input, folded) {
    const key = String(input);
    if (!folded || object == null || Reflect.has(Object(object), key)) return key;
    const lower = key.toLowerCase();
    for (let cursor = Object(object); cursor; cursor = Object.getPrototypeOf(cursor)) {
        const match = Object.getOwnPropertyNames(cursor).find(name => name.toLowerCase() === lower);
        if (match !== undefined) return match;
    }
    return key;
}

// AVM1 has case-insensitive lookup before SWF 7. Keep the adapters local to
// this runtime rather than extending the browser's built-in prototypes.
const sortFlags = { CASEINSENSITIVE:1, DESCENDING:2, UNIQUESORT:4, RETURNINDEXEDARRAY:8, NUMERIC:16 };
const encodeForm = text => Array.from(new TextEncoder().encode(String(text)), byte =>
    (byte >= 48 && byte <= 57) || (byte >= 65 && byte <= 90) || (byte >= 97 && byte <= 122) ?
        String.fromCharCode(byte) : "%" + byte.toString(16).padStart(2, "0").toUpperCase()).join("");
function decodeForm(text) {
    return String(text).replace(/(?:%[0-9a-f]{2})+/gi, bytes =>
        new TextDecoder().decode(Uint8Array.from(bytes.split("%").slice(1), hex => parseInt(hex,16))));
}

function addHeaders(headers, name, value) {
    const pairs = Array.isArray(name) ? name : [name,value];
    for (let i=0; i+1<pairs.length; i+=2) {
        const key = String(pairs[i]), text = String(pairs[i+1]);
        if (/^[!#$%&'*+.^_`|~0-9A-Za-z-]+$/.test(key) && !/[\r\n\0]/.test(text))
            headers.push({name:key,value:text});
    }
}
function dataClasses(clip, hooks) {
    const transfers = new WeakMap();
    function state(object) {
        if (!transfers.has(object)) transfers.set(object, {headers:[], loaded:0, total:undefined});
        return transfers.get(object);
    }
    function transfer(receiver, url, target, verb) {
        if (!target || !url || !hooks.loadData) return false;
        const info = state(target);
        info.abort?.abort();
        const abort = info.abort = new AbortController();
        info.loaded = 0;
        info.total = undefined;
        target.loaded = false;
        const options = {url:String(url), method:verb, data:receiver?.toString(),
            contentType:receiver?.contentType, requestHeaders:receiver ? state(receiver).headers : []};
        const finish = text => {
            if (abort.signal.aborted || clip.detached) return;
            info.abort = null;
            if (text != null) info.loaded = info.total = new TextEncoder().encode(text).length;
            if (typeof target.onData === "function") target.onData(text);
        };
        hooks.loadData(clip, options, abort.signal).then(finish, () => finish(undefined)).catch(hooks.problem);
        return true;
    }
    class LoadVars {
        decode(value) {
            for (const [key, val] of new URLSearchParams(String(value))) {
                if (!protectedKeys.has(key)) this[key] = val;
            }
        }
        toString() {
            return Object.keys(this).reverse().filter(key => typeof this[key] !== "function" && key !== "loaded")
                .map(key => encodeForm(key) + "=" + encodeForm(this[key])).join("&");
        }
        onData(data) {
            if (data != null) this.decode(data);
            this.loaded = data != null;
            this.onLoad?.(this.loaded);
        }
    }
    const transfersAPI = {
        onLoad(success) { this.loaded = Boolean(success); },
        getBytesLoaded() { return state(this).loaded; },
        getBytesTotal() { return state(this).total; },
        addRequestHeader(name, value) {
            addHeaders(state(this).headers,name,value);
        },
        load(url) { return transfer(null, url, this, "GET"); },
        sendAndLoad(url, receiver, method = "POST") {
            return transfer(this, url, receiver, String(method).toUpperCase() === "GET" ? "GET" : "POST");
        },
        send(url, target = "_self", method = "POST") {
            if (!url || !hooks.sendData) return false;
            hooks.sendData(clip, {url:String(url), method:String(method).toUpperCase() === "GET" ? "GET" : "POST",
                data:this.toString(), contentType:this.contentType}, target);
            return true;
        }
    };
    function install(type, contentType) {
        for (const [key, value] of Object.entries({...transfersAPI, contentType}))
            Object.defineProperty(type.prototype,key,{value,configurable:true,writable:true});
    }
    install(LoadVars,"application/x-www-form-urlencoded");
    if (!hooks.XMLDocument) return {LoadVars};
    class XML extends hooks.XMLDocument {
        constructor(text) {
            super();
            this.docTypeDecl = this.xmlDecl = undefined;
            this.status = 0;
            if (text != null) this.parseXML(text);
        }
        parseXML(text) {
            try { super.parseXML(String(text)); this.status = 0; }
            catch { this.status = -6; }
        }
        onData(body) {
            if (body != null) this.parseXML(body);
            this.loaded = body != null;
            this.onLoad?.(this.loaded);
        }
    }
    install(XML,"text/xml");
    return {XML, XMLNode:hooks.XMLNode, LoadVars};
}

)JS" R"JS(// Store watch state outside the receiver so enumeration only sees the AS2 property.
const watches = new WeakMap();
function unwatch(name) {
    const table = watches.get(this), entry = table?.get(name);
    if (!entry) return false;
    table.delete(name);
    if (Object.getOwnPropertyDescriptor(this, name)?.set !== entry.set) return false;
    return Reflect.defineProperty(this, name, entry.descriptor);
}
function watch(name, handler, data) {
    if (protectedKeys.has(name) || typeof handler !== "function" || this == null ||
        (typeof this !== "object" && typeof this !== "function")) return false;
    unwatch.call(this, name);
    const descriptor = Object.getOwnPropertyDescriptor(this, name) ??
        {value:this[name], writable:true, enumerable:true, configurable:true};
    if (!descriptor.configurable || !(descriptor.writable || descriptor.set)) return false;
    const get = () => descriptor.get ? descriptor.get.call(this) : descriptor.value;
    let active = false;
    const set = value => {
        if (active) return;
        active = true;
        try {
            const next = handler.call(this, name, get(), value, data);
            if (descriptor.set) descriptor.set.call(this, next);
            else descriptor.value = next;
        } finally { active = false; }
    };
    if (!Reflect.defineProperty(this, name, {get, set, enumerable:descriptor.enumerable, configurable:true})) return false;
    if (!watches.has(this)) watches.set(this,new Map());
    watches.get(this).set(name,{set, descriptor});
    return true;
}
function legacyClass(base, statics, methods) {
    const type = function(...args) { return new.target ? Reflect.construct(base, args) : base(...args); };
    Object.defineProperty(type, Symbol.hasInstance, {value: value => value instanceof base});
    type.prototype = Object.create(base.prototype);
    for (const [name,value] of Object.entries(methods))
        Object.defineProperty(type.prototype,name,{value,configurable:true,writable:true});
    return Object.assign(type,statics);
}

)JS" R"JS(// AVM1 asks the host for a string result. Parse the data expressions used
// by the bridge and dispatch named calls through the same callback registry
// as ExternalInterface.call. Never evaluate script supplied by a movie.
function bridgeExpression(source, api) {
    if (typeof source !== "string" || source.length > 65536) return null;
    const token = /\s*(?:(0[xX][\da-fA-F]+|(?:\d+\.?\d*|\.\d+)(?:[eE][+-]?\d+)?)|("(?:[^"\\\r\n]|\\.)*"|'(?:[^'\\\r\n]|\\.)*')|([a-zA-Z_$][\w$]*)|([+\-*/%(){}\[\],.:;]))/y;
    let pos = 0, current, remaining = 4096;
    const invalid = () => { throw new SyntaxError("Invalid bridge expression"); };
    function next() {
        token.lastIndex = pos;
        current = token.exec(source);
        if (!current) {
            if (source.slice(pos).trim()) invalid();
            return;
        }
        pos = token.lastIndex;
        if (--remaining < 0) invalid();
    }
    function accept(value) {
        if (current?.[4] !== value) return false;
        next();
        return true;
    }
    function need(value) { if (!accept(value)) invalid(); }
    function string() {
        const input = current[2].slice(1,-1);
        next();
        return input.replace(/\\(u[\da-fA-F]{4}|x[\da-fA-F]{2}|.)/g,(_,s)=>{
            if (s.length > 1) return String.fromCharCode(parseInt(s.slice(1),16));
            return ({n:"\n",r:"\r",t:"\t",f:"\f",b:"\b",v:"\v","0":"\0"})[s] ?? s;
        });
    }
    function identifier() {
        const key = current?.[3];
        if (!key || protectedKeys.has(key) || key === "prototype") invalid();
        next();
        return key;
    }
    function list(end,depth) {
        const items = [];
        if (!accept(end)) {
            do { items.push(parse(depth+1)); } while (accept(","));
            need(end);
        }
        return items;
    }
    function atom(depth) {
        if (depth > 48 || !current) invalid();
        if (accept("(")) { const value=parse(depth+1); need(")"); return value; }
        if (accept("[")) return list("]",depth);
        if (accept("{")) {
            const object = {};
            if (!accept("}")) {
                do {
                    const key = current?.[2] ? string() : identifier();
                    if (protectedKeys.has(key) || key==="prototype") invalid();
                    need(":");
                    object[key] = parse(depth+1);
                } while (accept(","));
                need("}");
            }
            return object;
        }
        if (accept("-")) return -atom(depth+1);
        if (accept("+")) return +atom(depth+1);
        if (current[1]) { const value=Number(current[1]); next(); return value; }
        if (current[2]) return string();
        let name=identifier();
        if (name==="null") return null;
        if (name==="undefined") return undefined;
        if (name==="true" || name==="false") return name==="true";
        if (name==="window" && accept(".")) name=identifier();
        while (accept(".")) name+="."+identifier();
        need("(");
        const args=list(")",depth);
        if (name==="String") return args.length ? String(args[0]) : "";
        if (name==="Number") return args.length ? Number(args[0]) : 0;
        if (name==="Boolean") return Boolean(args[0]);
        if (name==="JSON.stringify") {
            const json = JSON.stringify(args[0]);
            if (json?.length > 65536) invalid();
            return json;
        }
        // A registered host callback must be a complete top-level expression.
        if (depth) invalid();
        accept(";");
        if (current) invalid();
        return api.call(name,...args);
    }
    function parse(depth, prec=0) {
        let left = atom(depth);
        for (;;) {
            const op = current?.[4];
            const weight = op==="+" || op==="-" ? 1 : op==="*" || op==="/" || op==="%" ? 2 : 0;
            if (weight <= prec) return left;
            next();
            const right=parse(depth+1,weight);
            left = op==="+" ? left+right : op==="-" ? left-right : op==="*" ? left*right : op==="/" ? left/right : left%right;
            if (typeof left==="string" && left.length > 65536) invalid();
        }
    }
    try {
        next();
        const value = parse(0);
        accept(";");
        return !current && typeof value==="string" ? value : null;
    } catch { return null; }
}

)JS" R"JS(function externalCodec(hooks, api, callbacks) {
    const entities = {"&":"amp", "<":"lt", ">":"gt", '"':"quot", "'":"apos"};
    const escapes = Object.fromEntries(Object.entries(entities).map(([k,v])=>[v,k]));
    const escape = value => String(value).replace(/[&<>"']/g, ch=>"&"+entities[ch]+";");
    const unescape = value => String(value).replace(/&(amp|lt|gt|quot|apos);/g, (_,key)=>escapes[key]);
    const quote = value => String(value).replace(/"/g,'\\"');
    const encode = (value, xml, seen = new Set()) => {
        if (value === undefined || typeof value === "function") return xml ? "<undefined/>" : "undefined";
        if (value === null) return xml ? "<null/>" : "null";
        if (typeof value === "boolean") return xml ? "<"+value+"/>" : String(value);
        if (typeof value === "number") return xml ? "<number>"+value+"</number>" : String(value);
        if (typeof value === "string")
            return xml ? "<string>"+escape(value)+"</string>" : '"'+quote(value)+'"';
        if (seen.has(value) || seen.size >= 128) throw new RangeError("ExternalInterface: cyclic or deeply nested data");
        seen.add(value);
        try {
            const array = Array.isArray(value);
            const properties = [];
            const append = key => {
                const child = encode(value[key],xml,seen);
                properties.push(xml ? '<property id="'+escape(key)+'">'+child+'</property>' : array ? child : key+":"+child);
            };
            if (array) {
                if (value.length > 1048576) throw new RangeError("ExternalInterface: array too large");
                for (let i=0; i<value.length; i++) append(i);
            } else {
                for (const key of Object.keys(value).reverse()) if (!protectedKeys.has(key)) append(key);
            }
            if (!xml) return (array ? "[" : "({")+properties.join(",")+(array ? "]" : "})");
            const tag = array ? "array" : "object";
            return "<"+tag+">"+properties.join("")+"</"+tag+">";
        } finally { seen.delete(value); }
    };
    const children = node => (node?.childNodes ?? []).filter(child => child.nodeType === 1);
    function properties(node, array, depth) {
        const result = array ? [] : {};
        for (const child of children(node)) {
            const key = child.attributes?.id;
            if (child.nodeName !== "property" || key == null || protectedKeys.has(key)) continue;
            if (array && (!/^(0|[1-9]\d*)$/.test(key) || Number(key)>=1048576)) continue;
            result[key] = decode(children(child)[0], depth+1);
        }
        return result;
    }
    function decode(node, depth = 0) {
        if (depth >= 128) throw new RangeError("ExternalInterface: data too deep");
        switch (node?.nodeName) {
        case "true": return true;
        case "false": return false;
        case "null": return null;
        case "number": return Number(node.firstChild?.nodeValue);
        case "string": return node.childNodes.map(n=>n.nodeValue ?? "").join("");
        case "array": return properties(node,true,depth);
        case "object": return properties(node,false,depth);
        case "arguments": return children(node).map(n=>decode(n,depth+1));
        }
    }
    const root = input => typeof input === "string" ? new hooks.XMLDocument(input).firstChild : input;
    return {
        _toXML: value=>encode(value,true), _toJS: value=>encode(value,false),
        _arrayToXML: value=>encode(value,true), _objectToXML: value=>encode(value,true),
        _arrayToJS: value=>encode(value,false), _objectToJS: value=>encode(value,false),
        _escapeXML:escape, _unescapeXML:unescape, _jsQuoteString:quote,
        _argumentsToXML: args=>"<arguments>"+Array.prototype.slice.call(args,1).map(v=>encode(v,true)).join("")+"</arguments>",
        _argumentsToAS: node=>children(node).map(n=>decode(n)),
        _toAS: node=>decode(node), _arrayToAS: node=>properties(node,true,0), _objectToAS: node=>properties(node,false,0),
        _addCallback: (name,receiver,fn)=>api.addCallback(name,receiver,fn),
        _evalJS: source=>bridgeExpression(source,api),
        _objectID: () => hooks.objectID?.() ?? null,
        _useSetReturnValueHack: () => false, // The browser bridge returns values directly.
        _callIn(request) {
            const node = root(request);
            if (node?.nodeName !== "invoke") return;
            const fn = callbacks.get(node.attributes?.name);
            if (!fn) return;
            const args = children(node).find(child=>child.nodeName==="arguments");
            const value = fn(...children(args).map(n=>decode(n)));
            return encode(value,node.attributes?.returntype !== "javascript");
        },
        _callOut(request) {
            const node = root(request);
            if (node?.nodeName !== "invoke") return;
            const args = children(node).find(child=>child.nodeName==="arguments");
            return encode(api.call(node.attributes?.name,...children(args).map(n=>decode(n))),true);
        }
    };
}

)JS" R"JS(// The AVM1 library addresses natives by a class number and a method slot.
// Resolve only registered Flash operations, never arbitrary browser functions.
function legacyNatives(scope, version, member) {
    const methods = (proto, names) => names.split(" ").map(key=>member(proto,key,false));
    const groups = new Map([
        [101,methods(scope.Object.prototype,"addProperty watch unwatch valueOf toString hasOwnProperty isPrototypeOf isPropertyEnumerable")],
        [200,methods(Math,"abs min max sin cos atan2 tan exp log sqrt round random floor ceil atan asin acos pow")],
        [251,[String,...methods(String.prototype,"valueOf toString toUpperCase toLowerCase charAt charCodeAt concat indexOf lastIndexOf slice substring split substr"),String.fromCharCode]],
        [252,[scope.Array,...methods(scope.Array.prototype,"push pop concat shift unshift slice join splice toString sort reverse sortOn")]]
    ]);
    const lookup = (group,index) => {
        const entries = groups.get(Number(group));
        const slot = Number(index);
        return entries && Number.isInteger(slot) && slot >= 0 && slot < entries.length ? entries[slot] : undefined;
    };
    function ASnative(group,index) {
        const fn = lookup(group,index);
        if (!fn) return;
        return function(...args) { return Reflect.apply(fn,this,args); };
    }
    function ASconstructor(group,index) {
        const fn = lookup(group,index);
        if (!fn) return;
        return function(...args) {
            if (new.target && (fn === String || fn === scope.Array)) return Reflect.construct(fn,args);
            return Reflect.apply(fn,this,args);
        };
    }
    function install(accessor, target, group, list, index = 0) {
        if (!target || typeof target !== "object" && typeof target !== "function") return;
        index |= 0;
        for (const token of String(list).split(",")) {
            const fn = ASnative(group,index++);
            const setter = accessor ? ASnative(group,index++) : undefined;
            const key = token.replace(/^\d+/,"");
            if (!fn || !key || protectedKeys.has(key) || key === "prototype" ||
                Number(token.slice(0,token.length-key.length)) > version) continue;
            const descriptor = accessor ? {get:fn,set:setter} : {value:fn,writable:true};
            Reflect.defineProperty(target,key,{...descriptor,configurable:true,enumerable:false});
        }
    }
    return {ASnative,ASconstructor,ASSetNative:install.bind(null,false),ASSetNativeAccessor:install.bind(null,true)};
}

)JS" R"JS(function broadcast(target) {
    if (!target || (typeof target !== "object" && typeof target !== "function")) return;
    Object.defineProperties(target, {
        _listeners:{value:[], writable:true, configurable:true},
        addListener:{value:function(listener) {
            if (listener == null) return false;
            this.removeListener(listener);
            this._listeners.push(listener);
            return true;
        }, configurable:true, writable:true},
        removeListener:{value:function(listener) {
            const index = this._listeners.indexOf(listener);
            if (index < 0) return false;
            this._listeners.splice(index, 1);
            return true;
        }, configurable:true, writable:true},
        broadcastMessage:{value:function(name, ...args) {
            for (const listener of this._listeners.slice()) {
                const fn = listener?.[name];
                if (typeof fn === "function") fn.apply(listener,args);
            }
            if (this._listeners.length) return true;
        }, configurable:true, writable:true},
    });
    return target;
}
const drawMethods = new Set(["moveTo", "lineTo", "curveTo", "lineStyle", "beginFill", "endFill",
    "clear", "beginGradientFill", "beginBitmapFill", "lineGradientStyle"]);
const textFields = new Set(("text htmlText selectable autoSize background backgroundColor border borderColor " +
    "embedFonts maxChars multiline restrict styleSheet textColor type wordWrap antiAliasType gridFitType sharpness " +
    "thickness condenseWhite mouseWheelEnabled").split(" "));
const textAliases = {password:"displayAsPassword", scroll:"scrollV", hscroll:"scrollH",
    maxscroll:"maxScrollV", maxhscroll:"maxScrollH", bottomScroll:"bottomScrollV"};
const pointerHandlers = {onPress:"mouseDown",onRelease:"click",onRollOver:"rollOver",onRollOut:"rollOut",
    onDragOver:"dragOver",onDragOut:"dragOut",onReleaseOutside:"releaseOutside"};
function draw(view, name, args) {
    // AVM1 paints use alpha percentages, Graphics takes a fraction.
    if (name === "beginFill" && args[1] != null) args[1] = Number(args[1]) / 100;
    if (name === "lineStyle" && args[2] != null) args[2] = Number(args[2]) / 100;
    if (name === "beginGradientFill" || name === "lineGradientStyle") {
        if (Array.isArray(args[2])) args[2] = args[2].map(n => n / 100);
        const box = args[4];
        if (box?.matrixType === "box") {
            const angle = Number(box.r) || 0, c = Math.cos(angle), s = Math.sin(angle);
            args[4] = {a:c*box.w/1638.4,b:s*box.w/1638.4,c:-s*box.h/1638.4,d:c*box.h/1638.4,
                tx:Number(box.x) + box.w/2,ty:Number(box.y) + box.h/2};
        }
    }
    return view.graphics[name](...args);
}

)JS" R"JS(// AS2 native flags are mutable with ASSetPropFlags, even DontDelete.
// Keeping DontDelete outside the JS descriptor lets a movie clear it again.
const retained = new WeakMap();
function retain(owner,key,value) {
    let keys = retained.get(owner);
    if (!value) { keys?.delete(key); return; }
    if (!keys) retained.set(owner,keys=new Set());
    keys.add(key);
}
function legacyMethod(method) {
    const lower = method?.toLowerCase;
    if (typeof lower !== "function") return 0;
    const value = lower.call(method);
    return value === "get" ? 1 : value === "post" ? 2 : 0;
}

// A page may override a private extension only for its top-level movie.
// No movie-controlled name is ever resolved against the global object.
function installHostServices(scope, root, hooks, objects) {
    const browser = hooks.browser?.()?.methods(objects,hooks.bitmap);
    function bind(owner, path, methods, flags, scripted = "") {
        if (!owner) return;
        for (const [name,implementation] of Object.entries(methods)) {
            const key = path + "." + name;
            const invoke = function(...args) {
                if (root.parent || root.detached || hooks.isMain?.(root) === false) {
                    if (implementation === legacyMethod) return legacyMethod(...args);
                    return;
                }
                const services = globalThis.flashStudioAvm1Services;
                const fn = services && Object.getOwnPropertyDescriptor(services,key)?.value;
                if (typeof fn === "function") return Reflect.apply(fn,this,args);
                const fallback = implementation ?? browser?.[key];
                if (fallback) return Reflect.apply(fallback,this,args);
            };
            if (name !== scripted) invoke.prototype = undefined;
            Object.defineProperty(invoke,"length",{value:undefined});
            Object.defineProperty(owner,name,{value:invoke,writable:!(flags&4),enumerable:!(flags&1),configurable:true});
            if (flags&2) retain(owner,name,true);
        }
    }
    function AssetCache() {}
    function RemoteLSOUsage() {}
    Object.defineProperties(scope,{
        AssetCache:{value:AssetCache,writable:true,configurable:true},
        RemoteLSOUsage:{value:RemoteLSOUsage,writable:true,configurable:true}
    });
    bind(AssetCache,"AssetCache",{getDiskUsage:null,purge:null},1);
    bind(RemoteLSOUsage,"RemoteLSOUsage",{getURLPageSupport:null},1,"getURLPageSupport");
    bind(scope.System?.security,"System.security",{chooseLocalSwfPath:null,escapeDomain:null},0);
    bind(scope.MovieClip.prototype,"MovieClip",{beginMeshFill:null,meth:legacyMethod},3,"meth");
    bind(scope.flash.net?.FileReference?.prototype,"flash.net.FileReference",{convertToPPT:null,deleteConvertedPPT:null},3);
    // Keep the stage's shared listener list, but bind services to this movie.
    scope.Mouse = Object.create(Object.getPrototypeOf(scope.Mouse),Object.getOwnPropertyDescriptors(scope.Mouse));
    bind(scope.Mouse,"Mouse",{setTrailer:null,setTrailerMode:null,setTrailerPosition:null},7);
}

)JS" R"JS(export function createLegacyRuntime(hooks) {
    const regularDraw = new Map(Array.from(drawMethods, name => [name,name]));
    const foldedDraw = new Map(Array.from(drawMethods, name => [name.toLowerCase(),name]));
    const foldedFields = new Map([...textFields].map(name => [name.toLowerCase(),name]));
    for (const [name,native] of Object.entries(textAliases)) foldedFields.set(name.toLowerCase(),native);
    const events = new Map(Object.entries(pointerHandlers));
    const foldedEvents = new Map([...events].map(([key,event]) => [key.toLowerCase(),event]));
    const wrappers = new WeakMap(), objects = new WeakMap(), globals = new WeakMap();
    const classes = new WeakMap(), initialized = new WeakSet(), bases = new WeakMap(), interfaces = new WeakMap();
    const activeFrames = new Set(), frameQueue = [];
    const clipTimers = new WeakMap(), timers = new Map();
    const keys = new Set(), keyListeners = new Set();
    let lastKey = 0, lastAscii = 0, callDepth = 0;
    const toggles = new Map();
    const Mouse = broadcast({hide: () => hooks.cursor?.(false), show: () => hooks.cursor?.(true)});
    const Key = { isDown: value => keys.has(Number(value)), getCode: () => lastKey,
        addListener(value) { if (value == null) return false; keyListeners.add(value); return true; }, removeListener: value => keyListeners.delete(value),
        LEFT: 37, UP: 38, RIGHT: 39, DOWN: 40, SPACE: 32, ENTER: 13,
        isAccessible: () => typeof window !== "undefined" && window.document?.hasFocus() === true,
        getAscii: () => lastAscii, isToggled: value => Boolean(toggles.get(Number(value))),
        SHIFT: 16, CONTROL: 17, ESCAPE: 27, TAB: 9, BACKSPACE: 8, DELETEKEY: 46,
        ALT:18, CAPSLOCK:20, PGUP:33, PGDN:34, END:35, HOME:36, INSERT:45 };
    Key.broadcastMessage = function(name, ...args) {
        for (const listener of [...keyListeners]) member(listener, name, true)?.apply(listener,args);
    };
    Object.defineProperty(Key, "_listeners", { get: () => [...keyListeners] });
    const getRoot = clip => {
        while (clip?.parent && clip.parent.bundle === clip.bundle) clip = clip.parent;
        return clip;
    };
    // Keep callbacks on the loaded movie instance, even when two loaders share one bundle.
    const bridges = new WeakMap();
    function bridgeFor(clip) {
        const root = getRoot(clip);
        let bridge = bridges.get(root);
        if (bridge) return bridge;
        const fromChild = new Map(), fromParent = new Map();
        const register = (map, name, fn) => {
            if (fn == null) return map.delete(String(name));
            if (typeof fn !== "function") return false;
            map.set(String(name), fn);
            return true;
        };
        const invoke = (map, name, args) => {
            const fn = map.get(String(name));
            return fn ? fn(...args) : null;
        };
        bridge = {
            host: {
                addCallback(name, fn) { register(fromParent, name, fn); },
                call(name, ...args) { return invoke(fromChild, name, args); },
            },
            flash: {external: {ExternalInterface: Object.assign(function ExternalInterface() {}, {
                available: true,
                addCallback(name, receiver, fn) {
                    if (typeof fn !== "function") return false;
                    const callback = fn.bind(receiver);
                    const registered = register(fromChild, name, callback);
                    if (registered && !root.parent) hooks.expose?.(name,callback);
                    return registered;
                },
                call(name, ...args) {
                    if (fromParent.has(String(name))) return invoke(fromParent, name, args);
                    return root.parent || !hooks.external ? null : hooks.external(name, ...args);
                },
            })}},
        };
        const external = bridge.flash.external.ExternalInterface;
        Object.assign(external,externalCodec(hooks,external,fromChild));
        external._initJS = () => {
            if (root.parent) return;
            hooks.expose?.("CallFunction", external._callIn);
            for (const [name,fn] of fromChild) hooks.expose?.(name,fn);
        };
        bridges.set(root, bridge);
        return bridge;
    }
    function globalScope(clip) {
        let scope = globals.get(clip.bundle);
        if (scope) return scope;
        const bindings = new Map();
        const normalize = name => foldNames(clip) ? String(name).toLowerCase() : String(name);
        const LegacyObject = function(value) { return value == null ? Object.create(LegacyObject.prototype) : Object(value); };
        const LegacyArray = function(...args) { return new Array(...args); };
        LegacyArray.prototype = Object.create(Array.prototype);
        if (hooks.array) for (const name of ["sort","sortOn"])
            Object.defineProperty(LegacyArray.prototype,name,{value:hooks.array[name],writable:true,configurable:true});
        Object.assign(LegacyArray,sortFlags);
        Object.defineProperty(LegacyArray,Symbol.hasInstance,{value:Array.isArray});
)JS" R"JS(        const platform = hooks.platform?.(clip, broadcast, view => wrappers.get(view), value => objects.get(value)?.view) ?? {};
        const LegacyDate = legacyClass(Date, {parse:Date.parse,UTC:Date.UTC}, {
            getUTCYear() { return this.getUTCFullYear()-1900; }
        });
        if (platform.flash?.geom) platform.flash.geom.Transform = function Transform(target) {
            return objects.get(target)?.view.transform;
        };
        if (platform.System?.IME) broadcast(platform.System.IME);
        const Stage = broadcast({});
        const stage = hooks.stage;
        if (stage) {
            const version = clip.bundle.scene?.swfVersion ?? 8;
            const properties = {width:"stageWidth",height:"stageHeight",align:"align",
                scaleMode:"scaleMode",showMenu:"showDefaultContextMenu",displayState:"displayState"};
            if (version >= 9) Object.assign(properties,{fullScreenWidth:"fullScreenWidth",
                fullScreenHeight:"fullScreenHeight",fullScreenSourceRect:"fullScreenSourceRect"});
            if (version >= 10) properties.wmodeGPU = "wmodeGPU";
            for (const [field,key] of Object.entries(properties)) {
                Object.defineProperty(Stage,field,{get:()=>stage[key],set:value=>{ Reflect.set(stage,key,value); }});
            }
        }
        const Selection = broadcast({
            getFocus:() => stage?.focus ? hooks.focusPath?.(stage.focus) ?? null : null,
            setFocus(value) {
                if (!stage) return false;
                const view = value == null ? null : objects.get(resolve(clip, value))?.view;
                if (view === undefined) return false;
                stage.focus = view;
                return stage.focus === view;
            },
            setSelection: (a,b) => stage?.focus?.setSelection?.(a,b),
            getBeginIndex: () => stage?.focus?.selectionBeginIndex ?? -1,
            getEndIndex: () => stage?.focus?.selectionEndIndex ?? -1,
            getCaretIndex: () => stage?.focus?.caretIndex ?? -1,
        });
        function AsBroadcaster() {}
        Object.assign(AsBroadcaster,{initialize(target) { broadcast(target); }});
        for (const name of ["addListener","removeListener","broadcastMessage"])
            AsBroadcaster[name] = Stage[name];

        class MovieClipLoader {
            constructor() {
                broadcast(this);
                this.addListener(this);
            }
            loadClip(url, target) {
                if (!url || target == null || typeof target === "number" && target !== 0) return false;
                const view = target === 0 ? wrap(getRoot(clip)) : resolve(clip,target);
                const receiver = objects.get(view)?.clip;
                if (!receiver || !hooks.loadClip) return false;
                return hooks.loadClip(clip,receiver,url,(name,...args)=>this.broadcastMessage(name,view,...args));
            }
            unloadClip(target) {
                const receiver = target === 0 ? getRoot(clip) : toClip(clip,target);
                if (!receiver || !hooks.unload) return false;
                return hooks.unload(receiver);
            }
            getProgress(target) {
                const receiver = target === 0 ? getRoot(clip) : toClip(clip,target);
                return receiver && hooks.progress?.(receiver);
            }
        }
        function Button() {}
        Button.prototype.enabled = Button.prototype.useHandCursor = true;
        Button.prototype.getDepth = function() {
            const item = objects.get(this);
            if (item) for (const [depth,layer] of hooks.owner(item.view)?.layers ?? [])
                if (layer.view === item.view) return depth;
        };
        Object.defineProperty(Button,Symbol.hasInstance,{value:value => !!hooks.button?.(objects.get(value)?.view)});
        const LegacyFunction = function() { return function() {}; };
        LegacyFunction.prototype = Object.create(Function.prototype);
        Object.defineProperty(LegacyFunction,Symbol.hasInstance,{value:value => typeof value === "function"});
        const flash = Object.assign(bridgeFor(clip).flash, platform.flash);
        const api = {
            Math, Key, Mouse, Stage, AsBroadcaster, Selection, MovieClipLoader, Button, Object:LegacyObject, Array:LegacyArray, Number, String, Boolean, Date:LegacyDate,
            Function:LegacyFunction, parseInt, parseFloat, isNaN, isFinite, escape:encodeForm, unescape:decodeForm,
            addRequestHeader(name,value) { addHeaders(hooks.headers(clip),name,value); },
            clearRequestHeaders() { hooks.headers(clip).length = 0; },
            trace:value => console.log(value), updateAfterEvent:() => hooks.update?.(),
            ...dataClasses(clip, hooks), ...platform, flash
        };
        LegacyObject.registerClass = (name, type) => {
            if (type == null) return bindings.delete(normalize(name));
            if (typeof type !== "function") return false;
            bindings.set(normalize(name), type);
            return true;
        };
        classes.set(clip.bundle, bindings);
        scope = Object.assign(Object.create(null), {
            ...api,
            NaN, Infinity, MovieClip: function MovieClip() {},
            Sound: function(target) { return hooks.sound(clip, objects.get(target)?.clip); },
            Color: function(target) { return hooks.color(objects.get(target)?.view); }
        });
        // Install once per movie. Repeating the setup must preserve changes
        // made by scripts to Error.prototype, including deleted properties.
        let errorInstalled = false;
        function AsSetupError() {
            if (errorInstalled) return;
            errorInstalled = true;
            function LegacyError(message) {
                if (message !== undefined && this != null && !objects.has(this)) Reflect.set(Object(this),"message",message);
            }
            Object.assign(LegacyError.prototype,{
                name:"Error", message:"Error", toString() { return this.message; }
            });
            Object.defineProperty(scope,"Error",{value:LegacyError,configurable:true,writable:true});
        }
        AsSetupError();
        installHostServices(scope,getRoot(clip),hooks,objects);
        // Predeclared, non-enumerable slots in the AVM1 global object. Both
        // remain writable and deletable, unlike the MovieClip accessor.
        Object.defineProperties(scope,{
            AsSetupError:{value:AsSetupError,writable:true,configurable:true},
            o:{value:null,writable:true,configurable:true},
            showRedrawRegions:{value:undefined,writable:true,configurable:true}
        });
        Object.defineProperty(scope.MovieClip.prototype,"forceSmoothing",{
            set(value) {
                const owner = objects.get(this)?.clip;
                const image = owner && hooks.loadedBitmap?.(owner);
                if (image) image.smoothing = Boolean(value);
            }
        });
        Object.assign(scope,legacyNatives(scope,clip.bundle.scene?.swfVersion ?? 8,member));
        scope.ASSetPropFlags = (object, properties, set = 0, clear = 0) => {
            if (object == null || Object(object) !== object) return;
            const keys = properties == null ? Object.getOwnPropertyNames(object) : String(properties).split(",");
            for (const name of keys) {
                const key = propertyKey(object, name, foldNames(clip));
                const descriptor = Object.getOwnPropertyDescriptor(object, key);
                if (!descriptor?.configurable || protectedKeys.has(key)) continue;
                if ((Number(set) | Number(clear)) & 1) descriptor.enumerable = !(Number(set) & 1);
                if ((Number(set) | Number(clear)) & 4 && "writable" in descriptor) descriptor.writable = !(Number(set) & 4);
                if ((Number(set) | Number(clear)) & 2) retain(object,key,Boolean(Number(set) & 2));
                Object.defineProperty(object, key, descriptor);
            }
        };
        scope.setInterval = function(...args) { return schedule(objects.get(this)?.clip ?? clip, true, args); };
        scope.setTimeout = function(...args) { return schedule(objects.get(this)?.clip ?? clip, false, args); };
        scope.clearInterval = scope.clearTimeout = cancel;
        globals.set(clip.bundle, scope);
        return scope;
    }
    function cancel(id) {
        const owner = timers.get(id);
        if (!owner) return;
        clearTimeout(id);
        timers.delete(id);
        clipTimers.get(owner)?.delete(id);
    }
    function schedule(owner, repeat, args) {
        const [first, second, third] = args;
        const direct = typeof first === "function";
        const target = direct ? wrap(owner) : first;
        const clip = objects.get(target)?.clip ?? owner;
        if (!direct && (target == null || typeof second !== "string")) return 0;
        const extra = args.slice(direct ? 2 : 3);
        const delay = Math.max(10, Math.min(2147483647, Number(direct ? second : third) || 0));
        const callback = () => {
            if (!repeat || clip.detached) cancel(id);
            if (clip.detached) return;
            const fn = direct ? first : member(target, second, foldNames(clip));
            if (typeof fn === "function") {
                try { fn.apply(target, extra); }
                catch (error) { hooks.problem?.(error); }
            }
        };
        const id = (repeat ? setInterval : setTimeout)(callback, delay);
        let owned = clipTimers.get(clip);
        if (!owned) clipTimers.set(clip, owned = new Set());
        owned.add(id);
        timers.set(id, clip);
        return id;
    }
)JS" R"JS(    function wrap(clip, view = clip?.view) {
        if (!view) return undefined;
        if (wrappers.has(view)) return wrappers.get(view);
        const values = clip?.variables ?? Object.create(null);
        const owner = clip ?? hooks.owner(view);
        const folded = foldNames(owner);
        const normalize = key => folded ? key.toLowerCase() : key;
        const frameKey = normalize("onEnterFrame");
        const methods = new Map();
        const field = !clip && hooks.isField?.(view);
        const drawing = folded ? foldedDraw : regularDraw;
        const textName = key => folded ? foldedFields.get(key) : textFields.has(key) ? key : has(textAliases,key) ? textAliases[key] : undefined;
        const listen = (key, value) => {
            const type = (folded ? foldedEvents : events).get(key);
            if (!type || !view.addEventListener) return;
            const old = methods.get(type);
            if (old) {
                view.removeEventListener(type,old);
                methods.delete(type);
            }
            if (typeof value !== "function") return;
            const callback = () => {
                if (!owner?.detached && values.enabled !== false) value.call(result);
            };
            methods.set(type, callback);
            view.addEventListener(type,callback);
        };
        if (field) broadcast(values);
        const result = new Proxy(values, {
            get(_, key) {
                if (key === Symbol.toPrimitive) return () => targetPath(result);
                if (typeof key !== "string") return undefined;
                key = normalize(key);
                if (protectedKeys.has(key)) return undefined;
                if (key === "_root" || key === "_level0") return wrap(getRoot(clip ?? hooks.owner(view)));
                if (key === "_parent") return wrap(clip?.parent ?? hooks.owner(view));
                if (key === "_target") return targetPath(result);
                if (key === "_lockroot" && clip) return Boolean(clip.lockRoot);
                if (key === "_url") return clip?.bundle.source.href ?? hooks.owner(view)?.bundle.source.href;
                if (key === "_currentframe") return clip?.id === -1 ? 0 : clip?.frame;
                if (key === "_totalframes" || key === "_framesloaded") return clip?.id === -1 ? 0 : clip?.data.frames.length;
                if (key === "_quality") return String(view.stage?.quality ?? "high").toUpperCase();
                if (key === "_highquality") return view.stage?.quality === "low" ? 0 : 1;
                if (aliases.has(key)) {
                    if (clip?.drawing && (key === "_width" || key === "_height"))
                        return hooks.drawingSize(clip, key === "_width" ? "width" : "height");
                    const field = aliases.get(key);
                    return percentages.has(key) ? (view[field] ?? 1) * 100 : view[field];
                }
                if (field && textName(key)) return view[textName(key)];
                if (key === "menu") return view.contextMenu;
                if (key === "blendMode") return view.blendMode ?? "normal";
                if (key === "scrollRect" || key === "opaqueBackground" || key === "scale9Grid") return view[key] ?? undefined;
                if (key === "tabIndex" && view.tabIndex < 0) return undefined;
                const ownKey = propertyKey(values, key, folded);
                if (Reflect.has(values, ownKey)) return Reflect.get(values, ownKey, result);
                if (clip) {
                    const layer = clip.namedLayer(key);
                    if (layer) return wrap(layer.child, layer.view);
                    const prototype = globalScope(clip).MovieClip?.prototype;
                    if (prototype && has(prototype, propertyKey(prototype, key, folded))) return member(prototype, key, folded);
                }
                if (methods.has(key)) return methods.get(key);
                let method;
                if (key === normalize("getBytesLoaded") || key === normalize("getBytesTotal")) method = () => hooks.size(clip);
                else if (key === normalize("hitTest")) method = (first, y, shape) =>
                    hooks.hitTest(view, objects.get(first)?.view, first, y, shape);
                else if (key === normalize("duplicateMovieClip")) method = (name, depth) => hooks.clone(clip, name, depth);
                else if (key === normalize("removeMovieClip")) method = () => hooks.remove(clip);
                else if (key === normalize("attachMovie")) method = (symbol, name, depth, init) => hooks.attach?.(clip, symbol, name, depth, init);
                else if (key === normalize("createEmptyMovieClip")) method = (name, depth) => hooks.attach?.(clip, null, name, depth);
                else if (key === normalize("startDrag")) method = (lock, ...bounds) => hooks.drag?.(clip, lock, bounds);
                else if (key === normalize("stopDrag")) method = () => hooks.drag?.();
                else if (clip && drawing.has(key)) method = (...args) => draw(view, drawing.get(key), args);
                else if (clip && key === normalize("createTextField")) method = (...args) => hooks.createField(clip, ...args);
                else if (clip && key === normalize("attachAudio")) method = source => hooks.attachAudio(clip,source);
                else if (clip && key === normalize("attachVideo")) method = source => hooks.attachVideo(clip,source);
                else if (clip && key === normalize("attachBitmap")) method = (...args) => hooks.attachBitmap?.(clip,...args);
                else if (clip && key === normalize("getTextSnapshot")) method = () => view.textSnapshot;
                else if (clip && key === normalize("getRect")) method = target => hooks.bounds(view, objects.get(resolve(owner,target))?.view);
                else if (clip && key === normalize("setMask")) method = mask => { view.mask = objects.get(mask)?.view ?? null; };
                else if (clip && (key === normalize("getURL") || key === normalize("loadVariables") || key === normalize("loadMovie"))) {
                    const kind = key === normalize("getURL") ? 0 : key === normalize("loadVariables") ? 1 : 2;
                    method = (url, targetOrVerb, verb) => {
                        const convert = member(result,"meth",folded);
                        const code = typeof convert === "function" ? convert.call(result,kind ? targetOrVerb : verb) : 0;
                        if (!kind && !code) return hooks.navigate(clip,url,targetOrVerb);
                        hooks.request(clip, clip, url, kind ? targetPath(result) : targetOrVerb, kind | ((code & 3) << 6));
                    };
                }
                else if (clip && key === normalize("unloadMovie")) method = () => hooks.unload?.(clip);
                else if (field && key === normalize("removeTextField")) method = () => hooks.removeField(owner,view);
                else if (field && key === normalize("getNewTextFormat")) method = () => view.defaultTextFormat;
                else if (field && key === normalize("setNewTextFormat")) method = format => { view.defaultTextFormat = format; };
                else if (field && key === normalize("setTextFormat")) method = (...args) => {
                    const format = args.pop();
                    if (args.length === 1) args.push(Number(args[0])+1);
                    view.setTextFormat(format,...args);
                };
                else if (field && key === normalize("replaceSel")) method = value => view.replaceSelectedText(String(value));
                else if (field && key === normalize("getDepth")) method = () => {
                    for (const [depth,layer] of owner.layers) if (layer.view === view) return depth;
                };
                else if (key === normalize("getSWFVersion")) method = () => owner.bundle.scene.swfVersion;
                else if (key === normalize("getNextHighestDepth")) method = () => {
                    let next = 0;
                    for (const [depth, layer] of clip.layers) if (layer.dynamic && depth >= next) next = depth + 1;
                    return next;
                };
                else if (key === normalize("getInstanceAtDepth")) method = depth => {
                    const layer = clip.layers.get(Number(depth));
                    return layer && wrap(layer.child, layer.view);
                };
                else if (key === normalize("getDepth")) method = clip ? () => clip.parentLayer?.row[0] ?? 0 :
                    globalScope(owner).Button.prototype.getDepth.bind(result);
                else if (key === normalize("swapDepths")) method = value => hooks.swapDepths?.(clip,
                    objects.get(value)?.clip ?? value);
                else if (key === normalize("getBounds")) method = target => hooks.bounds?.(view, objects.get(resolve(owner, target))?.view);
                else if (key === normalize("localToGlobal") || key === normalize("globalToLocal")) {
                    const name = key === normalize("localToGlobal") ? "localToGlobal" : "globalToLocal";
                    method = point => {
                        if (!point) return;
                        const x = propertyKey(point, "x", folded), y = propertyKey(point, "y", folded);
                        const transformed = view[name]({ x: Number(point[x]), y: Number(point[y]) });
                        point[x] = transformed.x;
                        point[y] = transformed.y;
                    };
                }
                else if (key === normalize("gotoAndPlay") || key === normalize("gotoAndStop"))
                    method = frame => go(clip, frame, key === normalize("gotoAndPlay"));
                else {
                    const native = view[propertyKey(view, key, folded)];
                    if (typeof native !== "function") return native;
                    method = native.bind(view);
                }
                methods.set(key, method);
                return method;
            },
            set(_, key, value) {
                if (typeof key !== "string") return true;
                key = normalize(key);
                if (protectedKeys.has(key)) return true;
                if (key === "_lockroot" && clip) clip.lockRoot = Boolean(value);
                else if (clip && key === normalize("forceSmoothing")) {
                    Reflect.set(globalScope(clip).MovieClip.prototype,"forceSmoothing",value,result);
                } else if (key === "_quality" || key === "_highquality") {
                    if (view.stage) view.stage.quality = key === "_quality" ? value : value ? "high" : "low";
                } else if (aliases.has(key)) {
                    view[aliases.get(key)] = percentages.has(key) ? Number(value) / 100 : value;
                } else if (field && textName(key)) view[textName(key)] = value;
                else if (key === "text" && view.text !== undefined) view.text = value;
                else if (key === "menu") view.contextMenu = value;
                else if (["filters","scrollRect","scale9Grid","opaqueBackground","blendMode","cacheAsBitmap","tabIndex","enabled","useHandCursor"].includes(key)) view[key] = value;
                else {
                    if (!Reflect.set(values, propertyKey(values, key, folded), value, result)) return true;
                    if (clip) {
                        listen(key,value);
                        if (key === frameKey) {
                            if (typeof value === "function" && clip.started && !clip.detached) activeFrames.add(clip);
                            else activeFrames.delete(clip);
                        }
                        hooks.writeVariable(clip, key, value);
                    }
                }
                return true;
            },
            deleteProperty(_, key) {
                if (typeof key !== "string") return true;
                key = normalize(key);
                listen(key,null);
                if (key === frameKey && clip) activeFrames.delete(clip);
                return Reflect.deleteProperty(values,key);
            },
        });
        wrappers.set(view, result);
        objects.set(result, { clip, view });
        return result;
    }
)JS" R"JS(    function targetPath(object) {
        const parts = [];
        let item = objects.get(object);
        for (let depth = 0; item?.view && depth < 64; depth++) {
            if (item.view.name) parts.push(item.view.name);
            item = objects.get(wrap(item.clip?.parent ?? hooks.owner(item.view)));
        }
        return "/" + parts.reverse().join("/");
    }
    function resolve(clip, input) {
        if (objects.has(input)) return input;
        if (!clip) return undefined;
        const path = input == null ? "" : String(input);
        if (!path) return wrap(clip);
        if (path === "..") return wrap(clip.parent);
        const absolute = path.startsWith("/");
        const tokens = path.includes("/") ? path.split("/") : path.split(".");
        let value = wrap(absolute ? getRoot(clip) : clip);
        let first = !absolute;
        for (const token of tokens)
            if (token && token !== ".") {
                const name = token === ".." ? "_parent" : token;
                value = first && name === "_global" ? globalScope(clip) :
                    member(value, name, foldNames(clip)) ?? (first ? member(globalScope(clip), name, foldNames(clip)) : undefined);
                first = false;
            }
        return value;
    }
    function member(object, key, folded) {
        if (object == null) return undefined;
        const name = objects.has(object) ? String(key) : propertyKey(object, key, folded);
        if (protectedKeys.has(name)) return undefined;
        if (Array.isArray(object) && !has(object, name) && hooks.array) {
            const method = folded && name.toLowerCase() === "sorton" ? "sortOn" : name;
            if (method === "sort" || method === "sortOn") return hooks.array[method];
        }
        if (hooks.bitmap && hooks.bitmap(object)) {
            if (name === "rectangle") return object.rect;
            if ((name === "width" || name === "height") && !object.width) return -1;
        }
        const value = object[name];
        if (value !== undefined) return value;
        const method = folded ? name.toLowerCase() : name;
        if (method === "watch" || method === "unwatch") {
            const implementation = method === "watch" ? watch : unwatch;
            return function(key,...args) { return implementation.call(this, propertyKey(this,key,folded), ...args); };
        }
        if (method === (folded ? "ispropertyenumerable" : "isPropertyEnumerable"))
            return function(key) { return Object.prototype.propertyIsEnumerable.call(this,propertyKey(this,key,folded)); };
        if (method === "getUTCYear" && object instanceof Date) return function() { return this.getUTCFullYear()-1900; };
        if (method === "containsRectangle" && hooks.isRectangle?.(object)) return object.containsRect;
        if (method === "getCount" && hooks.isSnapshot?.(object)) return function() { return this.charCount; };
        if (method === "rgb" && hooks.isColorTransform?.(object)) return object.color;
        if (method !== (folded ? "addproperty" : "addProperty")) return value;
        return function(name, get, set) {
            const key = propertyKey(this, name, folded);
            if (protectedKeys.has(key) || typeof get !== "function") return false;
            return Reflect.defineProperty(this, key, { get, set: typeof set === "function" ? set : undefined,
                enumerable: true, configurable: true });
        };
    }
    const toClip = (clip, input) => objects.get(resolve(clip, input))?.clip;
    function variableAddress(clip, input) {
        const path = foldNames(clip) ? String(input).toLowerCase() : String(input);
        const colon = path.lastIndexOf(":");
        const separator = colon >= 0 ? colon : path.lastIndexOf(".");
        return separator < 0 ? [wrap(clip), path] :
            [resolve(clip, path.slice(0, separator)), path.slice(separator + 1)];
    }
    function position(clip, frame) {
        if (typeof frame === "string" && frame.includes(":")) {
            const separator = frame.lastIndexOf(":");
            clip = toClip(clip, frame.slice(0, separator));
            frame = frame.slice(separator + 1);
        }
        const labels = clip?.data.labels;
        const number = labels?.[propertyKey(labels, frame, foldNames(clip))] ?? Number(frame);
        return [clip, Number.isFinite(number) ? Math.trunc(number) : 0];
    }
    function go(clip, frame, play, bias = 0) {
        const [target, value] = position(clip, frame);
        if (!target || value <= 0) return;
        if (play === undefined) target.seek(value + bias);
        else target[play ? "gotoAndPlay" : "gotoAndStop"](value + bias);
    }
    function argumentsFrom(stack) {
        const count = Number(stack.pop()) | 0;
        if (count < 0 || count > 4096) throw new RangeError("Nombre d’arguments AS1/AS2 invalide.");
        const result = new Array(count);
        for (let i = 0; i < count; i++) result[i] = stack.pop();
        return result;
    }
)JS" R"JS(    function context(clip, parent = null, initialThis = wrap(clip)) {
        let target = clip, steps = 20000;
        const locals = Object.create(null);
        const registers = [];
        const scopes = [];
        const global = globalScope(clip);
        const folded = foldNames(clip);
        const thisValue = initialThis;
        const scope = key => has(locals, key) ? locals : parent?.scope(key);
        const varAddress = input => {
            const path = folded ? String(input).toLowerCase() : String(input);
            for (let i = scopes.length - 1; i >= 0; --i) {
                const object = scopes[i];
                const key = propertyKey(object, path, folded);
                if (object != null && Reflect.has(Object(object), key)) return [object, key];
            }
            const local = scope(path);
            return local ? [local, path] : variableAddress(target, path);
        };
        const api = {
            registers, locals, scope, wasm: clip.bundle.wasm, constants: parent?.constants ?? [],
            pushScope(value) { scopes.push(value); },
            popScope() { scopes.pop(); },
            step: () => {
                if (--steps <= 0) throw new Error("Boucle ActionScript 1/2 interrompue.");
                return true;
            },
            member(object, key) { return member(object, key, folded); },
            setMember(object, key, value) {
                if (object == null) return;
                const name = objects.has(object) ? String(key) : propertyKey(object, key, folded);
                if (name === "rgb" && hooks.isColorTransform?.(object)) object.color = value;
                // Read-only AS2 properties ignore assignment. Let property setters
                // still run, and propagate any exception they explicitly throw.
                else if (!protectedKeys.has(name)) Reflect.set(Object(object),name,value);
            },
            variable(name) {
                if (folded) name = String(name).toLowerCase();
                if (name === "this") return thisValue;
                if (name === "_global") return global;
                if (name === "flash" && target && !has(target.variables, name)) {
                    const local = bridgeFor(target).flash;
                    if (local !== global.flash && !local.geom) {
                        const {external, ...packages} = global.flash;
                        Object.assign(local, packages);
                    }
                    return local;
                }
                const [object, key] = varAddress(name);
                if (object && (has(object, key) || object !== wrap(target))) return member(object, key, folded);
                return member(object, key, folded) ?? member(global, key, folded);
            },
            assign(name, value) { const [object, key] = varAddress(name); api.setMember(object, key, value); },
            define(name, value) { api.setMember(parent ? locals : wrap(target), folded ? String(name).toLowerCase() : name, value); },
            removeVariable(name) { return api.removeMember(...varAddress(name)); },
            removeMember(object, name) {
                const key = objects.has(object) ? String(name) : propertyKey(object, name, folded);
                return has(object,key) && !protectedKeys.has(key) && !retained.get(object)?.has(key) &&
                    Reflect.deleteProperty(Object(object),key);
            },
            property(object, index) { return member(resolve(target, object), properties[index], folded); },
            setProperty(object, index, value) { api.setMember(resolve(target, object), properties[index], value); },
            setTarget(path) { target = toClip(path === "" ? clip : target, path); },
            timeline(method, frame) {
                if (method === "seek") return go(target, frame);
                if (method === "nextFrame" || method === "prevFrame")
                    return target?.gotoAndStop(target.frame + (method === "nextFrame" ? 1 : -1));
                return target?.[method](frame);
            },
            toggleQuality() { if (target) target.view.stage.quality = target.view.stage.quality === "low" ? "high" : "low"; },
            frameAvailable(frame) { const [object, index] = position(target, frame); return index > 0 && index <= object?.data.frames.length; },
            go(frame, play, bias) { go(target, frame, play, bias); },
            callFrame(frame) {
                const [object, index] = position(target, frame);
                return object?.run(object.data.frames[index - 1]?.[3]);
            },
            callFunction(name, stack, construct) {
                const fn = api.variable(name), args = argumentsFrom(stack);
                if (typeof fn === "function") return construct ? Reflect.construct(fn, args) : fn.apply(wrap(target), args);
            },
            callMethod(object, key, stack, construct) {
                const direct = key == null || key === "";
                const fn = direct ? object : member(object, key, folded), args = argumentsFrom(stack);
                if (typeof fn === "function") return construct ? Reflect.construct(fn, args) : fn.apply(direct ? wrap(target) : object, args);
            },
            arguments: argumentsFrom,
            enumerate(stack, value) {
                stack.push(null);
                if (value == null) return;
                const keys = [];
                for (const key in Object(value)) if (!protectedKeys.has(key)) keys.push(key);
                for (let i = keys.length - 1; i >= 0; --i) stack.push(keys[i]);
            },
            object(stack) {
                const count = Number(stack.pop()) | 0;
                const result = new global.Object();
                if (count < 0 || count > 4096) throw new RangeError("Taille d’objet AS1/AS2 invalide.");
                for (let i = 0; i < count; i++) { const value = stack.pop(); api.setMember(result, stack.pop(), value); }
                return result;
            },
            function(parameters, flags, extended, body) {
                const captured = target ?? clip;
                const constants = api.constants;
                const capturedScopes = scopes.slice();
                const fn = function(...args) {
                    if (callDepth >= 128) return undefined;
                    ++callDepth;
                    try {
                        const receiver = this ?? wrap(captured);
                        const local = context(captured, api, receiver);
                        local.constants = constants;
                        for (const scope of capturedScopes) local.pushScope(scope);
                        const base = bases.get(fn);
                        const superValue = !base ? undefined : new Proxy((...args) => base.apply(receiver, args), {
                            get(_, name) {
                                const value = Reflect.get(base.prototype, propertyKey(base.prototype, name, folded), receiver);
                                return typeof value === "function" ? value.bind(receiver) : value;
                            },
                        });
                        let register = 1;
                        if (!extended || !(flags & 8)) local.locals.arguments = args;
                        if (!extended || !(flags & 32)) local.locals.super = superValue;
                        if (extended) {
                            const preloads = [[1, receiver], [4, args], [16, superValue], [64, wrap(getRoot(captured))],
                                [128, wrap(captured.parent)], [256, global]];
                            for (const [mask, value] of preloads) if (flags & mask) local.registers[register++] = value;
                        }
                        parameters.forEach(([name, reg], index) => {
                            if (reg) local.registers[reg] = args[index];
                            else local.locals[folded ? name.toLowerCase() : name] = args[index];
                        });
                        return body(local);
                    } finally { --callDepth; }
                };
                return fn;
            },
            extend(type, base) {
                if (typeof type === "function" && typeof base === "function") {
                    type.prototype = Object.create(base.prototype);
                    bases.set(type, base);
                }
            },
            implement(stack) {
                const type = stack.pop();
                const list = argumentsFrom(stack);
                if (typeof type === "function") interfaces.set(type.prototype, list);
            },
            instanceOf(value, type) {
                if (value == null || typeof type !== "function") return false;
                if (value instanceof type) return true;
                for (let proto = Object.getPrototypeOf(Object(value)); proto; proto = Object.getPrototypeOf(proto))
                    if (interfaces.get(proto)?.includes(type)) return true;
                return false;
            },
            path(value) {
                if (!objects.has(value)) return undefined;
                const path = targetPath(value).slice(1).replaceAll("/", ".");
                return path ? "_level0." + path : "_level0";
            },
            typeOf(value) { return objects.get(value)?.clip ? "movieclip" : value === null ? "null" : typeof value; },
            clone(value, name, depth) { return hooks.clone(toClip(target, value), name, depth); },
            remove(value) { hooks.remove(toClip(target, value)); },
            startDrag(stack) {
                const value = stack.pop(), lock = stack.pop(), constrain = stack.pop();
                const bounds = constrain ? [stack.pop(), stack.pop(), stack.pop(), stack.pop()].reverse() : [];
                hooks.drag?.(toClip(target, value), lock, bounds);
            },
            stopDrag() { hooks.drag?.(); },
            fscommand(args) { return hooks.command?.(...args); },
            getURL(url, name, flags) {
                const destination = flags & 2 ? toClip(target, name) : target;
                if (flags & 3 || flags >> 6)
                    hooks.request?.(target ?? clip, destination, url, name, flags);
                else hooks.navigate(clip, url, name);
            },
            navigate(url, destination) { hooks.navigate(clip, url, destination); },
        };
        return api;
    }
    return {
        context, wrap,
        movieBridge: clip => bridgeFor(clip).host,
        start(clip) {
            const view = wrap(clip), folded = foldNames(clip);
            if (!initialized.has(clip)) {
                initialized.add(clip);
                globalScope(clip);
                const symbols = clip.bundle.scene.legacySymbols;
                const bindings = classes.get(clip.bundle);
                for (const [name, id] of Object.entries(symbols ?? {})) {
                    const constructor = id === clip.id && bindings.get(folded ? name.toLowerCase() : name);
                    if (!constructor) continue;
                    Object.setPrototypeOf(clip.variables, constructor.prototype);
                    try { constructor.call(view); } catch (error) { hooks.problem?.(error); }
                    break;
                }
            }
            if (typeof member(view, "onEnterFrame", folded) === "function") activeFrames.add(clip);
        },
        detach(clip) {
            activeFrames.delete(clip);
            hooks.detachMedia?.(clip);
            for (const id of clipTimers.get(clip) ?? []) cancel(id);
        },
        tick() {
            if (!activeFrames.size) return;
            for (const clip of activeFrames) frameQueue.push(clip);
            for (const clip of frameQueue) {
                if (!activeFrames.has(clip)) continue;
                const callback = member(wrap(clip), "onEnterFrame", foldNames(clip));
                if (typeof callback !== "function") continue;
                try { callback.call(wrap(clip)); }
                catch (error) { hooks.problem?.(error); }
            }
            frameQueue.length = 0;
        },
        binding(clip, path) {
            const [object, name] = variableAddress(clip, path);
            return { owner: objects.get(object)?.clip, name };
        },
        key(code, down, event) {
            lastKey = code;
            lastAscii = event?.key?.length === 1 ? event.key.charCodeAt(0) : [8,9,13,27].includes(code) ? code : 0;
            if (event?.getModifierState)
                for (const [id,name] of [[20,"CapsLock"],[144,"NumLock"],[145,"ScrollLock"]])
                    toggles.set(id,event.getModifierState(name));
            if (down) keys.add(code); else keys.delete(code);
            for (const listener of keyListeners) {
                if (objects.get(listener)?.clip?.detached) { keyListeners.delete(listener); continue; }
                const callback = member(listener, down ? "onKeyDown" : "onKeyUp", true);
                if (typeof callback === "function") {
                    try { callback.call(listener); } catch (error) { hooks.problem?.(error); }
                }
            }
        },
        mouse(name,...args) {
            if (name === "onMouseMove") hooks.browser?.()?.move();
            if (Mouse._listeners.length) Mouse.broadcastMessage(name,...args);
        },
        clearKeys() { keys.clear(); }
    };
}
)JS";
}
