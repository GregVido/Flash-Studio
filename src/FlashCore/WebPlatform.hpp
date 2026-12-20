#pragma once

#include <string_view>

namespace flash::web
{
inline constexpr std::string_view platform_runtime = R"JS(import { GroupSpecifier, NetGroupInfo, NetStreamMulticastInfo, netGroupClass, sha256 } from "./groups.js";
import { ByteArray } from "./media.js";
import { as3Errors, as3Date } from "./builtins.js";
import { workerClasses } from "./workers.js";

export const networkHost = Object.seal({installer:null, authorize:null, updater:null, certificates:null, clearVouchers:null, licenses:null});
const utf8 = new TextEncoder();
const hex = data => Array.from(data,n => n.toString(16).padStart(2,"0")).join("");
const directoryNames = {3:"commonName",6:"countryName",7:"localityName",8:"stateOrProvinceName",10:"organizationName",11:"organizationalUnitName"};
const directoryLabels = {3:"CN",6:"C",7:"L",8:"ST",10:"O",11:"OU"};

// Read certificate display fields only. Trust and peer authentication belong to the TLS transport.
function der(source) {
    let pos = 0;
    function next() {
        const start = pos, type = source[pos++];
        let length = source[pos++];
        if (length & 128) {
            let count = length & 127;
            if (!count || count > 4 || pos + count > source.length) throw new RangeError("Longueur DER invalide.");
            length = 0;
            while (count--) length = length * 256 + source[pos++];
        }
        if (!Number.isFinite(length) || pos + length > source.length) throw new RangeError("Certificat tronqué.");
        const content = source.subarray(pos,pos + length);
        pos += length;
        return {type, content, raw:source.subarray(start,pos)};
    }
    const items = [];
    while (pos < source.length) {
        if (items.length >= 2048) throw new RangeError("Trop de champs DER.");
        items.push(next());
    }
    return items;
}
function oid(bytes) {
    const parts = [];
    let v = 0;
    for (const n of bytes) {
        v = v*128 + (n & 127);
        if (n < 128) {
            if (!parts.length) { const head = Math.min(2,Math.floor(v/40)); parts.push(head); v -= head*40; }
            parts.push(v); v=0;
        }
    }
    return parts.join(".");
}
function date(node) {
    let text = new TextDecoder().decode(node.content);
    if (node.type === 23) text = (Number(text.slice(0,2)) >= 50 ? "19" : "20") + text;
    if (!/^\d{14}Z$/.test(text)) throw new TypeError("Date DER invalide.");
    const nums = text.slice(4,14).match(/../g).map(Number);
    --nums[0];
    return new as3Date(Date.UTC(Number(text.slice(0,4)),...nums));
}
class X500DistinguishedName {
    #values = {};
    constructor(content = new Uint8Array()) {
        for (const set of der(content)) for (const field of der(set.content)) {
            const [key,value] = der(field.content);
            const id = oid(key.content).split(".");
            if (id.length !== 4 || id.slice(0,3).join(".") !== "2.5.4") continue;
            const name = directoryNames[id[3]];
            if (name) this.#values[name] = new TextDecoder(value.type === 30 ? "utf-16be" : "utf-8").decode(value.content);
        }
    }
    get commonName() { return this.#values.commonName ?? null; }
    get countryName() { return this.#values.countryName ?? null; }
    get localityName() { return this.#values.localityName ?? null; }
    get stateOrProvinceName() { return this.#values.stateOrProvinceName ?? null; }
    get organizationName() { return this.#values.organizationName ?? null; }
    get organizationalUnitName() { return this.#values.organizationalUnitName ?? null; }
    toString() { return Object.keys(directoryNames).filter(n => this[directoryNames[n]] != null)
        .map(n => directoryLabels[n]+"="+this[directoryNames[n]]).join(", "); }
}
class X509Certificate {
    #raw; #fields;
    constructor(data) {
        this.#raw = data instanceof ByteArray ? data.bytes() : new Uint8Array(data);
        if (this.#raw.length > 1048576) throw new RangeError("Certificat trop volumineux.");
        const outer = der(this.#raw);
        if (outer.length !== 1 || outer[0].type !== 48) throw new TypeError("Certificat DER attendu.");
        const [body,signature] = der(outer[0].content), fields = der(body.content);
        const version = fields[0].type === 160 ? der(fields.shift().content)[0].content[0]+1 : 1;
        const [serial,,issuer,validity,subject,key,...optional] = fields;
        const [before,after] = der(validity.content), [algorithm,bits] = der(key.content);
        const [sig,params] = der(signature.content);
        const uid = type => { const part = optional.find(item => item.type === type); return part ? hex(part.content.subarray(1)) : null; };
        this.#fields = {version, serial:hex(serial.content), issuer:new X500DistinguishedName(issuer.content),
            subject:new X500DistinguishedName(subject.content), before:date(before), after:date(after),
            algorithm:oid(der(algorithm.content)[0].content), key:hex(bits.content.subarray(1)), sig:oid(sig.content),
            params:params?.raw, issuerID:uid(129), subjectID:uid(130)};
    }
    get version() { return this.#fields.version; }
    get serialNumber() { return this.#fields.serial; }
    get encoded() { return new ByteArray(this.#raw); }
    get issuer() { return this.#fields.issuer; }
    get subject() { return this.#fields.subject; }
    get validNotBefore() { return new as3Date(+this.#fields.before); }
    get validNotAfter() { return new as3Date(+this.#fields.after); }
    get signatureAlgorithmOID() { return this.#fields.sig; }
    get signatureAlgorithmParams() { return this.#fields.params ? new ByteArray(this.#fields.params) : null; }
    get subjectPublicKeyAlgorithmOID() { return this.#fields.algorithm; }
    get subjectPublicKey() { return this.#fields.key; }
    get issuerUniqueID() { return this.#fields.issuerID; }
    get subjectUniqueID() { return this.#fields.subjectID; }
}

export function networkPlatform(host) {
    const {media, dispatcher, emit, tag, notify} = host;
    class Events {
        constructor() { Object.assign(this,dispatcher(this)); this.bindView(this); }
    }
    class FileReferenceList extends Events {
        #files = null;
        get fileList() { return this.#files?.slice() ?? null; }
        browse(filters = null) {
            if (navigator.userActivation && !navigator.userActivation.isActive) return false;
            const input = document.createElement("input");
            input.type = "file"; input.multiple = true;
            input.accept = (filters ?? []).flatMap(f => String(f.extension).split(";"))
                .map(item => item.trim().replace(/^\*/,"")).filter(ext => ext.startsWith(".")).join(",");
            input.onchange = () => {
                this.#files = Array.from(input.files,file => tag(media.fileReference(undefined,file),"FileReference"));
                emit(this,this.#files.length ? "select" : "cancel");
            };
            input.oncancel = () => emit(this,"cancel");
            input.click();
            return true;
        }
    }
    class SecureSocket {
        #open; #certificate = null; #chain = [];
        static get isSupported() { return typeof WebSocket === "function"; }
        constructor() {
            const socket = media.socket(false,true,this);
            this.#open = socket.connect;
            const descriptors = Object.getOwnPropertyDescriptors(socket);
            delete descriptors.connect;
            Object.defineProperties(this,descriptors);
            this.bindView?.(this);
        }
        get serverCertificateStatus() { return this.connected && this.#certificate ? "trusted" : "unknown"; }
        get serverCertificate() { return this.connected ? this.#certificate : null; }
        addBinaryChainBuildingCertificate(bytes, trusted) {
            const certificate = new X509Certificate(bytes);
            if (!networkHost.certificates) throw new as3Errors.SecurityError("Le navigateur gère les autorités TLS.");
            this.#chain.push({certificate,trusted:Boolean(trusted)});
        }
        connect(hostname,port) {
            const raw = networkHost.certificates?.(String(hostname),port,this.#chain);
            this.#certificate = raw ? tag(new X509Certificate(raw),"X509Certificate") : null;
            this.#open(hostname,port);
        }
    }
    class LoaderContext {
        constructor(checkPolicyFile=false,applicationDomain=null,securityDomain=null) {
            Object.assign(this,{checkPolicyFile:Boolean(checkPolicyFile),applicationDomain,securityDomain,allowCodeImport:true,
                requestedContentParent:null,parameters:null,imageDecodingPolicy:"onDemand"});
        }
        get allowLoadBytesCodeExecution() { return this.allowCodeImport; }
        set allowLoadBytesCodeExecution(value) { this.allowCodeImport = Boolean(value); }
    }
    class JPEGLoaderContext extends LoaderContext {
        constructor(deblockingFilter=0, ...args) { super(...args); this.deblockingFilter = Number(deblockingFilter); }
    }
    class SecurityDomain {
        constructor(origin = location.origin) { this.origin = origin; }
        get domainID() { return this.origin; }
        static get currentDomain() { return currentDomain; }
    }
    const currentDomain = tag(new SecurityDomain(),"SecurityDomain");
    class ApplicationInstaller extends Events {
        #args;
        constructor(strings, icon) { super(); this.#args = {strings,icon}; }
        static stringsDigest(strings) { return sha256(utf8.encode(strings.toXMLString())); }
        static iconDigest(icon) { return sha256(icon.bytes()); }
        get isInstalled() { return networkHost.installer?.isInstalled(this.#args) ?? Boolean(globalThis.matchMedia?.("(display-mode: standalone)").matches); }
        install(mode = "install_with_shortcuts") {
            if (!networkHost.installer) throw new as3Errors.SecurityError("Installation non autorisée par l’hôte.");
            return networkHost.installer.install(this.#args,mode);
        }
    }
    const grants = new WeakMap();
    function enable(features, capability, target) {
        return grants.get(features)?.enable?.(capability,target) === true;
    }
    class AuthorizedFeatures {
        createApplicationInstaller(strings, icon) {
            if (!enable(this,"applicationInstaller",{strings,icon})) throw new as3Errors.SecurityError("Installation interdite.");
            return tag(new ApplicationInstaller(strings,icon),"ApplicationInstaller");
        }
        enableDiskCache(stream) { return enable(this,"diskCache",stream); }
        enableHLSPlayback(stream) { return enable(this,"hls",stream); }
        enableAVURLLoader(loader) { return enable(this,"avURLLoader",loader); }
        enableAVURLStream(stream) { return enable(this,"avURLStream",stream); }
        enableAVLoader(loader) { return enable(this,"avLoader",loader); }
        enableMediaPlayerHLSPlayback(player) { return enable(this,"mediaPlayerHLS",player); }
    }
    class AuthorizedFeaturesLoader extends Events {
        #features = null; #generation = 0;
        get authorizedFeatures() { return this.#features; }
        loadAuthorizedFeatures() { this.loadAuthorizedFeaturesFromData(null); }
        loadAuthorizedFeaturesFromData(data, container) {
            const generation = ++this.#generation;
)JS" R"JS(            this.#features = null;
            Promise.resolve().then(() => networkHost.authorize?.(data?.bytes() ?? null,container)).then(token => {
                if (generation !== this.#generation) return;
                if (!token) throw new as3Errors.SecurityError("Aucune autorisation fournie par l’hôte.");
                this.#features = tag(new AuthorizedFeatures(),"AuthorizedFeatures");
                grants.set(this.#features,token);
                emit(this,"complete");
            }).catch(error => { if (generation === this.#generation) emit(this,"securityError",{text:error.message}); });
        }
    }
    class SystemUpdater extends Events {
        #controller;
        cancel() { this.#controller?.abort(); this.#controller = null; }
        update(type) {
            this.cancel();
            const controller = this.#controller = new AbortController();
            Promise.resolve().then(() => {
                if (controller.signal.aborted) return;
                if (!networkHost.updater) throw new Error("Mises à jour gérées par le navigateur.");
                return networkHost.updater(type,controller.signal);
            }).then(() => {
                if (!controller.signal.aborted) emit(this,"complete");
            }).catch(error => { if (!controller.signal.aborted) emit(this,"ioError",{text:error.message}); });
        }
    }

    const NetGroup = netGroupClass({dispatcher, emit, tag, connect:media.transport,
        pack(value) { const data = new ByteArray(); data.objectEncoding = 3; data.writeObject(value); return data.bytes(); },
        unpack(bytes) { const data = new ByteArray(bytes); data.objectEncoding = 3; return data.readObject(); },
    });
    const workers = workerClasses(host);
    const groups = {
        "flash.net":{GroupSpecifier,NetGroup,NetGroupInfo,NetStreamMulticastInfo,SecureSocket,FileReferenceList},
        "flash.security":{X500DistinguishedName,X509Certificate},
        "flash.system":{SecurityDomain,LoaderContext,JPEGLoaderContext,ApplicationInstaller,AuthorizedFeatures,
            AuthorizedFeaturesLoader,SystemUpdater,...workers},
    };
    return groups;
}

export function installSystem(symbols, {stage, pause, resume, disposeXML, notify}) {
    const {Capabilities:c, Security:security, System:system, ExternalInterface:external} = symbols;
    const policy = feature => document.permissionsPolicy?.allowsFeature(feature) ?? document.featurePolicy?.allowsFeature(feature) ?? true;
    const arch = navigator.userAgentData?.architecture || (/arm|aarch/i.test(navigator.userAgent) ? "ARM" : /x86|Win64|Intel|amd64/i.test(navigator.userAgent) ? "x86" : "unknown");
    const bits = /64|WOW64|aarch64/i.test(navigator.userAgent + navigator.platform) ? 64 : 32;
    const codecs = {ac3:"ac-3",eac3:"ec-3",dts:"dtsc",aac:"mp4a.40.2"};
    const assign = (target, members) => Object.defineProperties(target,Object.getOwnPropertyDescriptors(members));
    assign(c,{
        get _internal() { return this.serverString; },
        get avHardwareDisable() { return !navigator.mediaDevices || (!policy("camera") && !policy("microphone")); },
        get cpuAddressSize() { return bits; }, get cpuArchitecture() { return arch; },
        get hasAccessibility() { return "ariaLabel" in stage; },
        get hasAudioEncoder() { return typeof AudioEncoder === "function" || typeof MediaRecorder === "function"; },
        get hasEmbeddedVideo() { return typeof HTMLVideoElement === "function"; },
        get hasIME() { return typeof CompositionEvent === "function"; },
        hasMultiChannelAudio(type) {
            const codec = codecs[String(type).toLowerCase()];
            return !!codec && Boolean(document.createElement("audio").canPlayType('audio/mp4; codecs="' + codec + '"'));
        },
        get hasPrinting() { return typeof globalThis.print === "function"; },
        get hasScreenBroadcast() { return Boolean(navigator.mediaDevices?.getDisplayMedia && policy("display-capture")); },
        get hasScreenPlayback() { return this.hasEmbeddedVideo && "srcObject" in HTMLVideoElement.prototype; },
        get hasStreamingAudio() { return this.hasAudio && typeof fetch === "function"; },
        get hasStreamingVideo() { return this.hasEmbeddedVideo && typeof fetch === "function"; },
        get hasVideoEncoder() { return typeof VideoEncoder === "function" || typeof MediaRecorder === "function"; },
        get isEmbeddedInAcrobat() { return document.contentType === "application/pdf"; },
        get localFileReadDisable() { return typeof FileReader !== "function"; },
        get maxLevelIDC() {
            const video = document.createElement("video");
            return String([52,51,50,42,41,40,32,31,30,22,21,20,13,12,11,10].find(level =>
                video.canPlayType('video/mp4; codecs="avc1.6400' + level.toString(16).padStart(2,"0") + '"')) ?? 0);
        },
        get playerType() { return "PlugIn"; }, get screenDPI() { return 96 * (globalThis.devicePixelRatio || 1); },
        get supports32BitProcesses() { return bits === 32; }, get supports64BitProcesses() { return bits === 64; },
        get serverString() {
            const info = {A:this.hasAudio,MP3:this.hasMP3,SA:this.hasStreamingAudio,SV:this.hasStreamingVideo,
                EV:this.hasEmbeddedVideo,IME:this.hasIME,TLS:this.hasTLS,PR:this.hasPrinting,OS:this.os,L:this.language,
                R:this.screenResolutionX+"x"+this.screenResolutionY,DP:this.screenDPI,COL:this.screenColor,V:this.version,PT:this.playerType};
            return Object.entries(info).map(([k,v])=>k+"="+(typeof v==="boolean" ? +v : encodeURIComponent(v))).join("&");
        }
    });
    let enabled = c.hasIME, mode="UNKNOWN", composition;
    const edit = () => document.activeElement?.setRangeText ? document.activeElement : null;
    symbols.IME = {
        get isSupported() { return c.hasIME; },
        get enabled() { return enabled; },
        set enabled(v) { enabled = !!v && c.hasIME; if (!enabled) this.compositionAbandoned(); },
        get conversionMode() { return mode; },
        set conversionMode(value) { mode = String(value); notify("ime-mode",mode); },
        setCompositionString(text) {
            const input = edit();
            if (!enabled || !input || !stage.contains(input)) return;
            if (composition?.input !== input) composition = {input,begin:input.selectionStart,end:input.selectionEnd};
            const data = String(text);
            input.setRangeText(data,composition.begin,composition.end,"end");
            composition.end = composition.begin + data.length;
            input.dispatchEvent(new InputEvent("input",{bubbles:true,data,isComposing:true,inputType:"insertCompositionText"}));
        },
        doConversion() {
            if (!composition) return;
            const {input,begin,end} = composition;
            composition = null;
            input.dispatchEvent(new CompositionEvent("compositionend",{bubbles:true,data:input.value.slice(begin,end)}));
        },
        compositionAbandoned() { composition = null; notify("ime-abandon"); },
        compositionSelectionChanged(begin,end) {
            if (composition) composition.input.setSelectionRange(composition.begin+begin, Math.min(composition.end,composition.begin+end));
            notify("ime-selection",{begin,end});
        }
    };
    assign(security,{
        disableAVM1Loading:false,exactSettings:true,
        get pageDomain() { return location.hostname; },
        get sandboxType() { return location.protocol === "file:" ? "localWithFile" : "remote"; },
        showSettings(panel="default") { notify("settings",String(panel)); }
    });
    assign(system,{
        get ime() { return symbols.IME; },get vmVersion() { return navigator.userAgent; },
        get totalMemoryNumber() { return performance.memory?.usedJSHeapSize ?? 0; },
        get privateMemory() { return performance.memory?.totalJSHeapSize ?? 0; },
        get freeMemory() { return Math.max(0,this.privateMemory - this.totalMemoryNumber); },
        get processCPUUsage() { return globalThis.process?.cpuUsage ? Object.values(globalThis.process.cpuUsage()).reduce((a,b)=>a+b)/1000/performance.now() : -1; },
        useCodePage:false, pause, resume, disposeXML,
        gc() { if (typeof globalThis.gc === "function") globalThis.gc(); else notify("gc"); },
        pauseForGCIfCollectionImminent(threshold=0.75) {
            const limit = performance.memory?.jsHeapSizeLimit;
            if (limit && this.totalMemoryNumber >= limit * threshold) this.gc();
        },
        setClipboard(value) {
            if (!navigator.clipboard) throw new as3Errors.SecurityError("Presse-papiers indisponible.");
            navigator.clipboard.writeText(String(value)).catch(error=>notify("clipboard-error",error.message));
        },
        exit(code) { pause(); notify("exit",code | 0); },
    });
    const callbacks = Object.create(null);
    Object.defineProperty(stage,"flashStudioCallbacks",{value:callbacks});
    assign(external,{
        marshallExceptions:false,
        get objectID() { return stage.id || null; },
        addCallback(name,callback) {
            if (callback == null) delete callbacks[name];
            else if (typeof callback !== "function") throw new TypeError("Fonction attendue.");
            else callbacks[name] = (...args) => {
                try { return callback(...args); }
                catch (error) { if (external.marshallExceptions) throw error; return null; }
            };
        },
    });
}

)JS";
}
