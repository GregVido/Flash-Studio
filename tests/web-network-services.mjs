import assert from "node:assert/strict";
import {resolve} from "node:path";
import {pathToFileURL} from "node:url";
import {rootCertificates} from "node:tls";
import {X509Certificate as Certificate, createHash} from "node:crypto";

const load = name => import(pathToFileURL(resolve(process.argv[2], "__flashstudio", name)));
const {networkPlatform,networkHost} = await load("browser-platform.js");
const {mediaAdapters,ByteArray,ObjectEncoding,URLRequest,recordResponseUrl} = await load("media.js");
const {sha256} = await load("groups.js");
globalThis.location = new URL("https://example.invalid/");
function dispatcher() {
    const target = new EventTarget();
    return {
        bindView() {},
        addEventListener:target.addEventListener.bind(target),
        removeEventListener:target.removeEventListener.bind(target),
        dispatchEvent:target.dispatchEvent.bind(target)
    };
}
const host = {dispatcher, tag:value=>value, resolve:path=>new URL(path,location),
    emit:(value,type,fields)=>value.dispatchEvent(Object.assign(new Event(type),fields)),
    rtmpSessionEndpoint:()=>null};
const media = host.media = mediaAdapters(host);
{
    // Independent movie contexts share the same origin's lease.
    const {as3Errors} = await load("builtins.js");
    const leases = new Map();
    const storage = Object.getOwnPropertyDescriptor(globalThis, "localStorage");
    Object.defineProperty(globalThis, "localStorage", {configurable: true, value: {
        getItem: key => leases.get(key), setItem: (key, value) => leases.set(key, value), removeItem: key => leases.delete(key),
    }});
    globalThis.window = new EventTarget();
    const receiver = media.localConnection(), sender = mediaAdapters(host).localConnection();
    const address = "local-test-" + crypto.randomUUID();
    const busy = error => error instanceof as3Errors.ArgumentError && error.errorID === 2082;
    try {
        assert.throws(() => sender.connect(null), {name:"TypeError", errorID:2007});
        assert.throws(() => sender.connect(""), {name:"ArgumentError", errorID:2085});
        assert.throws(() => sender.connect("bad:name"), {name:"ArgumentError", errorID:2004});
        assert.throws(() => sender.close(), {name:"ArgumentError", errorID:2083});
        receiver.connect(address);
        assert.throws(() => receiver.connect(address + "-other"), busy);
        assert.throws(() => media.localConnection().connect(address), busy);
        assert.throws(() => sender.connect(address), busy);
        let received;
        receiver.client = {ping: value => { received = value; receiver.close(); }};
        const status = event(sender, "status");
        sender.send(address, "ping", 42);
        assert.equal((await status).level, "status");
        assert.equal(received, 42);
        sender.connect(address);
    } finally {
        window.dispatchEvent(new Event("pagehide"));
        delete globalThis.window;
        if (storage) Object.defineProperty(globalThis, "localStorage", storage);
        else delete globalThis.localStorage;
    }
    assert.equal(leases.size, 0);
}
const groups = networkPlatform(host);
const {GroupSpecifier,NetGroup} = groups["flash.net"];
const {AuthorizedFeaturesLoader,SystemUpdater} = groups["flash.system"];
const {X509Certificate} = groups["flash.security"];

function event(view, type, code) {
    return new Promise((resolve,reject)=>{
        const id = setTimeout(()=>reject(new Error("Missing "+(code??type))),3000);
        const handle = item => {
            if (code && item.info?.code !== "NetGroup."+code) return;
            clearTimeout(id);
            view.removeEventListener(type,handle);
            resolve(item.info ?? item);
        };
        view.addEventListener(type,handle);
    });
}
const pair = [media.netConnection(), media.netConnection()];
for (const connection of pair) connection.connect("rtmfp:");
const spec = new GroupSpecifier("message-test");
spec.minGroupspecVersion = 1;
spec.makeUnique();
spec.postingEnabled = spec.routingEnabled = spec.objectReplicationEnabled = true;
spec.setPostingPassword("clé","é");
const [a,b] = pair.map((connection,i)=>new NetGroup(connection,
    i===0 ? spec.groupspecWithAuthorizations() : spec.groupspecWithoutAuthorizations()));
