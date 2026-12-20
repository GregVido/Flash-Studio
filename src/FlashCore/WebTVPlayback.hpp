#pragma once

#include <string_view>

namespace flash::web
{
inline constexpr std::string_view tvplay_runtime = R"JS(import { TimeRange,AVABRParameters } from "./streaming.js";
import { core,tvMedia,Metadata,TimedMetadata,AudioTrack,ClosedCaptionsTrack,Profile,
    ABRControlParameters,BufferControlParameters,MediaPlayerItemConfig,NetworkConfiguration } from "./tvmedia.js";
import { tvTimeline,PSDKEventDispatcher,PSDKEvent,events,Timeline } from "./tvtimeline.js";
import { tvAds } from "./tvads.js";
import { ApplicationInformation,DeviceInformation,QOSProvider,PlaybackMetrics,LoadInformation,PSDKError } from "./tvqos.js";

const timeline=core+".timeline", ads=timeline+".advertising";
const {Ad,AdAsset,AdBreak}=tvTimeline[ads];
const {AdBreakPlacement,DeleteRangeTimelineOperation}=tvTimeline[timeline+".operations"];
const {AdvertisingMetadata,AuditudeSettings}=tvMedia[core+".metadata"];
const {CustomRangeMetadata,BillingMetricsConfiguration,TextFormat}=tvMedia[core];

class EventTarget {
    #bus;
    constructor(bus){this.#bus=bus??new PSDKEventDispatcher();}
    get eventDispatcher(){return this.#bus;}
    addEventListener(type,fn){return this.#bus.addEventListener(type,fn);}
    removeEventListener(type,fn){this.#bus.removeEventListener(type,fn);}
    dispatchEvent(event){this.#bus.dispatchEvent(event);}
}

class MediaPlayerItem {
    #resource;#config;#owner;#id;#audio;#sub;
    constructor(player,resource,id,config){this.#owner=player;this.#resource=resource;this.#id=id;this.#config=config;}
    get resource(){return this.#resource;}
    get config(){return this.#config;}
    get mediaPlayer(){return this.#owner;}
    get resourceId(){return this.#id;}
    get isLive(){return this.#owner.source.getTimeline()?.complete===false;}
    get isDynamic(){return this.profiles.length>1;}
    get isProtected(){return this.drmMetadataInfos.length!==0 || !!this.#owner.stream.video.mediaKeys;}
    get drmMetadataInfos(){return this.#resource.metadata?.getObject("drmMetadataInfos")??[];}
    get hasAlternateAudio(){return this.audioTracks.length>1;}
    get audioTracks(){
        const src=this.#owner.source;
        return Array.from({length:src.getTrackCount(0,"audio")},(_,i)=>{
            const t=src.getTrackInfo(0,"audio",i);
            return new AudioTrack(t.description,t.language,t.defaultTrack,t.autoSelect,t.pid);
        });
    }
    get selectedAudioTrack(){return this.#audio??this.audioTracks.find(t=>t.isDefault)??this.audioTracks[0]??null;}
    selectAudioTrack(track){
        const index=this.audioTracks.findIndex(t=>t.equals(track));
        if(this.#owner.source.selectTrack(0,"audio",index).result) throw new PSDKError(16);
        this.#audio=track;this.#owner.dispatchEvent(new events.MediaPlayerItemEvent(115,this));
    }
    get closedCaptionsTracks(){
        const src=this.#owner.source;
        return Array.from({length:src.getTrackCount(0,"subtitles")},(_,i)=>{
            const t=src.getTrackInfo(0,"subtitles",i);
            return new ClosedCaptionsTrack(t.description,t.language,t.defaultTrack,t.autoSelect,2,t.forced);
        });
    }
    get hasClosedCaptions(){return this.closedCaptionsTracks.length>0;}
    get selectedClosedCaptionsTrack(){return this.#sub??this.closedCaptionsTracks.find(t=>t.isDefault)??null;}
    selectClosedCaptionsTrack(track) {
        const index=this.closedCaptionsTracks.findIndex(t=>t.equals(track));
        if (this.#owner.source.selectTrack(0,"subtitles",index).result) throw new PSDKError(6);
        this.#sub=track;this.#owner.dispatchEvent(new events.MediaPlayerItemEvent(114,this));
    }
    get timedMetadata(){
        return this.#owner.source.periods.flatMap((p,i)=>p.tags.map((t,j)=>new TimedMetadata(0,
            (t.localTime-p.local+p.start)*1000,i+":"+j,t.data.split(":")[0],t.data,new Metadata())));
    }
    get hasTimedMetadata(){return this.timedMetadata.length>0;}
    get profiles(){
        const src=this.#owner.source;
        return Array.from({length:src.getABRProfileCount(0)},(_,i)=>{
            const p=src.getABRProfileInfoAtIndex(0,i);
            return new Profile(p.bitsPerSecond,p.width,p.height);
        });
    }
    get selectedProfile(){
        const video=this.#owner.stream.video;
        return this.profiles.find(p=>p.width===video.videoWidth&&p.height===video.videoHeight)??null;
    }
    get isTrickPlaySupported(){return this.#owner.stream.video.seekable.length>0;}
    get availablePlaybackRates(){return this.isTrickPlaySupported?[-4,-2,0,0.5,1,1.5,2,4]:[0,1];}
    get selectedPlaybackRate(){return this.#owner.rate;}
}

export function tvPlayback(native,constants,drm) {
    class MediaPlayer extends EventTarget {
        #status=0; #item=null; #view=null; #stream; #source; #timeline=null; #metrics; #background;
        #volume=1; #abr=new ABRControlParameters(); #buffers=new BufferControlParameters(2000,30000);
        #visibility=1; #style=new TextFormat(); #play=false; #pending=-2; #drm;
        context=null; currentTimeUpdateInterval=250;
        constructor(dispatcher) {
            super(dispatcher);
            this.#metrics=new PlaybackMetrics(this);
        }
        get stream(){return this.#stream;}
        get source(){return this.#source;}
        get currentItem(){return this.#item;}
        get timeline(){return this.#timeline;}
        get drmManager(){return this.#drm??=drm();}
        get playbackMetrics(){this.#metrics.update();return this.#metrics;}
        get status(){return this.#status;}
        #change(status,data=null){
            if(status===this.#status)return;
            this.#status=status;this.dispatchEvent(new events.MediaPlayerStatusChangeEvent(status,data,this));
        }
        get view(){return this.#view;}
        set view(v){this.#view?.attach(null);this.#view=v;v?.attach(this.#stream??null);}
        get volume(){return this.#volume;}
        set volume(v){this.#volume=Math.max(0,Math.min(1,v));if(this.stream)this.stream.volume=this.#volume;}
        get rate(){return this.stream?.video.playbackRate??-32767;}
        set rate(n){if(this.stream){this.stream.setPlaySpeed(n,0);this.dispatchEvent(new events.PlaybackRateEvent(119,n,this));}}
        get bufferControlParameters(){return this.#buffers;}
        set bufferControlParameters(v){
            this.#buffers=v;
            if(this.stream){this.stream.initialBufferTime=v.initialBufferTime/1000;this.stream.bufferTime=v.playBufferTime/1000;}
        }
        get abrControlParameters(){return this.#abr;}
        set abrControlParameters(v){
            this.#abr=v;
            this.source?.setABRParameters(new AVABRParameters(v.policy,v.initialBitRate,v.minBitRate,v.maxBitRate));
        }
        get ccVisibility(){return this.#visibility;}
        set ccVisibility(v){this.#visibility=v;if(this.stream)this.stream.captionsEnabled=v===0;}
        get ccStyle(){return this.#style;}
        set ccStyle(v){this.#style=v;if(this.stream)this.stream.captionStyle=v;}
        get currentTime(){return (this.stream?.time??0)*1000;}
        get localTime(){return (this.stream?.frameTime??0)*1000;}
        get playbackRange(){return new TimeRange(0,(this.source?.getTimeline()?.virtualDuration??0)*1000);}
        get bufferedRange(){
            const back=this.stream?.backBufferLength??0;
            return new TimeRange(this.currentTime-back*1000,(back+(this.stream?.bufferLength??0))*1000);
        }
        get seekableRange(){
            const range=this.stream?.video.seekable;
            if(!range?.length)return new TimeRange(0,0);
            return new TimeRange(range.start(0)*1000,(range.end(range.length-1)-range.start(0))*1000);
        }
        #clear(){
            this.unregisterCurrentBackgroundItem();this.view?.attach(null);this.source?.dispose();
            this.#source=this.#stream=this.#item=this.#timeline=null;
            this.#metrics.reset();this.#pending=-2;this.#play=false;
        }
        reset(){this.#clear();this.#change(0);}
        release(){this.#clear();this.#view=null;this.#change(10);}
        replaceCurrentResource(resource,config=null,id=0){
            if(!resource?.isValid) throw new PSDKError(1);
            this.#clear();
            config??=PSDK.pSDK.createDefaultMediaPlayerItemConfig();
            const source=this.#source=native("AVSegmentedSource");
            const stream=this.#stream=native("AVStream",source),video=stream.video;
            this.#item=new MediaPlayerItem(this,resource,id,config);
            this.#timeline=new Timeline();
            this.#metrics.reset();
            this.bufferControlParameters=this.#buffers;this.abrControlParameters=this.#abr;
            this.volume=this.#volume;this.ccStyle=this.#style;this.ccVisibility=this.#visibility;
            stream.useHardwareDecoder=config.useHardwareDecoder;
            this.view?.attach(stream);
            source.setCuePointTags(config.adTags??[]);source.setSubscribedTags(config.subscribeTags??[]);
            const net=config.networkConfiguration;
            if(net){
                for (const [k,v] of Object.entries(net.requestHeaders()))source.addCustomHeader(k,[v]);
                source.masterUpdateInterval=net.masterUpdateInterval;source.useRedirectedUrl=net.useRedirectedUrl;
                source.networkingParams=net;
            }
            const fail=message=>{
                const data=new Metadata();data.setObject("error",new Error(message));this.#change(9,data);
            };
            source.addEventListener("avStatus",e=>{
                if(this.source!==source)return;
                if(e.notificationType==="error")fail(e.description);
                else {
                    this.dispatchEvent(new events.MediaPlayerItemEvent(112,this.#item,this));
                    if(this.status===1)this.#change(2);
                }
            });
            let last=-Infinity;
            const on=(event,fn)=>video.addEventListener(event,()=>{if(this.stream===stream)fn();});
            on("loadedmetadata",()=>{
                this.view?.markForRefresh();
                this.dispatchEvent(new events.SizeAvailableEvent(video.videoHeight,video.videoWidth,this));
                const r=performance.getEntriesByName(video.currentSrc).at(-1);
                const load=new LoadInformation(0,video.currentSrc,0,r?.transferSize??0,video.duration*1000,r?.duration??0,"","video",0);
                this.dispatchEvent(new events.LoadInformationEvent(load,this));
                if(this.#pending>=0)this.seek(this.#pending);
            });
            on("canplay",()=>{if([1,2,3,7].includes(this.status))this.#change(4);});
            on("playing",()=>this.#change(5));on("ended",()=>this.#change(8));
            on("error",()=>fail(video.error?.message??"media"));
            on("timeupdate",()=>{
                if(performance.now()-last>=this.currentTimeUpdateInterval){
                    last=performance.now();this.dispatchEvent(new events.TimeChangeEvent(this.currentTime,this));
                }
            });
            this.#change(1);
            source.load(resource.url,resource.type===1?"HLS":"video",id);
        }
        replaceCurrentItem(item){this.replaceCurrentResource(item.resource,item.config,item.resourceId);}
        registerCurrentItemInBackground(config){
            if(!this.#item)throw new PSDKError(3);
            this.unregisterCurrentBackgroundItem();
            this.#background=new MediaPlayer();this.#background.replaceCurrentResource(this.#item.resource,config);
        }
        unregisterCurrentBackgroundItem(){this.#background?.release();this.#background=null;}
        prepareToPlay(position=-2){
            if(!this.stream)throw new PSDKError(3);
            this.#pending=position;
            this.#change(3);this.stream.video.preload="auto";
            if(this.stream.video.readyState>=1 && position>=0)this.seek(position);
            if(this.stream.video.readyState>=3)this.#change(4);
        }
        prepareBuffer(){this.prepareToPlay();}
        play(){if(!this.stream)throw new PSDKError(3);this.#play=true;this.stream.play();}
        pause(){this.#play=false;this.stream?.pause();if(this.stream)this.#change(6);}
        suspend(){this.stream?.pause();this.#change(11);}
        restore(){if(this.#play)this.play();else this.pause();}
        seek(position,local=false){
            const before=this.status;
            this.#change(7);
            this.dispatchEvent(new events.SeekEvent(124,position,this.currentTime,local,this));
            const offset=local?position+this.currentTime-this.localTime:position;
            if(this.stream?.seek(offset/1000).result!==0){this.#change(before);throw new PSDKError(15);}
            this.#change(before);
            this.dispatchEvent(new events.SeekEvent(125,position,this.currentTime,local,this));
        }
        seekToLocal(position){this.seek(position,true);}
        notifyClick(){this.dispatchEvent(new PSDKEvent(104,this));}
    }
    Object.defineProperty(MediaPlayer,"inspectInstance",{value:true});

)JS" R"JS(
    class ItemLoaderListener {
        #load; #error; #ready;
        constructor(load,error,ready){this.#load=load;this.#error=error;this.#ready=ready;}
        onLoadComplete(item){this.#load?.(item);}
        onError(code,metadata){this.#error?.(code,metadata);}
        onBufferPrepared(){this.#ready?.();}
    }
    class MediaPlayerItemLoader extends EventTarget {
        keepRebufferingForLive=false;
        #listener;
        constructor(dispatcher) {
            super(dispatcher);this.player=new MediaPlayer();
            this.player.addEventListener(118,event=>{
                this.dispatchEvent(event);
                if (event.status===2)this.#listener?.onLoadComplete(this.currentItem);
                if (event.status===4)this.#listener?.onBufferPrepared();
                if (event.status===9)this.#listener?.onError(12,event.metadata);
            });
        }
        get currentItem(){return this.player.currentItem;}
        get bufferControlParameters(){return this.player.bufferControlParameters;}
        set bufferControlParameters(v){this.player.bufferControlParameters=v;}
        get abrControlParameters(){return this.player.abrControlParameters;}
        set abrControlParameters(v){this.player.abrControlParameters=v;}
        get drmManager(){return this.player.drmManager;}
        load(resource,id,listener=null,config=null){
            this.#listener=listener;this.player.replaceCurrentResource(resource,config,id);
        }
        cancel(){this.#listener=null;this.player.reset();}
        prepareBuffer(position=-2){this.player.prepareToPlay(position);}
    }
    Object.defineProperty(MediaPlayerItemLoader,"inspectInstance",{value:true});
    class PSDK {
        static #shared;
        static get pSDK(){return PSDK.#shared??=new PSDK();}
        #device=new DeviceInformation();#app=new ApplicationInformation(globalThis.location?.origin??"","");
        #storage="";
        get deviceInformation(){return this.#device;}
        get applicationInformation(){return this.#app;}
        get currentTime(){return performance.now();}
        set localStoragePath(path){this.#storage=String(path);}
        get localStoragePath(){return this.#storage;}
        createDispatcher(){return new PSDKEventDispatcher();}
        createMediaPlayer(bus){return new MediaPlayer(bus);}
        createMediaPlayerItemLoader(bus){return new MediaPlayerItemLoader(bus);}
        createTagDecoder(type){return new tvMedia[core+".systems.decoders"].TagDecoder(type);}
        createAdAsset(...args){return new AdAsset(...args);}
        createAd(...args){return new Ad(...args);}
        createAdBreak(...args){return new AdBreak(...args);}
        createAdBreakEx(list,tracker,type){const entry=new AdBreak(list,tracker);Object.defineProperty(entry,"type",{value:type});return entry;}
        createAdBreakPlacement(...args){return new AdBreakPlacement(...args);}
        createDeleteRangeTimelineOperation(...args){return new DeleteRangeTimelineOperation(...args);}
        createMetadata(){return new Metadata();}
        createContentResolver(type){return new tvAds[timeline+".resolvers"].ShimContentResolver(type);}
        createOpportunityGenerator(type){return new tvAds[timeline+".generators"].ShimOpportunityGenerator(type);}
        createAdPolicySelector(type,item){return new tvAds[ads+".policy"].ShimAdPolicySelector(type,item);}
        createDRMMetadataInfo(manager,bytes,timestamp,listener){return manager.metadataInfo(bytes,timestamp,listener);}
        createMediaPlayerItemConfig(...args){return new MediaPlayerItemConfig(...args);}
        createDefaultMediaPlayerItemConfig(){
            return new MediaPlayerItemConfig(["#EXT-X-CUE"],["#EXT-X-CUE"],this.createDefaultContentFactory(),
                new NetworkConfiguration(),new AdvertisingMetadata(),new CustomRangeMetadata(),0);
        }
        createQOSProvider(){return new QOSProvider();}
        createDefaultContentFactory(){return new tvAds[core].ShimContentFactory();}
        pSDKErrorToString(error){return Object.entries(constants(core+".PSDKErrorCode")).find(([,v])=>v===error)?.[0]??String(error);}
        createOpportunity(...args){return new tvTimeline[timeline].Opportunity(...args);}
        createTimedMetadata(...args){return new TimedMetadata(...args);}
        createAuditudeSettings(){return new AuditudeSettings();}
        createAdvertisingMetadata(){return new AdvertisingMetadata();}
        createCustomRangeMetadata(){return new CustomRangeMetadata();}
        createDefaultBillingMetricsConfiguration(){return new BillingMetricsConfiguration();}
        createDefaultNetworkConfiguration(){return new NetworkConfiguration();}
    }
    return {[core]:{PSDK,MediaPlayer,MediaPlayerItem,MediaPlayerItemLoader,ItemLoaderListener}};
}
)JS";
}
