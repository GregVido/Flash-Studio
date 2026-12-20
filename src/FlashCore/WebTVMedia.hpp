#pragma once

#include <string_view>

namespace flash::web
{
inline constexpr std::string_view tvmedia_runtime = R"JS(import {fields} from "./streaming.js";

// Metadata has distinct typed slots. Reading the wrong kind must not coerce it.
export class Metadata {
    #items = new Map();
    get keySet() { return Array.from(this.#items.keys()); }
    get isEmpty() { return this.#items.size === 0; }
    containsKey(key) { return this.#items.has(String(key)); }
    #read(key,kind,fallback = null) {
        const entry = this.#items.get(String(key));
        return entry?.kind === kind ? entry.value : fallback;
    }
    #write(key,kind,value) { this.#items.set(String(key), {kind,value}); }
    getValue(key) { return this.#read(key,"string",""); }
    setValue(key,value) { this.#write(key,"string",String(value)); }
    getObject(key) { return this.#read(key,"object"); }
    setObject(key,value) { this.#write(key,"object",value); }
    getMetadata(key) { return this.#read(key,"metadata"); }
    setMetadata(key,value) { this.#write(key,"metadata",value); }
    getByteArray(key) { return this.#read(key,"bytes"); }
    setByteArray(key,value) { this.#write(key,"bytes",value); }
    // Plain Metadata is a shared handle in Player 32. Advertising settings
    // have an independent copy operation (including the typed slots).
    clone() { return this; }
    copySettings() {
        const copy = new this.constructor();
        copy.#items = new Map(this.#items);
        for (const key of Object.keys(this)) copy[key] = Array.isArray(this[key]) ? this[key].slice() : this[key];
        return copy;
    }
}
export class TimedMetadata extends fields("type time id name content metadata") {
    compareTo(other) { return Math.sign(this.time - other.time); }
    equals(other) { return !!other && this.type===other.type && this.time===other.time &&
        this.id===other.id && this.name===other.name && this.content===other.content; }
}

class AdvertisingMetadata extends Metadata {
    clone() { return this.copySettings(); }
    adBreakAsWatched = 0;
    _live = true; _preroll = true; _delay = true;
    set livePreroll(enabled) { this._live = !!enabled; }
    get hasLivePreroll() { return this._live; }
    set preroll(enabled) { this._preroll = !!enabled; }
    get hasPreroll() { return this._preroll; }
    set delayAdLoading(enabled) { this._delay = !!enabled; }
    get hasDelayAdLoading() { return this._delay; }
}
class AuditudeSettings extends AdvertisingMetadata {
    adRequestDomain = ""; creativeRepackagingDomain = ""; creativeRepackagingEnabled = false;
    creativeRepackagingFormat = ""; customParameters = null; defaultMediaId = ""; domain = "";
    fallbackOnInvalidCreative = false; mediaId = ""; showStaticBanners = false; targetingInfo = null;
    userAgent = ""; validMimeTypes = ["application/x-mpegURL","application/x-shockwave-flash"];
    vpaidAdWithLive = false; zoneId = "";
    enableVPAIDAdsOnLive(value) { this.vpaidAdWithLive = !!value; }
}
export class NetworkConfiguration {
    #headers = new Map();
    addCustomHeader(name, values) {
        const key = String(name).trim().toLowerCase();
        if (!key || /[\s:]/.test(key)) throw new TypeError("Invalid HTTP header");
        const entries = Array.from(values ?? [],String);
        if (entries.some(value=>/[\r\n]/.test(value))) throw new TypeError("Invalid HTTP header");
        if (entries.length) this.#headers.set(key,entries);
        else this.#headers.delete(key);
    }
    requestHeaders() { return Object.fromEntries([...this.#headers].map(([key,v])=>[key,v.join(", ")])); }
    forceNativeNetworking = false; useRedirectedUrl = true; cookieHeaders = null; readSetCookieHeader = true;
    masterUpdateInterval = -1; useCookieHeaderForAllRequests = false; readLimit = 1; numFragmentsToTryBeforeError = 5;
    keepAlive = true; networkDownVerificationUrl = ""; useParentManifestQueryParameters = true; appendRandomQueryParameter = "";
}
class TagDecoder {
    constructor(type) { this.type = type; }
    process(content) {
        const result = new Metadata();
        for (const match of String(content).matchAll(/([\w-]+)\s*=\s*(?:"([^"]*)"|([^,;]+))/g))
            result.setValue(match[1],match[2] ?? match[3].trim());
        return result;
    }
}
export class MediaResource extends fields("url type metadata") {
    get isValid() { return !!this.url && Number.isInteger(this.type) && this.type >= 0 && this.type <= 5 && this.type !== 4; }
    equals(resource) { return !!resource && this.url === resource.url && this.type === resource.type; }
}
export class Track extends fields("name language isDefault isAutoSelect") {}
export class AudioTrack extends Track {
    #pid;
    constructor(name,language,primary,automatic,pid) { super(name,language,primary,automatic); this.#pid = pid|0; }
    get pID() { return this.#pid; }
    get isValid() { return this.pID >= 0; }
    equals(other) { return other instanceof AudioTrack && this.pID===other.pID && this.language===other.language && this.name===other.name; }
}
export class ClosedCaptionsTrack extends Track {
    #forced; #service;
    constructor(name,language,primary,automatic,service,forced) {
        super(name,language,primary,automatic); this.#service=service|0; this.#forced=!!forced;
    }
    get serviceType() { return this.#service; }
    get isForced() { return this.#forced; }
    get isValid() { return this.serviceType >= 0; }
    equals(other) { return other instanceof ClosedCaptionsTrack && this.serviceType===other.serviceType && this.language===other.language && this.name===other.name; }
}
export class Profile extends fields("bitRate width height codecs isIFrame isAudioOnly") {
    constructor(rate=0xffffffff,width=0xffffffff,height=0xffffffff,codecs="",iframe=false,audio=false) {
        super(rate,width,height,codecs,iframe,audio);
    }
    get isValid() { return this.bitRate>0 && this.bitRate!==0xffffffff; }
    isEqual(other) { return !!other && this.width===other.width && this.height===other.height &&
        this.bitRate===other.bitRate && this.codecs===other.codecs && this.isIFrame===other.isIFrame && this.isAudioOnly===other.isAudioOnly; }
    notEqual(other) { return !this.isEqual(other); }
}
export class ABRControlParameters extends fields("initialBitRate minBitRate maxBitRate policy minTrickPlayBitRate maxTrickPlayBitRate maxTrickPlayBandwidthUsage maxPlayoutRate", true) {
    constructor(initial=0,min=0,max=2147483647,policy=1,trickMin=0,trickMax=2147483647,bandwidth=2147483647,rate=1) {
        super(initial,min,max,policy,trickMin,trickMax,bandwidth,rate);
    }
}
export const BufferControlParameters = fields("initialBufferTime playBufferTime",true);
class CustomRangeMetadata extends fields("adjustSeekPosition timeRangeList type",true) {
    constructor() { super(true,[],1); }
}
class TextFormat extends fields("font fontColor edgeColor fontEdge backgroundColor fillColor size fontOpacity backgroundOpacity fillOpacity bottomInset safeArea",true) {
    constructor(font=0,fg=0,edge=0,style=0,bg=0,fill=0,size=0,opacity=-1,bgOpacity=-1,fillOpacity=-1,bottom="default",area="default") {
        super(font,fg,edge,style,bg,fill,size,opacity,bgOpacity,fillOpacity,bottom,area);
    }
}
class BillingMetricsConfiguration {
    liveBillableDurationMinutes=30; proVODBillableDurationMinutes=30; stdVODBillableDurationMinutes=30;
    publisherId=globalThis.location?.origin ?? ""; reportSuiteId=""; trackingServer=""; visitorId="";
    enabled=false;
    get isEnabled() { return this.enabled; }
}
export class MediaPlayerItemConfig extends fields("adTags subscribeTags advertisingFactory networkConfiguration advertisingMetadata customRangeMetadata adSignalingMode",true) {
    billingMetricsConfiguration = new BillingMetricsConfiguration();
    useHardwareDecoder = true;
}
class Notification extends fields("type code metadata innerNotification") {
    toString() { return this.type + " (" + this.code + ")" + (this.innerNotification ? " " + this.innerNotification : ""); }
}
class Version {
    static get apiVersion() { return 2; }
    static get major() { return 2; }
    static get minor() { return 3; }
    static get revision() { return 0; }
    static get revisionMinor() { return 1; }
    static get version() { return [this.major,this.minor,this.revision,this.revisionMinor].join(","); }
    static get description() { return "Flash Studio Web ("+this.version+")"; }
}
// These data-only types also expose public fields on the instance.
for (const type of [NetworkConfiguration, AdvertisingMetadata, AuditudeSettings, BillingMetricsConfiguration, MediaPlayerItemConfig])
    Object.defineProperty(type, "inspectInstance", {value:true});
export const core = "com.adobe.tvsdk.mediacore";
export const tvMedia = {
    [core]: {MediaResource, ABRControlParameters, BufferControlParameters, CustomRangeMetadata, TextFormat, BillingMetricsConfiguration, MediaPlayerItemConfig, Version},
    [core+".info"]: {Profile, Track, AudioTrack, ClosedCaptionsTrack},
    [core+".metadata"]: {Metadata, TimedMetadata, AdvertisingMetadata, AuditudeSettings},
    [core+".notifications"]: {Notification},
    [core+".system"]: {NetworkConfiguration},
    [core+".systems.decoders"]: {TagDecoder},
};
)JS";
}
