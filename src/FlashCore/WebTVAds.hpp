#pragma once

#include <string_view>

namespace flash::web
{
inline constexpr std::string_view tvads_runtime = R"JS(import {core,tvMedia} from "./tvmedia.js";
import {fields} from "./streaming.js";
import {events, PSDKEventDispatcher, Timeline, tvTimeline} from "./tvtimeline.js";

const tvNotification=tvMedia[core+".notifications"].Notification;
const timeline=core+".timeline", policy=timeline+".advertising.policy";
const {Opportunity,Placement}=tvTimeline[timeline];
const {AdBreakPlacement}=tvTimeline[timeline+".operations"];

class AdPolicyInfo extends fields("adBreakTimelineItems adTimelineItem currentTime mode rate seekToTime",true) {
    constructor(){super([],null,0,0,1,0);}
}
class ShimAdPolicySelector {
    constructor(type,item){ this.type=type; this.item=item; }
    selectAdBreaksToPlay(info){
        const entries=info.adBreakTimelineItems??[];
        const start=Math.min(info.currentTime,info.seekToTime),end=Math.max(info.currentTime,info.seekToTime);
        return entries.filter(item=>!item.watched && (info.mode!==1 || item.time<=end && item.time+item.duration>=start));
    }
    selectPolicyForAdBreak(info){return this.selectAdBreaksToPlay(info).length ? 0 : 1;}
    selectPolicyForSeekIntoAd(info){return info.adTimelineItem?.watched?4:1;}
    selectWatchedPolicyForAdBreak(info){return this.item?.config?.advertisingMetadata?.adBreakAsWatched??1;}
}

class OpportunityGeneratorClient {
    constructor(timeline=new Timeline(),onOpportunity=null){this.timeline=timeline; this.onOpportunity=onOpportunity;}
    hold(range){return this.timeline.reserve(range);}
    cancel(reservation){this.timeline.release(reservation);}
    resolve(opportunity){this.onOpportunity?.(opportunity);}
}
class ShimOpportunityGenerator {
    #sent=new Set(); #item; #client;
    constructor(type){this.type=type;}
    configure(item,client,mode,time,range){
        this.cleanup();this.#item=item;this.#client=client;this.update(time,range);
    }
    update(time,range){
        for(const entry of this.#item?.timedMetadata??[]){
            if(entry.time<time||!range.contains(entry.time)||this.#sent.has(entry))continue;
            const tags=this.#item.config?.adTags;
            if(!tags?.includes(entry.name))continue;
            this.#sent.add(entry);
            const duration=Number(entry.metadata?.getValue("DURATION"))||0;
            this.#client.resolve(new Opportunity(entry.id,new Placement(1,entry.time,duration,1),entry.metadata,null));
        }
    }
    cleanup(){this.#item=null;this.#client=null;this.#sent.clear();}
}
class ContentResolverClient {
    #operations=[];
    constructor(timeline=new Timeline(),complete=null){this.timeline=timeline;this.onComplete=complete;}
    process(operations){this.#operations.push(...operations);this.timeline.apply(this.#operations);}
    notifyCompleted(opportunity){this.onComplete?.(opportunity,null);}
    notifyFailed(opportunity,notification){this.onComplete?.(opportunity,notification);}
}
class ShimContentResolver {
    #client; #item;
    constructor(type){this.type=type;}
    configure(item,client){this.#client=client;this.#item=item;}
    canResolve(op){return !!this.#client && !!op?.placement?.isValid && !!op.settings?.getObject("adBreak");}
    resolve(op){
        if(!this.canResolve(op)){
            this.#client?.notifyFailed(op,new tvNotification(2,1,op?.settings,null));
            return;
        }
        this.#client.process([new AdBreakPlacement(op.settings.getObject("adBreak"),op.placement)]);
        this.#client.notifyCompleted(op);
    }
    cleanup(){this.#client=null;this.#item=null;}
}
class ShimContentTracker extends PSDKEventDispatcher {
    #current=null;
    onAdStart(ad){this.dispatchEvent(new events.AdPlaybackEvent(105,this.#current,ad,0,1,0,this));}
    onAdProgress(ad,percent){this.dispatchEvent(new events.AdPlaybackEvent(106,this.#current,ad,percent,1,ad.duration*percent/100,this));}
    onAdComplete(ad){this.dispatchEvent(new events.AdPlaybackEvent(107,this.#current,ad,100,1,ad.duration,this));}
    onAdClick(ad){this.dispatchEvent(new events.AdClickEvent(104,this.#current,ad,ad.primaryAsset?.adClick,this));}
    onAdBreakStart(slot){this.#current=slot;this.dispatchEvent(new events.AdBreakPlaybackEvent(101,slot,this));}
    onAdBreakComplete(slot){this.dispatchEvent(new events.AdBreakPlaybackEvent(102,slot,this));this.#current=null;}
    onAdError(ad){this.dispatchEvent(new events.NotificationEvent(131,new tvNotification(2,1,ad.primaryAsset?.metadata,null),this));}
}
class CustomAdHandlerClient extends PSDKEventDispatcher {
    constructor(tracker=null){super();this.tracker=tracker;}
    onAdBegin(){this.tracker?.onAdStart(this.ad);}
    onAdEnd(){this.tracker?.onAdComplete(this.ad);}
    onAdClickThru(url){this.tracker?.onAdClick(this.ad,url);}
    onAdError(){this.tracker?.onAdError(this.ad);}
    onAdPaused(){this.dispatchEvent(new events.PlaybackRateEvent(120,0,this));}
    onAdResumed(){this.dispatchEvent(new events.PlaybackRateEvent(120,1,this));}
    onAdProgress(time,total){this.tracker?.onAdProgress(this.ad,total?100*time/total:0);}
}
class ShimCustomAdHandler {
    #client; #item; #video;
    configure(item,client){this.dispose();this.#client=client;this.#item=item;}
    initAd(ad){
        this.stopAd();
        const video=this.#video=document.createElement("video"),client=this.#client;
        client.ad=ad;
        video.playsInline=true;
        video.onended=()=>client.onAdEnd();
        video.ontimeupdate=()=>client.onAdProgress(video.currentTime,video.duration);
        video.onerror=()=>client.onAdError();
        video.onclick=()=>client.onAdClickThru(ad.primaryAsset?.adClick?.url);
        video.src=ad.primaryAsset.resource.url;
        this.#item?.mediaPlayer?.context?.adContainer?.attach?.(video);
    }
    startAd(){this.#play(false);}
    #play(resume){
        const video=this.#video;
        if(!video)return;
        video.play().then(()=>{if(video===this.#video)resume?this.#client.onAdResumed():this.#client.onAdBegin();},
            ()=>{if(video===this.#video)this.#client.onAdError();});
    }
    pauseAd(){this.#video?.pause();this.#client?.onAdPaused();}
    resumeAd(){this.#play(true);}
    stopAd(){
        const video=this.#video;
        if(!video)return;
        this.#video=null;
        video.onended=video.ontimeupdate=video.onerror=video.onclick=null;
        video.pause();video.removeAttribute("src");video.load();video.remove();
    }
    dispose(){this.stopAd();this.#client=null;this.#item=null;}
}
class ShimContentFactory {
    retrieveResolvers(item){return [new ShimContentResolver(item?.config?.adSignalingMode??0)];}
    retrieveOpportunityGenerators(item){return [new ShimOpportunityGenerator(item?.config?.adSignalingMode??0)];}
    retrieveAdPolicySelector(item){return new ShimAdPolicySelector(0,item);}
    retrieveCustomAdPlaybackHandlers(){return [new ShimCustomAdHandler()];}
}

export const tvAds={
    [core]:{ShimContentFactory, ContentFactory:ShimContentFactory, CustomAdHandlerClient, ShimCustomAdHandler, CustomAdHandler:ShimCustomAdHandler},
    [timeline]:{ShimContentTracker, ContentTracker:ShimContentTracker},
    [policy]:{AdPolicyInfo, ShimAdPolicySelector, AdPolicySelector:ShimAdPolicySelector},
    [timeline+".resolvers"]:{ContentResolverClient, ShimContentResolver, ContentResolver:ShimContentResolver},
    [timeline+".generators"]:{OpportunityGeneratorClient, ShimOpportunityGenerator, OpportunityGenerator:ShimOpportunityGenerator},
};
)JS";
}
