import assert from "node:assert/strict";
import {resolve} from "node:path";
import {pathToFileURL} from "node:url";
import {Worker, isMainThread, parentPort, workerData} from "node:worker_threads";

const folder = isMainThread ? process.argv[2] : workerData.folder;
const load = name => import(pathToFileURL(resolve(folder, "__flashstudio", name)));
const {runtimeServices} = await load("services.js");
const {ByteArray, registerClassAlias, getClassByAlias} = await load("media.js");
{
    const first = new ByteArray(), second = new ByteArray();
    const write = first.writeByte;
    assert.equal(first.writeByte, write);
    assert.notEqual(second.writeByte, write);
    write.call(second, 57);
    assert.equal(first[0], 57);
    assert.equal(second.length, 0);
    first.clear();
    write(3);
    assert.equal(first[0], 3);
}
const events = [], hooks = {};
function dispatcher() {
    const target = new EventTarget(), listeners = new Set();
    return {
        bindView() {},
        addEventListener(type, cb) { listeners.add(cb); target.addEventListener(type, cb); },
        removeEventListener(type, cb) { listeners.delete(cb); target.removeEventListener(type, cb); },
        hasEventListener() { return listeners.size !== 0; },
        dispatchEvent(event) { target.dispatchEvent(event); },
    };
}
const host = {
    dispatcher, hooks, clone:structuredClone, tag:value => value,
    notify:(name, data) => events.push({name, data}),
    event:(kind, type, ...args) => Object.assign(new Event(type), {kind, args}),
};
if (!isMainThread) {
    // Node workers don't expose the browser's WorkerGlobalScope marker.
    globalThis.WorkerGlobalScope = class {};
    globalThis.self = new WorkerGlobalScope();
    const services = runtimeServices(host);
    const condition = services.restoreHandle(workerData.handle);
    condition.mutex.lock();
    parentPort.postMessage("locked");
    const result = condition.wait(3000);
    condition.mutex.unlock();
    parentPort.postMessage(result);
} else {
    const services = runtimeServices(host);
    const {Clipboard, Mutex, Condition, Trace, Telemetry, CustomActions, ProductManager, XMLUI, Geolocation,
        StageCapture, Configuration, PrintJob, Accelerometer, NewObjectSample, Sample} = services.types;

    const data = Clipboard.generalClipboard;
    let calls = 0;
    assert.equal(data, Clipboard.generalClipboard);
    assert(data.setDataHandler("test", () => ({n:++calls})));
    assert.equal(calls, 0);
    const original = data.getData("test", "originalOnly"), copy = data.getData("test", "cloneOnly");
    assert.deepEqual(original, {n:1});
    assert.notEqual(copy, original);
    assert.deepEqual(copy, original);
    assert.equal(calls, 1);
    data.setData("opaque", original, false);
    assert.equal(data.getData("opaque", "cloneOnly"), null);
    assert.equal(data.getData("opaque", "clonePreferred"), original);
    assert.deepEqual(data.formats, ["test","opaque"]);
    data.clearData("opaque");
    assert(!data.hasFormat("opaque"));
    data.clear();
    assert.deepEqual(data.formats, []);

    const mutex = new Mutex(), cv = new Condition(mutex);
    assert.throws(() => mutex.unlock());
    assert.throws(() => cv.notify());
    mutex.lock();
    assert(mutex.tryLock());
    assert.equal(cv.wait(0), false);
    assert.throws(() => cv.wait());
    cv.notifyAll();
    mutex.unlock();
    mutex.unlock();
    const worker = new Worker(new URL(import.meta.url), {
        workerData:{folder, handle:services.synchronizationHandle(cv)},
    });
    const signaled = new Promise((ok, fail) => {
        worker.on("error", fail);
        worker.on("message", value => {
            if (value !== "locked") return ok(value);
            function signal() {
                if (!mutex.tryLock()) return setTimeout(signal, 2);
                cv.notify();
                mutex.unlock();
            }
            signal();
        });
        worker.on("exit", code => fail(new Error("Worker stopped before notification: " + code)));
    });
    assert.equal(await signaled, true);

    // clear must release owned storage without detaching a caller's array.
    const borrowed = new Uint8Array(128 * 1024).fill(127);
    const large = new ByteArray(borrowed, true);
    large.clear();
    assert.equal(borrowed.length, 128 * 1024);
    large.length = borrowed.length;
    assert.equal(large[0], 0);
    large[65536] = 90;
    assert.equal(borrowed[65536], 127);
    large.length = 100;
    large.length = 80000;
    assert.equal(large[65536], 0);
    large.clear();
    assert.equal(large.position, 0);
    large.position = 100000;
    large.writeByte(5);
    assert.equal(large[99999], 0);
    assert.equal(large[100000], 5);
    const overlap = new ByteArray(new Uint8Array([1, 2, 3, 4]));
    overlap.position = 1;
    overlap.writeBytes(overlap, 0, 3);
    assert.deepEqual([...overlap.bytes()], [1, 1, 2, 3]);
    overlap.position = 1;
    overlap.readBytes(overlap, 0, 3);
    assert.deepEqual([...overlap.bytes()], [1, 2, 3, 3]);
    assert.equal(overlap.position, 4);
    const source = new Uint8Array([0,1,2,3,4,0]);
    const bytes = new ByteArray(source.subarray(1,5), true);
    bytes.shareable = true;
    const before = bytes.atomicCompareAndSwapIntAt(0, 0x04030201, -8);
    assert.equal(before, 0x04030201);
    assert.equal(source[1], 1);
    assert.throws(() => bytes.atomicCompareAndSwapIntAt(1, 0, 0), RangeError);
    assert.equal(bytes.atomicCompareAndSwapLength(4, 20), 4);
    assert.equal(bytes.atomicCompareAndSwapIntAt(0, -8, 41), -8);
    assert.equal(bytes[0], 41);
    assert.throws(() => getClassByAlias("missing"), ReferenceError);
    class Value {
        writeExternal(output) { output.writeUTF(this.text); }
        readExternal(input) { this.text = input.readUTF(); }
    }
    registerClassAlias("test", Value);
    const record = Object.assign(new Value(), {text:"ok"});
    bytes.clear();
    bytes.writeObject(record);
    assert.deepEqual([...bytes.bytes()], [10,7,9,116,101,115,116,0,2,111,107]);
    bytes.position = 0;
    assert.deepEqual(bytes.readObject(), record);
    bytes[3] = 97;
    bytes.position = 0;
    assert.throws(() => bytes.readObject(), TypeError);

    class Recursive {
        writeExternal(output) { output.writeObject(this.self); }
        readExternal(input) { this.self = input.readObject(); }
    }
    registerClassAlias("recursive", Recursive);
    const recursive = new Recursive();
    recursive.self = recursive;
    bytes.clear();
    bytes.writeObject(recursive);
    bytes.position = 0;
    const restored = bytes.readObject();
    assert.equal(restored.self, restored);
    const trace = [];
    Trace.setListener((...args) => trace.push(args));
    Trace.setLevel(2);
    hooks.trace("A", {name:"write"}, [1,2]);
    assert.deepEqual(trace, [["",0,"A/write","1, 2"]]);
    Trace.setLevel(0);
    assert.equal(hooks.trace, null);
    const start = Telemetry.spanMarker;
    Telemetry.sendMetric("cpu", 0.3);
    Telemetry.sendSpanMetric("frame", start, "payload");
    assert.equal(events.at(-2).data.value, 0.3);
    assert(events.at(-1).data.duration >= 0);
    assert(Telemetry.registerCommandHandler("count", n => n + 1));
    assert(!Telemetry.registerCommandHandler("count", n => n));
    assert.equal(services.command("count", 4), 5);
    assert(Telemetry.unregisterCommandHandler("count"));
    services.sampler.startSampling();
    hooks.allocation(bytes, ByteArray, "ByteArray", bytes.length);
    services.sampler.pauseSampling();
    const sample = services.sampler.getSamples()[0];
    assert(sample instanceof NewObjectSample && sample instanceof Sample);
    assert.equal(sample.object, bytes);
    assert.equal(sample.stack[0].toString(), "ByteArray()");
    services.sampler.stopSampling();
    assert.equal(services.sampler.getSampleCount(), 0);

    CustomActions.installActions("tools", "<actions/>");
    assert.equal(CustomActions.getActions("tools"), "<actions/>");
    CustomActions.uninstallActions("tools");
    assert.deepEqual(CustomActions.actionsList, []);
    assert(!ProductManager.isAllowed);
    assert.equal(new ProductManager("test").launch(), false);
    XMLUI.setProperty("value","123");
    XMLUI.accept();
    assert.deepEqual(events.at(-1).data, {accepted:true, values:{value:"123"}});
    XMLUI.cancel();
    assert.equal(events.at(-1).data.accepted, false);
    Configuration.deviceConfiguration = "<device/>";
    assert.equal(events.at(-1).data, Configuration.deviceConfiguration);
    assert.equal(new PrintJob().start(), false);
    assert.throws(() => new PrintJob().send());
    assert.throws(() => new Accelerometer().setRequestedUpdateInterval(-1));

    let update, removed, received, disposed = false;
    Object.defineProperty(globalThis, "navigator", {configurable:true, value:{geolocation:{
        watchPosition(cb) { update = cb; return 42; }, clearWatch(id) { removed = id; },
    }}});
    const geo = new Geolocation(), onPosition = event => { received = event; };
    geo.setRequestedUpdateInterval(500);
    geo.addEventListener("update", onPosition);
    update({coords:{latitude:10,longitude:20},timestamp:123});
    assert(!geo.muted);
    assert.deepEqual(received.args.slice(2,4), [10,20]);
    geo.removeEventListener("update", onPosition);
    assert.equal(removed, 42);
    host.snapshot = () => ({
        width:1, height:1, canvas:{toDataURL:() => "data:image/png;base64,abc"},
        context:{getImageData:() => ({data:new Uint8Array(4)})},
        dispose() { disposed = true; },
    });
    const capture = new StageCapture();
    capture.addEventListener("capture", event => { received = event; });
    capture.capturePTS = 54.5;
    capture.capture("current");
    assert(disposed);
    assert.equal(received.kind, "StageCaptureEvent");
    assert.equal(received.args[3], 0x2144df1c);
    assert.equal(received.args[4], 54.5);
    console.log("Web services: AMF, memory, worker synchronization, clipboard, diagnostics, adapters and capture passed");
}
