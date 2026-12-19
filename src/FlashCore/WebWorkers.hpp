#pragma once

#include <string_view>

namespace flash::web
{
inline constexpr std::string_view workers_runtime = R"JS(import { ByteArray, sharedBytes } from "./media.js";
import { runtimeServices } from "./services.js";
import { ConvertedClasses, instrumentation, typedVector } from "./as3.js";

const token = Symbol("worker");
const id = () => Array.from(crypto.getRandomValues(new Uint32Array(4)),x=>x.toString(16).padStart(8,"0")).join("");
export function workerClasses(host, boot = null) {
    const {tag, dispatcher, emit} = host;
    const workers = new Map(), channels = new Map();
    const available = typeof globalThis.Worker === "function" && typeof BroadcastChannel === "function";
    class Observable {
        events = dispatcher(this);
        addEventListener(...args) { this.events.addEventListener(...args); }
        removeEventListener(...args) { this.events.removeEventListener(...args); }
        dispatchEvent(event) { return this.events.dispatchEvent(event); }
    }
    const pack = value => {
        if (value instanceof MessageChannel) return {channel:value.description};
        if (value instanceof ByteArray && value.shareable) return {shared:sharedBytes(value)};
        if (host.services && (value instanceof host.services.types.Mutex || value instanceof host.services.types.Condition))
            return {sync:host.services.synchronizationHandle(value)};
        const data = new ByteArray();
        data.objectEncoding = 3;
        data.writeObject(value);
        return {bytes:data.bytes()};
    };
    const unpack = packet => {
        if (packet.channel) return channels.get(packet.channel.key) ?? new MessageChannel(token,packet.channel);
        if (packet.shared) return tag(new ByteArray(packet.shared,true),"ByteArray");
        if (packet.sync) return host.services.restoreHandle(packet.sync);
        const data = new ByteArray(packet.bytes);
        data.objectEncoding = 3;
        return data.readObject();
    };
    class MessageChannel extends Observable {
        #wire; #state = "open"; #queue = []; #out = 0; #waiting = [];
        constructor(secret, info) {
            super();
            if (secret !== token) throw new TypeError("Worker.createMessageChannel requis.");
            this.description = Object.freeze(info);
            channels.set(info.key,this);
            if (info.to !== current.key && info.from !== current.key) throw new Error("Canal inaccessible.");
            this.#wire = new BroadcastChannel("flashstudio:worker:"+info.key);
            this.#wire.onmessage = ({data}) => {
                if (data.close) return this.#finish();
                if (data.hello && info.to === current.key) this.#wire.postMessage({ready:true});
                if (data.ready && this.#waiting && info.from === current.key) {
                    for (const packet of this.#waiting) this.#wire.postMessage(packet);
                    this.#waiting = null;
                } else if (data.ack && info.from === current.key) this.#out--;
                else if (data.payload && info.to === current.key) {
                    this.#queue.push(data.payload);
                    emit(this,"channelMessage");
                }
            };
            if (info.to === current.key) this.#wire.postMessage({ready:true});
            else this.#wire.postMessage({hello:true});
            tag(this,"MessageChannel");
        }
        get state() { return this.#state; }
        get messageAvailable() { return this.#queue.length > 0; }
        send(value, queueLimit = -1) {
            if (this.#state !== "open" || this.description.from !== current.key) throw new Error("Canal non accessible en écriture.");
            if (queueLimit >= 0 && this.#out >= queueLimit) throw new Error("File de messages pleine.");
            const packet = {payload:pack(value)};
            if (this.#waiting) this.#waiting.push(packet);
            else this.#wire.postMessage(packet);
            this.#out++;
        }
        receive(block = false) {
            if (!this.messageAvailable) {
                if (block) throw new Error("Réception bloquante indisponible sur la boucle web.");
                return null;
            }
            if (this.#state === "open") this.#wire.postMessage({ack:true});
            return unpack(this.#queue.shift());
        }
        #finish() {
            if (this.#state !== "open") return;
            this.#state = "closed";
            this.#wire.close(); this.#waiting = null;
            channels.delete(this.description.key);
            emit(this,"channelState");
        }
        close() {
            if (this.#state === "open") this.#wire.postMessage({close:true});
            this.#finish();
        }
        toString() { return "[object MessageChannel]"; }
    }
    class Worker extends Observable {
        #state; #props = new Map(); #thread; #route;
        static get isSupported() { return available; }
        static get current() { return current; }
        constructor(secret, key, route) {
            super();
            if (secret !== token) throw new TypeError("WorkerDomain.createWorker requis.");
            this.key = key; this.#route = route; this.#state = route ? "new" : "running";
            workers.set(key,tag(this,"Worker"));
        }
        get isPrimordial() { return !this.#route && !boot; }
        get state() { return this.#state; }
        createMessageChannel(receiver) {
            if (!workers.has(receiver?.key) || receiver === this) throw new TypeError("Destinataire de canal invalide.");
            return new MessageChannel(token,{key:id(),from:this.key,to:receiver.key});
        }
        setSharedProperty(key,value) {
            const packet = pack(value);
            this.accept(String(key),packet);
            const port = this.#thread ?? (boot ? globalThis : null);
            port?.postMessage({property:String(key),packet});
        }
        accept(name,packet) { this.#props.set(name,packet); }
        getSharedProperty(key) {
            const packet = this.#props.get(String(key));
            return packet ? unpack(packet) : undefined;
        }
        start() {
            if (this.#state !== "new") throw new Error("Worker déjà lancé.");
            const thread = this.#thread = new globalThis.Worker(new URL("./workers.js",import.meta.url),{type:"module"});
            this.#state = "starting";
            thread.onmessage = ({data}) => {
                if (data.property !== undefined) this.accept(data.property,data.packet);
                if (data.started) { this.#state = "running"; emit(this,"workerState"); }
                if (data.stop) this.terminate();
            };
            thread.onerror = error => {
                this.#state = "exception";
                emit(this,"uncaughtError",{error:error.message});
                this.terminate();
            };
            thread.postMessage({key:this.key,route:this.#route,properties:this.#props});
        }
        terminate() {
            if (this.isPrimordial || this.#state === "terminated") return false;
            if (boot && current === this) globalThis.postMessage({stop:true});
            this.#thread?.terminate();
            for (const ch of channels.values())
                if (ch.description.to === this.key || ch.description.from === this.key) ch.close();
            this.#props.clear();
            workers.delete(this.key); this.#state = "terminated";
            emit(this,"workerState");
            return true;
        }
    }
    class WorkerDomain {
        static get current() { return domain; }
        static get isSupported() { return available; }
        createWorker(bytes, privileges = false) {
            if (privileges) throw new Error("Privilèges système indisponibles.");
            const route = host.route?.(bytes);
            if (!available || !route || new URL(route.src).origin !== location.origin)
                throw new Error("Module de worker converti de même origine requis.");
            return new Worker(token,id(),route);
        }
        listWorkers() { return typedVector("Worker",Array.from(workers.values()),false); }
    }
    const domain = tag(new WorkerDomain(),"WorkerDomain");
    const current = new Worker(token,boot?.key ?? id(),null);
    if (boot) for (const [name,value] of boot.properties) current.accept(name,value);
    return {WorkerDomain,Worker,MessageChannel};
}

// A worker executes the exported class module in its own realm. No SWF decoding or DOM access.
if (typeof DedicatedWorkerGlobalScope !== "undefined" && globalThis instanceof DedicatedWorkerGlobalScope) {
    globalThis.onmessage = async ({data}) => {
        const {route} = data;
        if (!route || new URL(route.src).origin !== location.origin) throw new Error("Module de worker invalide.");
        const host = {
            tag:value=>value, hooks:instrumentation,
            dispatcher() {
                const events = new EventTarget();
                return {bindView() {}, ...Object.fromEntries(["addEventListener","removeEventListener","dispatchEvent"].map(key=>[key,events[key].bind(events)]))};
            },
            emit:(target,type)=>target.dispatchEvent(new Event(type)),
        };
        host.services = runtimeServices(host);
        const types = {...host.services.types,...workerClasses(host,data),ByteArray};
        const current = types.Worker.current;
        globalThis.onmessage = ({data}) => current.accept(data.property,data.packet);
        const execute = async bytes => {
            const url = URL.createObjectURL(new Blob([
                "let payload; const document={currentScript:{dispatchEvent:event=>payload=event.detail}};\n",
                bytes,"\nexport {payload};"],{type:"text/javascript"}));
            try { return (await import(url)).payload; }
            finally { URL.revokeObjectURL(url); }
        };
        const {definitions,wasm} = route.wasm ?
            await (await import("./wasm.js")).loadWasmMovie(new URL(route.src),{execute}) : await import(route.src);
        const lookup = name => types[name.split(".").pop()];
        const classes = new ConvertedClasses(definitions,{
            wasm, nativeClass:lookup, nativeSymbol:lookup, native:(name,...args)=>new (lookup(name))(...args),
            host:()=>host.dispatcher(), trace:console.log, isType:(value,name)=>!!lookup(name) && value instanceof lookup(name)
        });
        classes.create(route.entry);
        globalThis.postMessage({started:true});
    };
}
)JS";
}
