#pragma once

#include <string_view>

namespace flash::web
{
inline constexpr std::string_view groups_runtime = R"JS(const encoder = new TextEncoder();
const hex = data => Array.from(data, n => n.toString(16).padStart(2, "0")).join("");
const unhex = value => {
    if (!/^(?:[0-9a-f]{2})*$/i.test(value)) throw new TypeError("Hexadécimal invalide.");
    return Uint8Array.from(value.match(/../g) ?? [], byte => parseInt(byte, 16));
};
const random = length => hex(crypto.getRandomValues(new Uint8Array(length)));
const utf8 = text => hex(encoder.encode(String(text)));

// GroupSpecifier and peer addresses require a synchronous SHA-256 digest.
const K = new Uint32Array([
    0x428a2f98,0x71374491,0xb5c0fbcf,0xe9b5dba5,0x3956c25b,0x59f111f1,0x923f82a4,0xab1c5ed5,
    0xd807aa98,0x12835b01,0x243185be,0x550c7dc3,0x72be5d74,0x80deb1fe,0x9bdc06a7,0xc19bf174,
    0xe49b69c1,0xefbe4786,0x0fc19dc6,0x240ca1cc,0x2de92c6f,0x4a7484aa,0x5cb0a9dc,0x76f988da,
    0x983e5152,0xa831c66d,0xb00327c8,0xbf597fc7,0xc6e00bf3,0xd5a79147,0x06ca6351,0x14292967,
    0x27b70a85,0x2e1b2138,0x4d2c6dfc,0x53380d13,0x650a7354,0x766a0abb,0x81c2c92e,0x92722c85,
    0xa2bfe8a1,0xa81a664b,0xc24b8b70,0xc76c51a3,0xd192e819,0xd6990624,0xf40e3585,0x106aa070,
    0x19a4c116,0x1e376c08,0x2748774c,0x34b0bcb5,0x391c0cb3,0x4ed8aa4a,0x5b9cca4f,0x682e6ff3,
    0x748f82ee,0x78a5636f,0x84c87814,0x8cc70208,0x90befffa,0xa4506ceb,0xbef9a3f7,0xc67178f2,
]);
const rotr = (x, n) => (x >>> n) | (x << (32 - n));
export function sha256(bytes) {
    const state = new Uint32Array([0x6a09e667,0xbb67ae85,0x3c6ef372,0xa54ff53a,0x510e527f,0x9b05688c,0x1f83d9ab,0x5be0cd19]);
    const buf = new Uint8Array(Math.ceil((bytes.length + 9) / 64) * 64);
    const data = new DataView(buf.buffer), words = new Uint32Array(64);
    buf.set(bytes); buf[bytes.length] = 128;
    data.setBigUint64(buf.length - 8, BigInt(bytes.length) * 8n);
    for (let offset = 0; offset < buf.length; offset += 64) {
        let [a,b,c,d,e,f,g,h] = state;
        for (let i = 0; i < 64; ++i) {
            if (i < 16) words[i] = data.getUint32(offset + 4*i);
            else {
                const x = words[i-15], y = words[i-2];
                words[i] = words[i-16] + (rotr(x,7)^rotr(x,18)^(x>>>3)) + words[i-7] + (rotr(y,17)^rotr(y,19)^(y>>>10));
            }
            const t = h + (rotr(e,6)^rotr(e,11)^rotr(e,25)) + ((e&f)^(~e&g)) + K[i] + words[i];
            const m = (rotr(a,2)^rotr(a,13)^rotr(a,22)) + ((a&b)^(a&c)^(b&c));
            h=g; g=f; f=e; e=(d+t)|0; d=c; c=b; b=a; a=(t+m)|0;
        }
        const block = [a,b,c,d,e,f,g,h];
        for (let i = 0; i < 8; ++i) state[i] += block[i];
    }
    return Array.from(state, x => x.toString(16).padStart(8,"0")).join("");
}

function vlu(n) {
    const bytes = [n & 127];
    while ((n >>>= 7)) bytes.unshift(128 | (n & 127));
    return hex(bytes);
}
function option(id, data) {
    const body = vlu(id) + data;
    return vlu(body.length / 2) + body;
}
function ip(address) {
    if (address.includes(":")) {
        const canonical = new URL("http://[" + address + "]/").hostname.slice(1,-1);
        const [left,right] = canonical.split("::").map(x => x ? x.split(":") : []);
        const words = right ? left.concat(Array(8-left.length-right.length).fill("0"),right) : left;
        return words.map(word => word.padStart(4,"0")).join("");
    }
    const parts = address.split(".");
    if (parts.length !== 4 || parts.some(p => !/^\d{1,3}$/.test(p) || Number(p)>255)) throw new TypeError("Adresse IPv4 invalide.");
    return hex(parts.map(Number));
}
const flags = {routingEnabled:0, multicastEnabled:1, objectReplicationEnabled:2, postingEnabled:3,
    serverChannelEnabled:12, peerToPeerDisabled:13, ipMulticastMemberUpdatesEnabled:27};
const flagState = new WeakMap();
export class GroupSpecifier {
    #tag; #unique = ""; #addresses = ""; #peers = ""; #min = 2;
    #publish = ""; #posting = ""; #publishHash = ""; #postingHash = "";
    constructor(name) {
        if (name == null || !String(name)) throw new TypeError("Nom de groupe vide.");
        this.#tag = option(14, utf8(name));
        flagState.set(this, new Set());
    }
    static get maxSupportedGroupspecVersion() { return 2; }
    get minGroupspecVersion() { return this.#min; }
    set minGroupspecVersion(value) { this.#min = Math.max(1, value | 0); }
    makeUnique() { this.#unique = option(14,random(32)); }
    static encodeBootstrapPeerIDSpec(id) { return option(11, hex(unhex(String(id)))); }
    static encodeIPMulticastAddressSpec(address, port = null, source = null) {
        const match = /^(?:\[([^\]]+)\]|([^:]+))(?::(\d+))?$/.exec(String(address));
        const dest = ip(match ? match[1] ?? match[2] : address);
        const n = Number(port ?? match?.[3] ?? 0);
        if (!Number.isInteger(n) || n < 0 || n > 65535) throw new RangeError("Port invalide.");
        const from = source ? ip(String(source)) : "";
        if (from && from.length !== dest.length) throw new TypeError("Familles IP différentes.");
        return option(10, dest + n.toString(16).padStart(4,"0") + from);
    }
    static encodePublishAuthorization(value) { return option(21, utf8(value)); }
    static encodePostingAuthorization(value) { return option(23, utf8(value)); }
    setPublishPassword(value = null, salt = null) {
        this.#publish = value == null ? "" : GroupSpecifier.encodePublishAuthorization(value);
        this.#publishHash = value == null ? "" : option(5, utf8(salt ?? "") + sha256(encoder.encode((salt ?? "") + value)));
    }
    setPostingPassword(value = null, salt = null) {
        this.#posting = value == null ? "" : GroupSpecifier.encodePostingAuthorization(value);
        this.#postingHash = value == null ? "" : option(7, utf8(salt ?? "") + sha256(encoder.encode((salt ?? "") + value)));
    }
    addBootstrapPeer(id) { this.#peers += GroupSpecifier.encodeBootstrapPeerIDSpec(id); }
    addIPMulticastAddress(...args) { this.#addresses += GroupSpecifier.encodeIPMulticastAddressSpec(...args); }
    authorizations() { return this.#publish + this.#posting; }
    groupspecWithoutAuthorizations() {
        const code = id => flagState.get(this).has(id) ? option(id,"") : "";
        return "G:" + (this.#min > 1 ? option(127,vlu(this.#min)) : "") + code(0)+code(1)+code(2)+code(3) +
            this.#publishHash + this.#postingHash + code(12) + code(13) + this.#tag + this.#unique + code(27) +
            "00" + this.#addresses + this.#peers;
    }
    groupspecWithAuthorizations() { return this.groupspecWithoutAuthorizations() + this.authorizations(); }
    toString() { return this.groupspecWithAuthorizations(); }
}
for (const [name,id] of Object.entries(flags)) Object.defineProperty(GroupSpecifier.prototype, name, {
    get() { return flagState.get(this).has(id); },
    set(value) { const state = flagState.get(this); if (value) state.add(id); else state.delete(id); },
});

const groupFields = ["postingSendData","postingSendControl","postingReceiveData","postingReceiveControl",
    "routingSend","routingReceive","objectReplicationSend","objectReplicationReceive"].map(key => key + "BytesPerSecond");
const streamFields = ["sendDataBytesPerSecond","sendControlBytesPerSecond","receiveDataBytesPerSecond","receiveControlBytesPerSecond",
    "bytesPushedToPeers","fragmentsPushedToPeers","bytesRequestedByPeers","fragmentsRequestedByPeers",
    "bytesPushedFromPeers","fragmentsPushedFromPeers","bytesRequestedFromPeers","fragmentsRequestedFromPeers",
    "sendControlBytesPerSecondToServer","receiveDataBytesPerSecondFromServer","bytesReceivedFromServer","fragmentsReceivedFromServer",
    "receiveDataBytesPerSecondFromIPMulticast","bytesReceivedFromIPMulticast","fragmentsReceivedFromIPMulticast"];
function statistics(name, keys) {
    const values = new WeakMap();
    class Info {
        constructor(...args) { values.set(this,keys.map((key,i) => Number(args[i] ?? 0))); }
        toString() { return "[" + name + " " + keys.map(key => key + "=" + this[key]).join(" ") + "]"; }
    }
    keys.forEach((key,i) => Object.defineProperty(Info.prototype,key,{get() { return values.get(this)[i]; }}));
    return Info;
}
export const NetGroupInfo = statistics("NetGroupInfo",groupFields);
export const NetStreamMulticastInfo = statistics("NetStreamMulticastInfo",streamFields);
export const streamInfo = stats => new NetStreamMulticastInfo(...streamFields.map(key => stats[key]));

function options(spec) {
    if (!spec.startsWith("G:")) throw new TypeError("Descripteur de groupe invalide.");
    const bytes = unhex(spec.slice(2)), groups = new Map(), extra = new Map();
    let i = 0, end = 0, target = groups;
    function number() {
        let value = 0;
        do {
            if (i >= bytes.length || value > 0xffffff) throw new RangeError("Option de groupe tronquée.");
            value = value * 128 + (bytes[i] & 127);
        } while (bytes[i++] & 128);
        return value;
    }
    while (i < bytes.length) {
        const count = number();
        if (!count) { end = i; target = extra; continue; }
        const next = i + count, key = number();
        if (i > next || next > bytes.length) throw new RangeError("Option de groupe invalide.");
        target.set(key,hex(bytes.subarray(i,next)));
        i = next;
    }
    if (!end || !groups.has(14)) throw new Error("Groupe absent.");
    const hash = groups.get(7), auth = extra.get(23);
    const authorized = hash == null || (auth != null && hash.length >= 64 &&
        sha256(unhex(hash.slice(0,-64) + auth)) === hash.slice(-64));
    return {id:sha256(bytes.subarray(0,end)), flags:groups, authorized};
}

// Sorted, disjoint inclusive ranges. Large replication advertisements never expand into per-index arrays.
function range(list, start, end, add) {
    if (!Number.isSafeInteger(start) || !Number.isSafeInteger(end) || start < 0 || start > end)
        throw new RangeError("Intervalle de réplication invalide.");
    const out = [];
    for (const [a,b] of list) {
        if (b < start-1 || a > end+1) out.push([a,b]);
        else if (add) { start = Math.min(start,a); end = Math.max(end,b); }
        else {
            if (a < start) out.push([a,start-1]);
            if (b > end) out.push([end+1,b]);
        }
    }
    if (add) out.push([start,end]);
    return out.sort((a,b) => a[0]-b[0]);
}
const groupAddress = peer => sha256(unhex(peer));
const modulus = 1n << 256n;
const distance = (a,b) => (BigInt("0x"+b) - BigInt("0x"+a) + modulus) % modulus;
const midpoint = (a,b) => ((BigInt("0x"+a)+distance(a,b)/2n)%modulus).toString(16).padStart(64,"0");
export function netGroupClass({dispatcher, emit, tag, connect, pack, unpack}) {
    return class NetGroup {
        #spec; #id; #address; #channel; #transport; #members = new Map(); #requests = new Map();
        #have = []; #want = []; #mode = "nearest"; #strategy = "lowestFirst"; #sequence = 0;
        #waiting = null; #rates = []; #timer; #close = () => this.close();
        constructor(connection, spec) {
            const transport = connect(connection);
            if (!transport?.peer || !connection.connected) throw new Error("Connexion pair à pair requise.");
)JS" R"JS(            Object.assign(this,dispatcher(this));
            this.bindView(this);
            this.#transport = transport;
            this.#id = transport.peer;
            this.#address = groupAddress(this.#id);
            this.#spec = options(String(spec));
            if (!this.#spec.flags.has(13)) {
                this.#channel = new BroadcastChannel("flashstudio:group:" + this.#spec.id);
                this.#channel.onmessage = event => this.#receive(event.data);
                this.#timer = setInterval(() => {
                    for (const [id, member] of this.#members)
                        if (Date.now() - member.time > 60000) this.#forget(id);
                    this.#send("hello", {have:this.#have});
                },20000);
            }
            transport.streams.add(this.#close);
            queueMicrotask(() => {
                if (!this.#transport) return;
                this.#status("Connect.Success");
                this.#send("hello", {have:this.#have});
            });
        }
        #status(code, detail = {}) { emit(this,"netStatus",{info:{level:"status",code:"NetGroup."+code,...detail}}); }
        #measure(key, count) {
            const sec = Math.floor(performance.now()/1000);
            if (this.#rates[0] !== sec) this.#rates = [sec,Array(8).fill(0)];
            this.#rates[1][key] += count;
        }
        #send(kind, fields, to = null) {
            if (!this.#channel) return "no route";
            const size = fields.payload?.length ?? 0;
            this.#measure(kind === "post" ? 0 : kind === "message" ? 4 : kind === "object" ? 6 : 1, size || 32);
            this.#channel.postMessage({kind, id:this.#id, to, ...fields});
            return "sent";
        }
        #forget(id) {
            if (!this.#members.delete(id)) return;
            if (this.#waiting?.id === id) this.#waiting = null;
            this.#status("Neighbor.Disconnect", {peerID:id});
            this.#match();
        }
        #receive(packet) {
            const {id, to, kind, index, request, payload} = packet ?? {};
            if (!this.#transport || (to && to !== this.#id) || id === this.#id || !/^[0-9a-f]{64}$/.test(id)) return;
            if (kind === "bye") return this.#forget(id);
            if (!this.#members.has(id)) {
                if (this.#members.size >= this.#transport.maxPeers) return;
                this.#members.set(id,{address:groupAddress(id),have:[]});
                this.#status("Neighbor.Connect",{peerID:id});
            }
            const member = this.#members.get(id);
            member.time = Date.now();
            this.#measure(kind === "post" ? 2 : kind === "message" ? 5 : kind === "object" ? 7 : 3, payload?.length || 32);
            switch (kind) {
            case "hello": this.#send("offer",{have:this.#have},id); // also process their advertised ranges
            case "offer":
                if (Array.isArray(packet.have)) member.have = packet.have;
                this.#match();
                break;
            case "post":
                if (this.#spec.flags.has(3)) this.#status("Posting.Notify",{message:unpack(payload),messageID:packet.messageID,from:id});
                break;
            case "message":
                if (this.#spec.flags.has(0) && (!packet.address || this.#mode !== "exact" || packet.address === this.#address))
                    this.#status("SendTo.Notify",{message:unpack(payload),from:id});
                break;
            case "request": {
                if (!this.#have.some(([a,b]) => a <= index && index <= b) || this.#requests.size >= 256) return;
                const requestID = ++this.#sequence;
                this.#requests.set(requestID,{id,index,request});
                this.#status("Replication.Request",{index,requestID});
                break;
            }
            case "object": case "deny":
                if (this.#waiting?.id !== id || this.#waiting.request !== request || this.#waiting.index !== index) return;
                this.#waiting = null;
                if (kind === "object") {
                    this.#want = range(this.#want,index,index,false);
                    this.#status("Replication.Fetch.Result",{index,object:unpack(payload)});
                } else {
                    member.have = range(member.have,index,index,false);
                    this.#status("Replication.Fetch.Failed",{index});
                }
                this.#match();
            }
        }
        #match() {
            if (this.#waiting || !this.#spec.flags.has(2)) return;
            let chosen, best = Infinity;
            for (const [lo,hi] of this.#want) for (const [id,peer] of this.#members)
                for (const [a,b] of peer.have) {
                    const index = Math.max(lo,a);
                    if (index > Math.min(hi,b)) continue;
                    const score = this.#strategy === "lowestFirst" ? index :
                        Array.from(this.#members.values()).filter(p => p.have.some(([x,y]) => x<=index && index<=y)).length;
                    if (score < best) { best = score; chosen = {id,index}; }
                }
            if (chosen) {
                this.#waiting = {...chosen,request:++this.#sequence};
                this.#send("request",{index:chosen.index,request:this.#sequence},chosen.id);
            }
        }
        #answer(requestID, kind, payload) {
            const entry = this.#requests.get(requestID);
            if (!entry) throw new RangeError("Demande inconnue.");
            this.#requests.delete(requestID);
            this.#send(kind,{index:entry.index,request:entry.request,payload},entry.id);
        }
        addHaveObjects(a,b) { this.#have = range(this.#have,a,b,true); this.#send("offer",{have:this.#have}); }
        removeHaveObjects(a,b) { this.#have = range(this.#have,a,b,false); this.#send("offer",{have:this.#have}); }
        addWantObjects(a,b) { this.#want = range(this.#want,a,b,true); this.#match(); }
        removeWantObjects(a,b) {
            this.#want = range(this.#want,a,b,false);
            if (a <= this.#waiting?.index && this.#waiting.index <= b) this.#waiting = null;
            this.#match();
        }
        writeRequestedObject(request,object) { this.#answer(request,"object",pack(object)); }
        denyRequestedObject(request) { this.#answer(request,"deny"); }
        convertPeerIDToGroupAddress(id) { return groupAddress(id); }
        get neighborCount() { return this.#members.size; }
        get estimatedMemberCount() { return this.#members.size + Number(Boolean(this.#transport)); }
        get info() { return tag(new NetGroupInfo(...(this.#rates[0] === Math.floor(performance.now()/1000) ? this.#rates[1] : [])),"NetGroupInfo"); }
        get replicationStrategy() { return this.#strategy; }
        set replicationStrategy(v) {
            if (!["lowestFirst","rarestFirst"].includes(v)) throw new TypeError("Stratégie de réplication inconnue.");
            this.#strategy = v;
        }
        get receiveMode() { return this.#mode; }
        set receiveMode(v) {
            if (!["exact","nearest"].includes(v)) throw new TypeError("Mode de réception inconnu.");
            this.#mode = v;
        }
        #neighbor(direction) {
            const list = [...this.#members].sort((a,b) => a[1].address.localeCompare(b[1].address));
            if (direction === "nextIncreasing") return list.find(([,p]) => p.address > this.#address) ?? list[0];
            return list.reverse().find(([,p]) => p.address < this.#address) ?? list[0];
        }
        get localCoverageFrom() { return this.neighborCount ? midpoint(this.#neighbor("nextDecreasing")[1].address,this.#address) : "0".repeat(64); }
        get localCoverageTo() { return this.neighborCount ? midpoint(this.#address,this.#neighbor("nextIncreasing")[1].address) : "f".repeat(64); }
        addMemberHint(id) { return this.addNeighbor(id); }
        addNeighbor(id) {
            if (!/^[\da-f]{64}$/i.test(id) || id === this.#id || !this.#channel) return false;
            this.#send("hello",{have:this.#have},id);
            return true;
        }
        post(message) {
            if (!this.#transport || !this.#spec.flags.has(3) || !this.#spec.authorized) return null;
            const messageID = random(32);
            return this.#send("post",{payload:pack(message),messageID}) === "sent" ? messageID : null;
        }
        #route(message, id, address) {
            if (!this.#spec.flags.has(0)) return "error";
            if (!this.neighborCount || id === undefined) return "no route";
            return this.#send("message",{payload:pack(message),address},id);
        }
        sendToAllNeighbors(message) { return this.#route(message,null); }
        sendToNeighbor(message, mode) { return this.#route(message,this.#neighbor(mode)?.[0]); }
        sendToNearest(message, address) {
            if (!/^[a-f0-9]{64}$/i.test(address)) return "error";
            let nearest, minimum = modulus;
            for (const [id,p] of this.#members) {
                const d = distance(p.address,address);
                const score = d < modulus-d ? d : modulus-d;
                if (score < minimum) { minimum = score; nearest = id; }
            }
            return this.#route(message,nearest,address.toLowerCase());
        }
        close() {
            if (!this.#transport) return;
            clearInterval(this.#timer);
            this.#send("bye",{});
            this.#channel?.close(); this.#channel = null;
            this.#members.clear(); this.#requests.clear();
            this.#transport.streams.delete(this.#close);
            this.#transport = this.#waiting = null;
            this.#status("Connect.Closed");
        }
    };
}

)JS" R"JS(
// Direct NetStream data channels use the same origin boundary as NetGroup.
// A subscriber must be accepted before its client can receive AMF messages.
export function peerStream({transport, name, target, onJoin, onData, onStatus, onLeave}) {
    const publishing = target == null, me = transport.peer;
    const channel = new BroadcastChannel("flashstudio:stream:" + JSON.stringify([target ?? me, name]));
    const peers = new Set(), statistics = {bytesPushedToPeers:0,fragmentsPushedToPeers:0,bytesPushedFromPeers:0,fragmentsPushedFromPeers:0};
    let sent = 0, received = 0, second = -1;
    const tick = () => {
        const sec = Math.floor(performance.now()/1000);
        if (second !== sec) { second = sec; sent = received = 0; }
    };
    const send = (kind,to,payload) => channel.postMessage({kind,from:me,to,payload});
    channel.onmessage = ({data}) => {
        const {from,kind,to,payload} = data ?? {};
        if ((to && to !== me) || from === me || !/^[a-f0-9]{64}$/.test(from)) return;
        if (kind === "bye") {
            if (peers.delete(from)) {
                onLeave(from);
                onStatus(publishing ? "Connect.Closed" : "Play.UnpublishNotify");
            }
        } else if (publishing && kind === "join") {
            if (!peers.has(from)) {
                if (peers.size >= transport.maxPeers || !onJoin(from)) return send("reject",from);
                peers.add(from);
            }
            send("accept",from);
        } else if (!publishing && from === target) {
            if (kind === "offer") send("join",target);
            if (kind === "reject") onStatus("Play.Failed","error");
            if (kind === "accept" && !peers.has(from)) { peers.add(from); onStatus("Play.Start"); }
            if (kind === "data" && peers.has(from) && payload instanceof Uint8Array) {
                tick(); received += payload.length;
                statistics.bytesPushedFromPeers += payload.length; statistics.fragmentsPushedFromPeers++;
                onData(payload);
            }
        }
    };
    send(publishing ? "offer" : "join",target);
    return {
        publishing,
        info() { tick(); return {...statistics,sendDataBytesPerSecond:sent,receiveDataBytesPerSecond:received}; },
        send(payload) {
            if (!publishing) throw new Error("Canal non publié.");
            tick();
            for (const to of peers) {
                send("data",to,payload);
                sent += payload.length;
                statistics.bytesPushedToPeers += payload.length; statistics.fragmentsPushedToPeers++;
            }
        },
        close() {
            send("bye",target);
            for (const key of peers) onLeave(key);
            peers.clear(); channel.close();
        }
    };
}
)JS";
}