try {
    await Promise.all([a,b].map(group=>event(group,"netStatus","Neighbor.Connect")));
    assert.equal(a.neighborCount,1);
    assert.equal(b.post(42),null);
    const notified = event(b,"netStatus","Posting.Notify");
    const payload = {index:5,text:"héllo"};
    const post = a.post(payload);
    payload.index = 4;
    const message = await notified;
    assert.equal(message.messageID,post);
    assert.equal(message.message.index,5);
    assert.equal(message.message.text,"héllo");
    const routed = event(a,"netStatus","SendTo.Notify");
    assert.equal(b.sendToNearest("route",a.convertPeerIDToGroupAddress(pair[0].nearID)),"sent");
    assert.equal((await routed).message,"route");
    const request = event(a,"netStatus","Replication.Request");
    a.addHaveObjects(2,8);
    b.addWantObjects(5,5);
    const fetch = await request;
    assert.equal(fetch.index,5);
    const reply = event(b,"netStatus","Replication.Fetch.Result");
    a.writeRequestedObject(fetch.requestID,"replica");
    assert.equal((await reply).object,"replica");
    globalThis.document = {createElement:()=>({style:{}})};
    const publisher = media.netStream(pair[0],"directConnections");
    const viewer = media.netStream(pair[1],pair[0].nearID);
    const started = new Promise((resolve,reject)=>{
        const id = setTimeout(()=>reject(new Error("No peer stream")),3000);
        viewer.addEventListener("netStatus",e=>{
            if (e.info.code === "NetStream.Play.Start") { clearTimeout(id); resolve(); }
        });
    });
    publisher.publish("test");
    viewer.play("test");
    await started;
    assert.equal(publisher.peerStreams.length,1);
    const value = new Promise((resolve,reject)=>{
        const id = setTimeout(()=>reject(new Error("No peer message")),3000);
        viewer.client = {sample:v=>{clearTimeout(id); resolve(v);}};
    });
    publisher.send("sample",{n:33});
    assert.equal((await value).n,33);
    assert.equal(viewer.multicastInfo.fragmentsPushedFromPeers,1);
    assert.equal(publisher.multicastInfo.bytesPushedToPeers,viewer.multicastInfo.bytesPushedFromPeers);
    viewer.close();
    publisher.close();
    const bye = event(a,"netStatus","Neighbor.Disconnect");
    b.close();
    await bye;
    assert.equal(a.neighborCount,0);
} finally {
    a.close(); b.close(); pair.forEach(connection=>connection.close());
}
const digest = new URLRequest("assets/clip.swf");
digest.digest = "ab".repeat(32);
assert.equal(digest.digest,"AB".repeat(32));
assert.throws(()=>{digest.digest="abc";});
assert.equal(media.requestOptions(digest)[1].integrity,"sha256-"+Buffer.from(digest.digest,"hex").toString("base64"));
const redirect = new URLRequest("https://old.invalid/changed");
const destination = new URLRequest("https://old.invalid/another/item?n=1");
recordResponseUrl(redirect,{url:"https://cdn.invalid/path/asset"});
destination.useRedirectedURL(redirect);
assert.equal(destination.url,"https://cdn.invalid/another/item?n=1");
destination.useRedirectedURL(redirect,true,/path/,"new");
assert.equal(destination.url,"https://cdn.invalid/new/asset");

const problems = [];
const plain = mediaAdapters({...host,socketEndpoint:()=>"ws://example.invalid/",problem:error=>problems.push(error)});
const {SecureSocket} = networkPlatform({...host,media:plain})["flash.net"];
const socket = new SecureSocket();
const blocked = event(socket,"securityError");
socket.connect("example.invalid",443);
assert.match((await blocked).text,/WSS/);
assert.equal(problems.length,1);
assert.equal(socket.serverCertificate,null);

const {FileReferenceList} = groups["flash.net"];
const files = new FileReferenceList();
assert.equal(files.fileList,null);
globalThis.document = {createElement:()=>({
    click() {
        assert.ok(this.multiple);
        assert.equal(this.accept,".gif,.png");
        this.files = [new File(["abc"],"a.gif"),new File(["x"],"b.png")];
        this.onchange();
    }
})};
const selection = event(files,"select");
assert.ok(files.browse([{extension:"*.gif;*.png"}]));
await selection;
assert.deepEqual(files.fileList.map(file=>file.name),["a.gif","b.png"]);
files.fileList.pop();
assert.equal(files.fileList.length,2);

let output;
try {
    ObjectEncoding.dynamicPropertyWriter = {writeDynamicProperties(obj,writer) {
        output = writer;
        writer.writeDynamicProperty("newKey",obj.original);
    }};
    const bytes = new ByteArray();
    bytes.writeObject({original:44,skip:9});
    bytes.position = 0;
    const decoded = bytes.readObject();
    assert.equal(decoded.newKey,44);
    assert.equal(decoded.skip,undefined);
    assert.throws(()=>output.writeDynamicProperty("late",4));
} finally { ObjectEncoding.dynamicPropertyWriter = null; }
for (const pem of rootCertificates.slice(0,5)) {
    const expected = new Certificate(pem);
    const cert = new X509Certificate(new ByteArray(expected.raw));
    assert.equal(cert.serialNumber.replace(/^00/,"").toLowerCase(),expected.serialNumber.replace(/^00/,"").toLowerCase());
    assert.equal(cert.validNotBefore.time,Date.parse(expected.validFrom));
    assert.equal(cert.validNotAfter.time,Date.parse(expected.validTo));
    assert.equal(sha256(expected.raw),createHash("sha256").update(expected.raw).digest("hex"));
}
assert.throws(()=>new X509Certificate(new ByteArray(Uint8Array.of(48,127))));
const auth = new AuthorizedFeaturesLoader();
const denied = event(auth,"securityError");
auth.loadAuthorizedFeatures();
await denied;
assert.equal(auth.authorizedFeatures,null);
networkHost.authorize = data => data[0]===12 && {enable: key=>key==="diskCache"};
const granted = event(auth,"complete");
auth.loadAuthorizedFeaturesFromData(new ByteArray(Uint8Array.of(12)));
await granted;
assert.equal(auth.authorizedFeatures.enableDiskCache({}),true);
assert.equal(auth.authorizedFeatures.enableHLSPlayback({}),false);
networkHost.authorize = null;
const update = new SystemUpdater();
networkHost.updater = (name,signal) => { assert.equal(name,"system"); assert.equal(signal.aborted,false); };
const completed = event(update,"complete");
update.update("system");
await completed;
networkHost.updater = null;
console.log("Network services: LocalConnection, AMF3, peer routing, replication, certificates and host permissions passed");
