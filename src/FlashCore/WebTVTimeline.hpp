#pragma once

#include <string_view>

namespace flash::web
{
inline constexpr std::string_view tvtimeline_runtime = R"JS(import {fields,TimeRange} from "./streaming.js";
import {core} from "./tvmedia.js";

export class PSDKEvent {
    #type; #target; #posted;
    constructor(type,target=null) {
        this.#type=type>>>0; this.#target=target; this.#posted=performance.now();
    }
    get type(){return this.#type;}
    get target(){return this.#target;}
    get postedTime(){return this.#posted;}
}

export class PSDKEventDispatcher {
    #listeners=new Map();
    get eventDispatcher(){return this;}
    addEventListener(type,listener) {
        if(typeof listener!=="function") throw new TypeError("Invalid listener");
        const key=type|0;
        if(!this.#listeners.has(key)) this.#listeners.set(key,new Set());
        this.#listeners.get(key).add(listener);
        return listener;
    }
    removeEventListener(type,listener) {
        const set=this.#listeners.get(type|0);
        if(!set)return;
        set.delete(listener);
        if(!set.size)this.#listeners.delete(type|0);
    }
    dispatchEvent(event) {
        const set=this.#listeners.get(event.type|0);
        if(set) for(const callback of [...set]) if(set.has(callback))callback(event);
    }
    validateThreadBinding() {
        // Cross-realm subscriptions cannot be transferred via structured clone.
        if(!(this instanceof PSDKEventDispatcher))throw new TypeError("Invalid dispatcher");
    }
}
function payload(names,code) {
    const keys=names.split(" "), data=new WeakMap();
    class Message extends PSDKEvent {
        constructor(...args) {
            const type=code??args.shift();
            super(type,args[keys.length]??null);
            data.set(this,args);
        }
    }
    keys.forEach((key,i)=>Object.defineProperty(Message.prototype,key,{get(){return data.get(this)[i];}}));
    return Message;
}
class ProfileEvent extends payload("profileIndex time profile skipFactor description",121) {
    get codecs(){return this.profile?.codecs??"";}
    get width(){return this.profile?.width??0;}
    get height(){return this.profile?.height??0;}
    get isIFrame(){return !!this.profile?.isIFrame;}
    get isAudioOnly(){return !!this.profile?.isAudioOnly;}
}
class MediaPlayerStatusChangeEvent extends payload("status metadata",118) {
    get error(){return this.metadata?.getObject("error")??null;}
}
export const events={
    AdBreakPlaybackEvent:payload("adBreak"), AdClickEvent:payload("adBreak ad adClick"),
    AdPlaybackEvent:payload("adBreak ad progress rate time"), DRMMetadataInfoEvent:payload("dRMMetadataInfo",110),
    LoadInformationEvent:payload("loadInformation",111), MediaPlayerItemEvent:payload("item"), MediaPlayerStatusChangeEvent,
    NotificationEvent:payload("notification"), PauseAtPeriodEnd:payload("adId"), PlaybackRateEvent:payload("rate"),
    ProfileEvent,ReservationEvent:payload("reservation",122),SeekEvent:payload("desiredPosition actualPosition isLocal"),
    SizeAvailableEvent:payload("height width",126),TimeChangeEvent:payload("time",127),
    TimedMetadataEvent:payload("timedMetadata"),TimelineEvent:payload("timeline"),
    TimedEvent:class extends PSDKEvent {
        get id(){return this.type;} get parent(){return null;} get name(){return String(this.type);}
        get description(){return this.name;} get childsDuration(){return 0;} get duration(){return performance.now()-this.postedTime;}
    },
};

export class TimelineItem extends fields("id virtualRange localRange") {
    get time(){return this.virtualRange?.begin??0;}
    get duration(){return this.virtualRange?.duration??0;}
    get isTemporary(){return !this.localRange;}
    #watched=false;
    get watched(){return this.#watched;}
    set watched(value){this.#watched=!!value;}
}
export class Placement extends fields("type time duration mode") {
    constructor(type=0,time=-1,duration=-1,mode=0){super(type,time,duration,mode);}
    get range(){return new TimeRange(this.time,this.duration);}
    get isValid(){return this.type>=0 && this.type<=4 && this.time>=0 && this.duration>=-1;}
    compareTo(other){return Math.sign(this.time-other.time);}
}
export class Reservation extends fields("range hold",true) {
    constructor(range=null,hold=false){super(range,hold);}
}
export class Timeline {
    #items=[]; #reservations=new Set(); #markers=[];
    get timelineItems(){return this.#items.slice();}
    get timelineMarkers(){return this.#markers.slice();}
    reserve(range) {
        const entry=new Reservation(range,true);
        this.#reservations.add(entry);
        return entry;
    }
    release(entry){ entry.hold=false; this.#reservations.delete(entry); }
    checkIfPositionIsReserved(position) {
        for(const entry of this.#reservations) if(entry.hold && entry.range.contains(position))return true;
        return false;
    }
    #translate(pos,from,to) {
        let shift=0;
        for(const item of this.#items) {
            const src=item[from], dst=item[to];
            if(src.begin>pos)break;
            if(pos<src.end)return dst.begin+Math.min(dst.duration,pos-src.begin);
            shift+=dst.duration-src.duration;
        }
        return pos+shift;
    }
    convertToLocalTime(pos){return this.#translate(pos,"virtualRange","localRange");}
    convertToVirtualTime(pos){return this.#translate(pos,"localRange","virtualRange");}
    apply(operations) {
        const sorted=operations.filter(op=>op.isValid).sort((a,b)=>a.placement.compareTo(b.placement));
        let shift=0;
        this.#items=[];this.#markers=[];
        for(const op of sorted) {
            const p=op.placement, time=Math.max(0,p.time),length=Math.max(0,p.duration);
            if(p.mode===4){this.#markers.push(new ShimTimelineMarker(time,length));continue;}
            const consumed=p.mode===1?0:length;
            const duration=op.adBreak?.duration??0;
            const local=new TimeRange(time,consumed),virtual=new TimeRange(time+shift,duration);
            const id=this.#items.length;
            this.#items.push(op.adBreak ? new AdBreakTimelineItem(id,virtual,local,op.adBreak,p.type) : new TimelineItem(id,virtual,local));
            shift+=duration-consumed;
        }
    }
}
const ShimTimelineMarker=fields("time duration");
const Opportunity=fields("id placement settings customParameters");
class Ad extends fields("id adType duration isCustomAdMarker primaryAsset companionAssets tracker adInsertionType isClickable isCustomAd") {
    get isVPAIDAd(){return /javascript|shockwave/i.test(this.primaryAsset?.metadata?.getValue("mimeType")??"");}
    equals(other){return !!other && this.id===other.id && this.adType===other.adType && this.duration===other.duration;}
}
class AdAsset extends fields("id duration resource adClick metadata") {
    get isValid(){return !!this.resource?.isValid;}
    get adParameters(){return this.metadata?.getValue("adParameters")??"";}
}
class AdBannerAsset extends AdAsset {
    constructor(id,duration,resource,url,click,width,height,mime,metadata,tracking,impressions){
        super(id,duration,resource,click,metadata);
        Object.assign(this,{staticUrl:url,width,height,resourceType:mime,
            bannerData:{url,mimeType:mime,trackingClickUrls:tracking,impressionUrls:impressions}});
    }
}
class AdBreak extends fields("ads tracker"){
    get duration(){return this.ads.reduce((sum,ad)=>sum+ad.duration,0);}
    get insertionType(){return this.ads[0]?.adInsertionType??0;}
}
class AdClick extends fields("id title url"){ get isValid(){return !!this.url;} }
class AdTimelineItem extends TimelineItem {
    constructor(id,v,l,adBreak,ad){super(id,v,l);this.adBreak=adBreak;this.ad=ad;}
}
class AdBreakTimelineItem extends TimelineItem {
    constructor(id,v,l,adBreak,placementType){
        super(id,v,l);this.adBreak=adBreak;this.placementType=placementType;
        let time=this.time;
        this.items=(adBreak?.ads??[]).map((ad,i)=>{
            const item=new AdTimelineItem(i,new TimeRange(time,ad.duration),l,adBreak,ad);
            time+=ad.duration;return item;
        });
    }
}
class AdBreakPlacement extends fields("adBreak placement"){
    #invalid=false;
    get isValid(){return !this.#invalid && !!this.placement?.isValid && !!this.adBreak;}
    get duration(){return this.adBreak?.duration??0;}
    get time(){return this.placement?.time??-1;}
    setInvalid(){this.#invalid=true;}
}
class DeleteRangeTimelineOperation extends fields("placement") {
    get isValid(){return !!this.placement?.range?.isValid;}
}
for(const type of [AdTimelineItem,AdBreakTimelineItem,AdBannerAsset])
    Object.defineProperty(type,"inspectInstance",{value:true});

const timeline=core+".timeline", advertising=timeline+".advertising";
export const tvTimeline={
    [core]:{PSDKEvent,PSDKEventDispatcher,PSDKEventTargetInterface:PSDKEventDispatcher,TimelineItem},
    [core+".events"]:events,
    [timeline]:{Timeline,Reservation,Placement,Opportunity,ShimTimelineMarker,TimelineMarker:ShimTimelineMarker},
    [advertising]:{Ad,AdAsset,AdClick,AdBreak,AdBannerAsset,AdTimelineItem,AdBreakTimelineItem},
    [timeline+".operations"]:{AdBreakPlacement,DeleteRangeTimelineOperation,TimelineOperation:DeleteRangeTimelineOperation},
};
)JS";
}
