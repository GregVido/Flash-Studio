#pragma once

#include <string_view>

namespace flash::web
{
inline constexpr std::string_view streaming_runtime = R"JS(// The value classes below are also used by the adaptive stream parser.
export function fields(spec, writable = false, Base = class {}) {
    const keys = spec.split(" ");
    const values = new WeakMap();
    class Record extends Base {
        constructor(...args) {
            super();
            values.set(this, args);
        }
    }
    for (const [index, key] of keys.entries()) {
        const get = function () { return values.get(this)[index]; };
        const set = writable ? function (value) { values.get(this)[index] = value; } : undefined;
        Object.defineProperty(Record.prototype, key, {get, set, enumerable:true});
    }
    return Record;
}

export class AVABRParameters extends fields("policy startBitsPerSecond minBitsPerSecond maxBitsPerSecond", true) {
    constructor(policy, start, min, max) { super(policy, start | 0, min | 0, max | 0); }
}

export const AVABRProfileInfo = fields("bitsPerSecond width height");
export const AVCuePoint = fields("dictionary localTime");
export const AVTagData = fields("data localTime");
export const AVPeriodInfo = fields("localStartTime virtualStartTime duration firstCuePointIndex lastCuePointIndex firstSubscribedTagIndex lastSubscribedTagIndex userData supportsTrickPlay targetDuration");
export const AVTimeline = fields("type virtualStartTime virtualDuration firstPeriodIndex lastPeriodIndex firstSubscribedTagIndex lastSubscribedTagIndex complete");
export const AVTrackInfo = fields("description language defaultTrack autoSelect forced activity dataTrackInfoServiceType pid");

export class AVResult {
    #code;
    constructor(result) { this.#code = result | 0; }
    get result() { return this.#code; }
}
export class AVInsertionResult extends AVResult {
    #index; #before;
    constructor(result, index, before) { super(result); this.#index = index | 0; this.#before = !!before; }
    get periodIndex() { return this.#index; }
    get insertedBeforeReadHead() { return this.#before; }
}

export class AVNetworkingParams extends fields("forceNativeNetworking readSetCookieHeader useCookieHeaderForAllRequests networkDownVerificationUrl appendRandomQueryParameter", true) {
    constructor(native = false, readCookie = true, sendCookie = false, url = "") {
        super(!!native, !!readCookie, !!sendCookie, url, "");
    }
}
export class AVCaptionStyle extends fields("font fontColor fontEdge edgeColor backgroundColor fillColor fontOpacity backgroundOpacity fillOpacity size bottomInset", true) {
    constructor() { super("", "", "", "", "", "", "", "", "", "", "0"); }
}
export class MicrophoneEnhancedOptions extends fields("mode echoPath nonLinearProcessing autoGain isVoiceDetected", true) {
    constructor() { super("fullDuplex", 128, true, false, -1); }
}
export class ID3Info extends fields("songName artist album year comment genre track", true) {
    constructor() { super(null,null,null,null,null,null,null); }
}

export class TimeRange {
    #begin; #duration;
    constructor(begin, duration) { this.#begin = Number(begin); this.#duration = Number(duration); }
    get begin() { return this.#begin; }
    get duration() { return this.#duration; }
    get end() { return this.begin + this.duration; }
    get isValid() { return this.begin >= 0 && this.duration >= 0; }
    contains(t) { return this.begin <= t && t <= this.end; }
    intersects(other) { return this.begin <= other.end && other.begin <= this.end; }
    compareTo(other) { return Math.sign(this.begin - other.begin); }
    expandTimeRange(other) {
        const end = Math.max(this.end, other.end);
        this.#begin = Math.min(this.begin, other.begin);
        this.#duration = end - this.#begin;
    }
}
export class ReplaceTimeRange extends TimeRange {
    #replacement;
    constructor(begin, duration, replacement) { super(begin,duration); this.#replacement = Number(replacement); }
    get replaceDuration() { return this.#replacement; }
}

export const mediaValues = {
    "flash.media":{AVABRParameters, AVABRProfileInfo, AVCaptionStyle, AVCuePoint, AVInsertionResult,
        AVNetworkingParams, AVPeriodInfo, AVResult, AVTagData, AVTimeline, AVTrackInfo, ID3Info, MicrophoneEnhancedOptions},
    "com.adobe.tvsdk.mediacore.utils":{TimeRange},
    "com.adobe.tvsdk.mediacore":{ReplaceTimeRange},
};
)JS";
}
