#pragma once

#include <string_view>

namespace flash::web
{
inline constexpr std::string_view tvqos_runtime = R"JS(import {fields,TimeRange} from "./streaming.js";
import {core} from "./tvmedia.js";

export class MaintainAspectRatioScalePolicy {
    static adjustToCenter(parent, child) {
        child.x=parent.x+(parent.width-child.width)/2;
        child.y=parent.y+(parent.height-child.height)/2;
        return child;
    }
    adjust(viewPort,w,h) {
        const rect=viewPort.clone();
        if (w>0 && h>0) {
            const ratio=Math.min(rect.width/w,rect.height/h);
            rect.width=w*ratio;rect.height=h*ratio;
        }
        return MaintainAspectRatioScalePolicy.adjustToCenter(viewPort,rect);
    }
}
export class AdContainerView {
    #width=0;#height=0;
    get width(){return this.#width;}
    get height(){return this.#height;}
    setSize(w,h){ this.#width=Math.max(0,w);this.#height=Math.max(0,h); }
}
export class MediaPlayerContext {
    #features; #ad=null;
    constructor(features){this.#features=features;}
    get authorizedFeatures(){return this.#features;}
    get adContainer(){return this.#ad;}
    set adContainer(v){this.#ad=v;}
}
export class MediaPlayerView {
    #surface; #box; #policy=new MaintainAspectRatioScalePolicy();
    constructor(surface) { this.#surface=surface;this.#box=surface?.viewPort??{x:0,y:0,width:0,height:0}; }
    static create(surface){return new MediaPlayerView(surface);}
    get scalePolicy(){return this.#policy;}
    set scalePolicy(value){this.#policy=value;this.markForRefresh();}
    markForRefresh(){
        const s=this.#surface;
        if(s) s.viewPort=this.#policy?.adjust(this.#box,s.videoWidth,s.videoHeight)??this.#box;
    }
    attach(stream){this.#surface?.attachAVStream(stream);this.markForRefresh();}
    get x(){return this.#box.x;}
    set x(v){this.setPos(v,this.y);}
    get y(){return this.#box.y;}
    set y(v){this.setPos(this.x,v);}
    get width(){return this.#box.width;}
    set width(v){this.setSize(v,this.height);}
    get height(){return this.#box.height;}
    set height(v){this.setSize(this.width,v);}
    getX(){return this.x|0;}
    getY(){return this.y|0;}
    getWidth(){return this.width|0;}
    getHeight(){return this.height|0;}
    setSize(w,h){
        if(w<0||h<0) return 1;
        this.#box.width=w;this.#box.height=h;this.markForRefresh();return 0;
    }
    setPos(x,y){this.#box.x=x;this.#box.y=y;this.markForRefresh();return 0;}
    getNativeSurfaceType(){return this.#surface?1:0;}
}
export class DeviceInformation {
    get densityDPI(){return Math.round(96*(globalThis.devicePixelRatio||1));}
    get heightPixels(){return Math.round((globalThis.screen?.height??0)*(globalThis.devicePixelRatio||1));}
    get widthPixels(){return Math.round((globalThis.screen?.width??0)*(globalThis.devicePixelRatio||1));}
    get isSeekToKeyFrame(){return typeof globalThis.HTMLMediaElement?.prototype.fastSeek==="function";}
    get os(){return globalThis.navigator?.platform??"";}
    get runtimeType(){return "Browser";}
    get runtimeVersion(){return globalThis.navigator?.userAgent??"";}
}
export const ApplicationInformation=fields("publisherId visitorId",true);
export const LoadInformation=fields("type url periodIndex size mediaDuration downloadDuration trackName trackType trackIndex");
export const PlaybackInformation=fields("timeToFirstByte timeToLoad timeToPrepare timeToStart timeToFail totalSecondsPlayed totalSecondsSpent frameRate droppedFrameCount perceivedBandwidth bitRate bufferTime bufferLength emptyBufferCount bufferingTime");

const clock=()=>performance.now();
export class PlaybackMetrics {
    #player; #events;
    constructor(player){this.#player=player;this.reset();}
    reset(){
        this.#events?.abort();
        this.#events=new AbortController();
        const video=this.#player?.stream?.video;
        this.started=clock();this.ready=this.firstFrame=this.failed=this.loaded=this.waiting=this.lastPlay=null;
        this.played=this.stalls=this.stalled=0;
        if(!video) return;
        const on=(event,listener)=>video.addEventListener(event,listener,{signal:this.#events.signal});
        const finish=()=>{
            if(this.waiting!=null) this.stalled+=clock()-this.waiting;
            this.waiting=null;
        };
        const stop=()=>{
            if(this.lastPlay!=null) this.played+=clock()-this.lastPlay;
            this.lastPlay=null;
        };
        on("loadedmetadata",()=>{this.loaded??=clock();});
        on("canplay",()=>{this.ready??=clock();});
        on("playing",()=>{finish();this.lastPlay??=clock();this.firstFrame??=clock();});
        on("waiting",()=>{stop();if(this.waiting==null){this.stalls++;this.waiting=clock();}});
        on("pause",()=>{finish();stop();});
        on("error",()=>{finish();stop();this.failed=clock();});
    }
    update(){
        const url=this.#player?.stream?.video?.currentSrc;
        this.request=url?performance.getEntriesByName(url).at(-1):null;
    }
    get time(){return this.#player?.currentTime??0;}
    get readHead(){return this.time+this.bufferLength;}
    get playbackRange(){return this.#player?.playbackRange??new TimeRange(0,0);}
    get seekableRange(){return this.#player?.seekableRange??new TimeRange(0,0);}
    get bufferedRange(){return this.#player?.bufferedRange??new TimeRange(0,0);}
    get frontBufferedRange(){return new TimeRange(this.time,this.bufferLength);}
    get backBufferedRange(){const t=(this.#player?.stream?.backBufferLength??0)*1000;return new TimeRange(this.time-t,t);}
    get bufferTime(){return this.#player?.bufferControlParameters?.playBufferTime??0;}
    get bufferLength(){return (this.#player?.stream?.bufferLength??0)*1000;}
    get playbackRate(){return this.#player?.stream?.video.playbackRate??0;}
    get frameRate(){return this.#player?.stream?.currentFPS??0;}
    get droppedFramesCount(){return this.#player?.stream?.droppedFrames??0;}
    get perceivedBandwidth(){
        const r=this.request;
        return r?.duration>0?Math.round(r.transferSize*8000/r.duration):this.#player?.source?.getPerceivedBandwidth()??0;
    }
    get bitRate(){
        const v=this.#player?.stream?.video;
        return v?.currentTime>0?Math.round(((v.webkitVideoDecodedByteCount||0)+(v.webkitAudioDecodedByteCount||0))*8/v.currentTime):0;
    }
    snapshot(){
        this.update();
        const r=this.request, elapsed=t=>t==null?0:t-this.started;
        return new PlaybackInformation(r?.responseStart>0?r.responseStart-r.startTime:0,elapsed(this.loaded),elapsed(this.ready),
            elapsed(this.firstFrame),elapsed(this.failed),Math.floor((this.played+(this.lastPlay==null?0:clock()-this.lastPlay))/1000),
            Math.floor((clock()-this.started)/1000),this.frameRate,this.droppedFramesCount,this.perceivedBandwidth,this.bitRate,
            this.bufferTime,this.bufferLength,this.stalls,this.stalled+(this.waiting==null?0:clock()-this.waiting));
    }
}
export class QOSProvider {
    #device=new DeviceInformation();#player;#loader;
    attachMediaPlayer(player){this.#player=player;}
    detachMediaPlayer(){this.#player=null;}
    attachMediaPlayerItemLoader(loader){this.#loader=loader;}
    detachMediaPlayerItemLoader(){this.#loader=null;}
    get deviceInformation(){return this.#device;}
    get playbackInformation(){return (this.#player??this.#loader?.player)?.playbackMetrics?.snapshot()??null;}
}
export class PSDKError extends Error {
    #code;
    constructor(code){super("PSDK error "+code);this.#code=code|0;}
    get code(){return this.#code;}
}
export const tvQoS={
    [core]:{MediaPlayerContext,MediaPlayerView},
    [core+".view"]:{MaintainAspectRatioScalePolicy,AdContainerView,MediaPlayerViewScalePolicy:MaintainAspectRatioScalePolicy},
    [core+".qos"]:{DeviceInformation,ApplicationInformation,LoadInformation,PlaybackInformation,QOSProvider},
    [core+".qos.metrics"]:{PlaybackMetrics},
    [core+".utils"]:{PSDKError}
};
)JS";
}
