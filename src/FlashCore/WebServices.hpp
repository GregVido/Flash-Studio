#pragma once

#include <string_view>

namespace flash::web
{
inline constexpr std::string_view services_runtime = R"JS(import { as3Errors } from "./builtins.js";

// An embedder may connect its own telemetry and product adapters before loading stage.js.
export const serviceHost = Object.seal({products:null, telemetry:false, configuration:"", paperSize:null});

// Track declarations per movie. They inform LoaderInfo, never authorize fetches,
// browser access, script execution or cross-origin DOM access.
export function moviePermissions(source) {
    const allowed = new Set(), insecure = new Set();
    function add(set, domains) {
        for (const value of domains.flat()) {
            const domain = String(value).toLowerCase();
            if (domain === "*" || /^[a-z0-9.-]+$/.test(domain)) set.add(domain);
        }
    }
    const matches = (domains, hostname) => domains.has("*") || domains.has(hostname);
    return {
        declarations: {
            allowDomain(...domains) { add(allowed, domains); },
            allowInsecureDomain(...domains) { add(insecure, domains); },
        },
        allows(address) {
            if (!address) return false;
            const target = new URL(address, source);
            if (!["http:", "https:"].includes(target.protocol)) return false;
            if (matches(insecure, target.hostname)) return true;
            return (source.protocol !== "https:" || target.protocol === "https:") && matches(allowed, target.hostname);
        },
    };
}

// The same service objects back direct calls, getDefinitionByName and describeType.
export function runtimeServices(host) {
    class Dispatcher {
        constructor() {
            Object.assign(this, host.dispatcher(this));
            this.bindView(this);
        }
    }

    class DRMManagerError extends as3Errors.Error {
        #sub;
        constructor(message, id, subErrorID) {
            super(message, id);
            this.name = "DRMManagerError";
            this.#sub = subErrorID | 0;
        }
        get subErrorID() { return this.#sub; }
        toString() { return "DRMManagerError: '" + this.message + "', error ID:'" + this.errorID + "', subErrorID:'" + this.#sub + "'"; }
    }

    // Only the embedding application can supply a product installation bridge.
    // No browser download, process launch or privileged request is implied by a movie.
    class ProductManager extends Dispatcher {
        #product;
        constructor(name = null, shared = false) {
            super();
            this.#product = ProductManager.isAllowed ? host.products.open(name, Boolean(shared)) : null;
        }
        static get isAllowed() { return host.products?.allowed === true; }
        get running() { return Boolean(this.#product?.running); }
        get installed() { return Boolean(this.#product?.installed); }
        get installedVersion() { return this.#product?.installedVersion ?? null; }
        launch(parameters = null) { return this.#product?.launch(parameters) === true; }
        download(caption = null, fileName = null, pathElements = null) {
            return this.#product?.download(caption, fileName, pathElements) === true;
        }
        doSelfUpgrade(os) { return this.#product?.doSelfUpgrade(String(os)) === true; }
    }
    const actions = new Map(), properties = new Map();
    class CustomActions {
        static get actionsList() { return Array.from(actions.keys()); }
        static getActions(name) { return actions.get(String(name)) ?? null; }
        static installActions(name, data) { actions.set(String(name), String(data)); }
        static uninstallActions(name) { actions.delete(String(name)); }
    }
    function closeDialog(accepted) {
        const values = Object.fromEntries(properties);
        properties.clear();
        host.notify("xmlui", {accepted, values});
    }
    class XMLUI {
        static getProperty(name) { return properties.get(String(name)) ?? ""; }
        static setProperty(name, value) { properties.set(String(name), String(value)); }
        static accept() { closeDialog(true); }
        static cancel() { closeDialog(false); }
    }

    class AutomationAction {
        #type = null;
        get type() { return this.#type; }
        set type(value) { this.#type = value == null ? null : String(value); }
    }
    class KeyboardAutomationAction extends AutomationAction {
        #code;
        constructor(type, keyCode = 0) { super(); this.type = type; this.keyCode = keyCode; }
        get keyCode() { return this.#code; }
        set keyCode(value) { this.#code = value >>> 0; }
    }
    class MouseAutomationAction extends AutomationAction {
        #x; #y; #delta;
        constructor(type, x = 0, y = 0, delta = 0) {
            super(); this.type = type; this.stageX = x; this.stageY = y; this.delta = delta;
        }
        get stageX() { return this.#x; }
        set stageX(value) { this.#x = Number(value); }
        get stageY() { return this.#y; }
        set stageY(value) { this.#y = Number(value); }
        get delta() { return this.#delta; }
        set delta(value) { this.#delta = value | 0; }
    }
    const mouseTypes = new Map([
        ["mouseDown", ["mousedown", 0]], ["mouseUp", ["mouseup", 0]],
        ["mouseMove", ["mousemove", 0]], ["mouseWheel", ["wheel", 0]],
        ["middleMouseDown", ["mousedown", 1]], ["middleMouseUp", ["mouseup", 1]],
        ["rightMouseDown", ["mousedown", 2]], ["rightMouseUp", ["mouseup", 2]],
    ]);
    class ActionGenerator {
        generateActions(list) { for (const action of list) this.generateAction(action); }
        generateAction(action) {
            const stage = host.stage;
            if (action instanceof KeyboardAutomationAction && ["keyDown", "keyUp"].includes(action.type)) {
                const code = action.keyCode, target = stage.contains(document.activeElement) ? document.activeElement : stage;
                target.dispatchEvent(new KeyboardEvent(action.type.toLowerCase(), {
                    keyCode: code, which: code, bubbles: true, cancelable: true, key: String.fromCharCode(code)
                }));
            } else if (action instanceof MouseAutomationAction && mouseTypes.has(action.type)) {
                const [type, button] = mouseTypes.get(action.type);
                const {x, y} = host.screenPoint(action.stageX, action.stageY);
                const node = document.elementFromPoint(x, y);
                const Ctor = type === "wheel" ? WheelEvent : MouseEvent;
                (stage.contains(node) ? node : stage).dispatchEvent(new Ctor(type, {
                    clientX: x, clientY: y, button, buttons: type === "mousedown" ? [1,4,2][button] : 0,
                    deltaY: -action.delta, deltaMode: 1, bubbles: true, cancelable: true
                }));
            } else throw new as3Errors.ArgumentError("Action non reconnue.");
        }
    }
    let configuration = "";
    class Configuration {
        static get testAutomationConfiguration() { return host.configuration ?? ""; }
        static get deviceConfiguration() { return configuration; }
        static set deviceConfiguration(data) { configuration = String(data); host.notify("device", configuration); }
    }

    class StageCapture extends Dispatcher {
        #source = "stage"; #pts = 0; #clip = null; #base = ""; #request = null; #serial = 0;
        get captureSource() { return this.#source; }
        set captureSource(value) {
            if (!["screen", "stage", "raster"].includes(value)) throw new as3Errors.ArgumentError("Source de capture invalide.");
            this.#source = value;
        }
        get capturePTS() { return this.#pts; }
        set capturePTS(value) { this.#pts = Number(value); }
        get clipRect() { return this.#clip?.clone() ?? null; }
        set clipRect(value) { this.#clip = value?.clone() ?? null; }
        get fileNameBase() { return this.#base; }
        set fileNameBase(value) { this.#base = String(value); }
        captureBitmapData() { return host.snapshot(null, this.#clip, this.#source); }
        capture(type) {
            if (!["current", "next", "multiple"].includes(type)) throw new as3Errors.ArgumentError("Capture invalide.");
            this.cancel();
            const take = () => {
                this.#request = type === "multiple" ? requestAnimationFrame(take) : null;
                const bitmap = this.captureBitmapData();
                try {
                    const bytes = bitmap.context.getImageData(0, 0, bitmap.width, bitmap.height).data;
                    let crc = -1;
                    for (const byte of bytes) {
                        crc ^= byte;
                        for (let bit = 0; bit < 8; ++bit) crc = (crc >>> 1) ^ ((crc & 1) ? 0xedb88320 : 0);
                    }
                    const url = bitmap.canvas.toDataURL("image/png");
                    host.notify("capture", {url, name: this.#base + (++this.#serial) + ".png"});
                    this.dispatchEvent(host.event("StageCaptureEvent", "capture", false, false, url, ~crc >>> 0, this.#pts));
                } finally { bitmap.dispose(); }
            };
            if (type === "current") take();
            else this.#request = requestAnimationFrame(take);
        }
        cancel() {
            if (this.#request !== null) cancelAnimationFrame(this.#request);
            this.#request = null;
        }
    }

    const formats = new Map([["air:text","text/plain"], ["air:html","text/html"], ["air:url","text/uri-list"], ["air:rtf","text/rtf"]]);
    let clipboard, transfer;
    class Clipboard {
        #entries = new Map();
        static get generalClipboard() { return clipboard ??= host.tag(new Clipboard(), "Clipboard"); }
        get formats() { return Array.from(this.#entries.keys()); }
        clear() { this.#entries.clear(); transfer?.clipboardData.clearData(); }
        clearData(format) {
            this.#entries.delete(String(format));
            if (formats.has(format)) transfer?.clipboardData.clearData(formats.get(format));
        }
        hasFormat(format) { return this.#entries.has(String(format)); }
        setData(format, data, serializable = true) {
            if (!format || data == null) return false;
            this.#entries.set(String(format), {data, serializable});
            if (transfer && formats.has(format)) {
                transfer.clipboardData.setData(formats.get(format), String(data));
                transfer.preventDefault();
            }
            return true;
        }
        setDataHandler(format, handler, serializable = true) {
            if (!format || typeof handler !== "function") return false;
            this.#entries.set(String(format), {handler, serializable});
            return true;
        }
        getData(format, mode = "originalPreferred") {
            const entry = this.#entries.get(String(format));
            if (!entry) return null;
            if (entry.handler) {
                const handler = entry.handler;
                entry.handler = null;
                entry.data = handler();
            }
            if (mode === "cloneOnly" || mode === "clonePreferred") {
                if (entry.serializable) {
                    try { return host.clone(entry.data); }
                    catch { /* A non-serializable object may still be returned by reference. */ }
                }
                if (mode === "cloneOnly") return null;
            }
            return entry.data ?? null;
        }
    }
    // Access OS data only inside a trusted clipboard gesture directed at the stage.
    host.stage?.addEventListener("paste", event => {
        if (!event.isTrusted || !event.clipboardData) return;
        const target = Clipboard.generalClipboard;
        target.clear();
        for (const [key, mime] of formats)
            if (event.clipboardData.types.includes(mime)) target.setData(key, event.clipboardData.getData(mime));
    }, true);
    for (const name of ["copy","cut"]) host.stage?.addEventListener(name, event => {
        if (!event.isTrusted || !event.clipboardData) return;
)JS" R"JS(        transfer = event;
        queueMicrotask(() => { transfer = null; });
    }, true);

    class PrintJobOptions {
        constructor(printAsBitmap = false) { this.printAsBitmap = Boolean(printAsBitmap); }
    }
    class PrintJob extends Dispatcher {
        #pages = null; #size = [0, 0];
        static get isSupported() { return typeof window !== "undefined" && typeof window.print === "function"; }
        get paperWidth() { return this.#size[0]; }
        get paperHeight() { return this.#size[1]; }
        get pageWidth() { return this.paperWidth; }
        get pageHeight() { return this.paperHeight; }
        get orientation() { return this.pageWidth > this.pageHeight ? "landscape" : "portrait"; }
        start() {
            if (!PrintJob.isSupported || this.#pages) return false;
            this.#pages = [];
            this.#size = host.paperSize ?? [595, 842]; // A4 points until the browser presents print settings.
            return true;
        }
        addPage(sprite, area = null, options = null, frame = 0) {
            if (!this.#pages || !sprite) throw new Error("Impression non initialisée.");
            const previous = sprite.currentFrame, change = frame > 0 && previous && frame !== previous;
            const playing = change && sprite.isPlaying;
            if (change) sprite.gotoAndStop(frame);
            try {
                const page = host.snapshot(sprite, area ?? sprite.getBounds(sprite), options?.printAsBitmap ? "raster" : "stage");
                this.#pages.push(page);
            } finally { if (change) sprite[playing ? "gotoAndPlay" : "gotoAndStop"](previous); }
        }
        send() {
            if (!this.#pages?.length) throw new Error("Aucune page à imprimer.");
            const pages = this.#pages;
            this.#pages = null;
            const frame = document.createElement("iframe");
            frame.style.cssText = "position:fixed;width:0;height:0;border:0";
            document.body.append(frame);
            try {
                for (const page of pages) {
                    const canvas = frame.contentDocument.createElement("canvas");
                    canvas.width = page.width; canvas.height = page.height;
                    canvas.style.cssText = "display:block;max-width:100%;break-after:page";
                    canvas.getContext("2d").drawImage(page.canvas, 0, 0);
                    frame.contentDocument.body.append(canvas);
                }
                frame.contentWindow.print();
            } finally {
                for (const page of pages) page.dispose();
                frame.remove();
            }
        }
    }

    // Waiting on the main thread is forbidden. Only workers may block on a shared lock.
    const shared = typeof SharedArrayBuffer !== "undefined" && typeof Atomics?.wait === "function";
    const blocking = shared && typeof WorkerGlobalScope !== "undefined" && self instanceof WorkerGlobalScope;
    const locks = new WeakMap(), conditions = new WeakMap();
    function slot(buffer) {
        return new Int32Array(buffer ?? (shared ? new SharedArrayBuffer(4) : new ArrayBuffer(4)), 0, 1);
    }
    function held(mutex) {
        const lock = locks.get(mutex);
        if (!lock?.depth) throw new Error("Mutex non acquis.");
        return lock;
    }
    class Mutex {
        static get isSupported() { return blocking; }
        constructor() { locks.set(this, {word:slot(), depth:0}); }
        tryLock() {
            const lock = locks.get(this);
            if (!lock.depth && Atomics.compareExchange(lock.word, 0, 0, 1) !== 0) return false;
            ++lock.depth;
            return true;
        }
        lock() {
            while (!this.tryLock()) {
                if (!blocking) throw new Error("Attente bloquante interdite sur le thread principal.");
                Atomics.wait(locks.get(this).word, 0, 1);
            }
        }
        unlock() {
            const lock = held(this);
            if (--lock.depth) return;
            Atomics.store(lock.word, 0, 0);
            if (shared) Atomics.notify(lock.word, 0, 1);
        }
    }
    function signal(condition, count) {
        const {mutex, word} = conditions.get(condition);
        held(mutex);
        Atomics.add(word, 0, 1);
        if (shared) Atomics.notify(word, 0, count);
    }
    class Condition {
        static get isSupported() { return blocking; }
        constructor(mutex) {
            if (!locks.has(mutex)) throw new TypeError("Mutex attendu.");
            conditions.set(this, {mutex, word:slot()});
        }
        get mutex() { return conditions.get(this).mutex; }
        notify() { signal(this, 1); }
        notifyAll() { signal(this, Infinity); }
        wait(timeout = -1) {
            const {mutex, word} = conditions.get(this), lock = held(mutex), depth = lock.depth;
            if (!blocking && timeout !== 0) throw new Error("Attente bloquante interdite sur le thread principal.");
            const expected = Atomics.load(word, 0);
            lock.depth = 1;
            mutex.unlock();
            try { return blocking && Atomics.wait(word, 0, expected, timeout < 0 ? Infinity : timeout) !== "timed-out"; }
            finally { mutex.lock(); lock.depth = depth; }
        }
    }
    // Passing the backing stores, never an owner/depth, gives each worker independent ownership.
    function synchronizationHandle(value) {
        if (!shared) throw new Error("Mémoire partagée indisponible.");
        if (locks.has(value)) return {mutex:locks.get(value).word.buffer};
        return {mutex:locks.get(value.mutex).word.buffer, condition:conditions.get(value).word.buffer};
    }
    function restoreHandle(handle) {
        const mutex = new Mutex();
        locks.get(mutex).word = slot(handle.mutex);
        if (!handle.condition) return mutex;
        const condition = new Condition(mutex);
        conditions.get(condition).word = slot(handle.condition);
        return condition;
    }

    const metrics = new Map();
    class Telemetry {
        static get connected() { return host.telemetry === true; }
        static get spanMarker() { return performance.now(); }
        static sendMetric(name, value) { host.notify("metric", {name:String(name), value, time:performance.now()}); }
        static sendSpanMetric(name, start, value = null) {
            const end = performance.now();
            host.notify("span", {name:String(name), value, start:Number(start), end, duration:end - start});
        }
        static registerCommandHandler(name, handler) {
            if (typeof handler !== "function" || metrics.has(String(name))) return false;
            metrics.set(String(name), handler);
            return true;
        }
        static unregisterCommandHandler(name) { return metrics.delete(String(name)); }
    }
    const levels = [0,0,0];
    let listener = null, tracing = false;
    function trace(owner, method, args) {
        if (tracing) return;
        tracing = true;
        try {
            const name = owner + "/" + (method.name ?? "constructor");
            for (const target of [1,2]) {
                const level = levels[target];
                if (!level) continue;
                const text = level === 2 || level === 4 ? args.map(value => String(value)).join(", ") : "";
                const line = level >= 3 ? method.line ?? 0 : 0;
                if (target === 1) console.debug(name, line, text);
                else listener?.(method.file ?? "", line, name, text);
            }
        } finally { tracing = false; }
    }
    class Trace {
        static setLevel(level, target = 2) {
            if (![1,2].includes(target) || level < 0 || level > 4) throw new RangeError("Niveau de trace invalide.");
            levels[target] = level | 0;
            host.hooks.trace = levels[1] || levels[2] ? trace : null;
        }
        static getLevel(target = 2) { return levels[target] ?? 0; }
        static setListener(callback) { listener = callback; }
        static getListener() { return listener; }
    }

    function constants(object, properties) {
        for (const [key,value] of Object.entries(properties)) Object.defineProperty(object, key, {value, enumerable:true});
    }
    class StackFrame {
        constructor(name = "", file = "", line = 0, scriptID = 0) { constants(this, {name, file, line, scriptID}); }
        toString() { return this.name + "()" + (this.file ? "[" + this.file + ":" + this.line + "]" : ""); }
    }
    class Sample {
        constructor(stack = []) { constants(this, {stack, time:Math.round(performance.now() * 1000)}); }
    }
    class NewObjectSample extends Sample {
        #ref; #size;
        constructor(object, type, id = 0, size = 0, stack) {
            super(stack);
            constants(this, {id, type});
            this.#ref = object && new WeakRef(object);
            this.#size = size;
        }
        get object() { return this.#ref?.deref(); }
        get size() { return this.#size; }
    }
    class DeleteObjectSample extends Sample {
        constructor(id = 0, size = 0) { super(); constants(this, {id, size}); }
    }
    let samples = [], sequence = 0, epoch = 0, offset = 0;
    const capacity = 4096;
    function appendSample(value) {
        if (samples.length < capacity) samples.push(value);
        else { samples[offset] = value; offset = (offset + 1) % capacity; }
    }
    const disposed = new FinalizationRegistry(entry => {
        if (epoch === entry.epoch && host.hooks.allocation)
            appendSample(host.tag(new DeleteObjectSample(entry.id, entry.size), "DeleteObjectSample"));
    });
    function allocation(object, type, name, bytes = 0) {
        const id = ++sequence;
        const stack = [host.tag(new StackFrame(name), "StackFrame")];
        appendSample(host.tag(new NewObjectSample(object, type, id, bytes, stack), "NewObjectSample"));
        disposed.register(object, {id, size:bytes, epoch});
    }
    const sampler = {
        startSampling() { host.hooks.allocation = allocation; },
        pauseSampling() { host.hooks.allocation = null; },
        stopSampling() { host.hooks.allocation = null; sampler.clearSamples(); },
        clearSamples() { samples = []; offset = 0; ++epoch; },
        getSamples() { return samples.slice(offset).concat(samples.slice(0,offset)); },
        getSampleCount() { return samples.length; },
    };

    const allowed = feature => (globalThis.document?.permissionsPolicy ?? globalThis.document?.featurePolicy)?.allowsFeature(feature) ?? true;
    const sensors = new WeakMap();
)JS" R"JS(    function sensor(target, subscribe) {
        const state = {interval:1000, last:-Infinity, muted:true, stop:null};
        sensors.set(target, state);
        const {addEventListener:add, removeEventListener:remove} = target;
        const mute = value => {
            if (state.muted === value) return;
            state.muted = value;
            target.dispatchEvent(host.event("StatusEvent","status",false,false,value ? "Muted" : "Unmuted","status"));
        };
        target.addEventListener = (...args) => {
            add(...args);
            if (args[0] !== "update" || state.stop || !target.constructor.isSupported) return;
            state.stop = subscribe((...fields) => {
                if (!state.stop) return;
                mute(false);
                const now = performance.now();
                if (now - state.last < state.interval) return;
                state.last = now;
                target.dispatchEvent(host.event(...fields));
            }, () => mute(true));
        };
        target.removeEventListener = (...args) => {
            remove(...args);
            if (state.stop && !target.hasEventListener("update")) {
                state.stop(); state.stop = null; state.last = -Infinity;
            }
        };
    }
    function interval(target, value) {
        const n = Number(value);
        if (!Number.isFinite(n) || n < 0) throw new RangeError("Intervalle invalide.");
        sensors.get(target).interval = n || 1000;
    }
    class Accelerometer extends Dispatcher {
        static get isSupported() { return typeof DeviceMotionEvent !== "undefined" && allowed("accelerometer"); }
        get muted() { return sensors.get(this).muted; }
        setRequestedUpdateInterval(value) { interval(this, value); }
        constructor() {
            super();
            sensor(this, emit => {
                const listen = event => {
                    const a = event.accelerationIncludingGravity;
                    if (a?.x != null) emit("AccelerometerEvent","update",false,false,performance.now(),
                        a.x / 9.80665, a.y / 9.80665, a.z / 9.80665);
                };
                window.addEventListener("devicemotion", listen);
                return () => window.removeEventListener("devicemotion", listen);
            });
        }
    }
    class Geolocation extends Dispatcher {
        static get isSupported() { return Boolean(globalThis.navigator?.geolocation) && allowed("geolocation"); }
        get muted() { return sensors.get(this).muted; }
        setRequestedUpdateInterval(value) { interval(this, value); }
        constructor() {
            super();
            sensor(this, (emit, denied) => {
                const id = navigator.geolocation.watchPosition(({coords:c,timestamp}) =>
                    emit("GeolocationEvent","update",false,false,c.latitude,c.longitude,c.altitude ?? NaN,
                        c.accuracy,c.altitudeAccuracy ?? NaN,c.speed ?? NaN,c.heading ?? NaN,timestamp), denied);
                return () => navigator.geolocation.clearWatch(id);
            });
        }
    }
    const groups = {
        "adobe.utils": {CustomActions, XMLUI, ProductManager},
        "flash.automation": {ActionGenerator, AutomationAction, KeyboardAutomationAction, MouseAutomationAction, StageCapture, Configuration},
        "flash.concurrent": {Mutex, Condition},
        "flash.desktop": {Clipboard},
        "flash.errors": {DRMManagerError},
        "flash.printing": {PrintJob, PrintJobOptions},
        "flash.profiler": {Telemetry},
        "flash.sampler": {StackFrame, Sample, NewObjectSample, DeleteObjectSample},
        "flash.sensors": {Accelerometer, Geolocation},
        "flash.trace": {Trace},
    };
    const types = Object.assign(Object.create(null), ...Object.values(groups));
    return {types, groups, sampler, restoreHandle, synchronizationHandle,
        command(name, ...args) { return metrics.get(String(name))?.(...args); }};
}
)JS";
}
