#pragma once

#include <string_view>

namespace flash::web
{
inline constexpr std::string_view avplay_runtime = R"JS(import { AVResult, AVTimeline, AVPeriodInfo, AVTrackInfo, AVTagData, AVCuePoint,
    AVInsertionResult, AVABRProfileInfo, AVNetworkingParams } from "./streaming.js";

const result = (code=0)=>new AVResult(code);
const duration = periods => periods.reduce((n,p)=>n+p.duration,0);
const periodAt = (periods,t) => periods.find(p=>p.start<=t && p.start+p.duration>t);
function indexPeriods(periods) {
    let pos=0;
    for (const p of periods) { p.start=pos; pos+=p.duration; }
    return periods;
}
function attributes(text) {
    const pairs={};
    for (const [,name,value] of text.matchAll(/([A-Z0-9-]+)=("[^"]*"|[^,]*)/g))
        pairs[name]=value.replace(/^"|"$/g,"");
    return pairs;
}

export function playlist(text,url,userData=0,tags=[],cues=[]) {
    const lines=text.replace(/^\uFEFF/,"").trim().split(/\r?\n/).map(x=>x.trim());
    if (lines[0]!=="#EXTM3U") throw new Error("HLS manifest expected");
    const profiles=[],tracks={},periods=[];
    let next,segmentDuration=0,local=0,target=0,preferred=0,complete=false;
    const period=()=>({url,local,start:local,duration:0,userData,tags:[],cues:[],segments:[]});
    let current=period();
    for (const line of lines) {
        if (!line) continue;
        const split=line.indexOf(":");
        const tag=split<0?line:line.slice(0,split), value=line.slice(split+1);
        if (!line.startsWith("#")) {
            const uri=new URL(line,url).href;
            if (next) {
                const [w,h]=(next.RESOLUTION??"0x0").split("x").map(Number);
                profiles.push({uri,info:new AVABRProfileInfo(Number(next.BANDWIDTH),w,h),codecs:next.CODECS});
                next=null;
            } else {
                current.segments.push({uri,duration:segmentDuration,start:local});
                current.duration+=segmentDuration; local+=segmentDuration; segmentDuration=0;
            }
        } else if (tag==="#EXT-X-STREAM-INF") next=attributes(value);
        else if (tag==="#EXT-X-MEDIA") {
            const a=attributes(value),type=a.TYPE.toLowerCase();
            (tracks[type]??=[]).push(new AVTrackInfo(a.NAME,a.LANGUAGE??"",a.DEFAULT==="YES",
                a.AUTOSELECT==="YES",a.FORCED==="YES",a.CHARACTERISTICS??"",type,tracks[type].length));
        } else if (tag==="#EXT-X-START") preferred=Number(attributes(value)["TIME-OFFSET"]);
        else if (tag==="#EXT-X-TARGETDURATION") target=Number(value);
        else if (tag==="#EXTINF") {
            segmentDuration=parseFloat(value);
            if (!(segmentDuration>=0 && Number.isFinite(segmentDuration))) throw new Error("Invalid segment duration");
        } else if (tag==="#EXT-X-ENDLIST") complete=true;
        else if (tag==="#EXT-X-DISCONTINUITY" && current.duration) {periods.push(current);current=period();}
        if (tags.includes(tag)||tags.includes(tag.slice(1))) current.tags.push(new AVTagData(line,local));
        if (cues.includes(tag)||cues.includes(tag.slice(1))) current.cues.push(new AVCuePoint(attributes(value),local));
    }
    if (current.duration || !periods.length) periods.push(current);
    return {periods,profiles,tracks,complete,target,preferred:preferred<0?Math.max(0,local+preferred):preferred};
}
function timeline(doc) {
    if (!doc) return null;
    return new AVTimeline(doc.complete?"VOD":"LIVE",0,duration(doc.periods),0,doc.periods.length-1,0,
        doc.periods.reduce((n,p)=>n+p.tags.length,0)-1,doc.complete);
}
function info(doc,i,from=i) {
    const p=doc?.periods[i];
    if (!p) return null;
    const before=doc.periods.slice(0,from).reduce((n,p)=>n+p.tags.length,0);
    return new AVPeriodInfo(p.local,p.start,p.duration,0,p.cues.length-1,before,
        before+doc.periods.slice(from,i+1).reduce((n,p)=>n+p.tags.length,0)-1,p.userData,false,doc.target);
}
function clip(periods,start,end) {
    const output=[];
    for (const p of periods) {
        const a=Math.max(start,p.start),b=Math.min(end,p.start+p.duration);
        if (a>=b) continue;
        const local=p.local+a-p.start;
        const inside=item=>item.localTime>=local && item.localTime<local+b-a;
        output.push({...p,local,duration:b-a,tags:p.tags.filter(inside),cues:p.cues.filter(inside)});
    }
    return output;
}
export function segmentedSource(view,{address,emit}) {
    const streams=new Set(),manifests=new Map(),pauses=new Map(),headers=new Headers();
    let pending=new AbortController(),doc,back,original,handle=0,bandwidth=0,params=new AVNetworkingParams(),
        hold=Infinity,follow=true,abr,cookie="",refresh=0,timer,mainUrl,sequence=0;
    let tags=[],backgroundTags=[],cues=[];
    const period=i=>doc?.periods[i];
    const byLocal=(i,t)=>period(i)?period(i).start+t-period(i).local:NaN;
    const update=()=>{ for(const stream of streams) stream.update(); };
    async function read(url,userData,subscriptions,signal) {
        const response=await fetch(url,{headers,signal,credentials:(cookie||params.useCookieHeaderForAllRequests)?"include":"same-origin"});
        if(!response.ok) throw new Error("HTTP "+response.status);
        const data=await response.text();
        return playlist(data,follow&&response.url?response.url:url,userData,subscriptions,cues);
    }
    async function manifest(url,userData,subscriptions,signal) {
        const master=await read(url,userData,subscriptions,signal);
        if (!master.profiles.length) return master;
        const sorted=[...master.profiles].sort((a,b)=>a.info.bitsPerSecond-b.info.bitsPerSecond);
        const choices=sorted.filter(p=>(!abr?.minBitsPerSecond || p.info.bitsPerSecond>=abr.minBitsPerSecond) &&
            (!abr?.maxBitsPerSecond || p.info.bitsPerSecond<=abr.maxBitsPerSecond));
        const rate=bandwidth||abr?.startBitsPerSecond||Infinity;
        const profile=choices.filter(p=>p.info.bitsPerSecond<=rate).at(-1)??choices[0]??sorted[0];
        const child=await read(profile.uri,userData,subscriptions,signal);
        return {...child,profiles:master.profiles,tracks:{...master.tracks,...child.tracks}};
    }
    function load(url,type="HLS",user=0,bg=null) {
        if(!url) return result(18);
        const id=++sequence;
        clearTimeout(timer);
        mainUrl=address(url);
        const signal=pending.signal;
        const primary=String(type).toUpperCase()==="HLS"?manifest(mainUrl,user,tags,signal):
            Promise.resolve({periods:[{url:mainUrl,local:0,start:0,duration:0,userData:user,tags:[],cues:[]}],
                tracks:{},profiles:[],complete:true,target:0,preferred:0});
        Promise.all([primary,bg?manifest(address(bg),user,backgroundTags,signal):null]).then(([main,background])=>{
            if(signal.aborted||id!==sequence) return;
            doc=main;back=background;original=main.periods.slice();
            update();emit(view,"AVStatusEvent","avStatus","complete",0,"manifest");
            if (!main.complete && refresh>0) timer=setTimeout(()=>load(url,type,user,bg),refresh*1000);
        },error=>{ if(!signal.aborted && id===sequence) emit(view,"AVStatusEvent","avStatus","error",26,error.message); });
        return result();
    }
    const remove=(a,b,restore=false)=>{
        if (!doc || !(a>=0&&b>a&&b<=duration(doc.periods))) return result(18);
        doc.periods=indexPeriods([...clip(doc.periods,0,a),...(restore?clip(original,a,b):[]),...clip(doc.periods,b,Infinity)]);
        update();return result();
    };
    function insert(t,h,user=0,replace=0) {
        const media=manifests.get(h);
        if (!media || !doc || !(t>=0 && replace>=0 && t+replace<=duration(doc.periods)))
            return new AVInsertionResult(18,-1,false);
        const left=clip(doc.periods,0,t);
        doc.periods=indexPeriods([...left,...media.periods.map(p=>({...p,userData:user})),...clip(doc.periods,t+replace,Infinity)]);
        const before=[...streams].some(s=>s.time>t);
        update();return new AVInsertionResult(0,left.length,before);
    }
    const tracks=(i,type)=>period(i)?doc.tracks[String(type).toLowerCase()]??[]:[];
    function select(i,type,n) {
        if (!tracks(i,type)[n]) return result(18);
        let selected=false;
        for (const {video} of streams) {
            const list=/audio/i.test(type)?video.audioTracks:video.textTracks;
            if (!list?.[n]) continue;
            for (let j=0;j<list.length;j++)
                if ("mode" in list[j]) list[j].mode=j===n?"showing":"disabled";
                else list[j].enabled=j===n;
            selected=true;
        }
        return result(selected?0:16);
    }
    Object.assign(view,{
        streams, pauses, load,loadWithBackgroundManifest:load,
        dispose() {
            clearTimeout(timer);pending.abort(); pending=new AbortController();
            for(const stream of streams) stream.dispose();
            manifests.clear();pauses.clear();doc=back=original=null;
        },
        loadManifest(uri,user=0,type="HLS") {
            if(type!=="HLS") return result(16);
            const signal=pending.signal;
            manifest(address(uri),user,tags,signal).then(data=>{
                if(signal.aborted) return;
                manifests.set(++handle,data);
                emit(view,"AVManifestLoadEvent","avManifestLoad",0,user,handle,duration(data.periods));
            },()=>{ if(!signal.aborted) emit(view,"AVManifestLoadEvent","avManifestLoad",26,user,-1,0); });
            return result();
        },
        releaseManifest:h=>result(manifests.delete(h)?0:18),
        setHoldAt(t){ hold=t<0?Infinity:t;return result(); },
        insertByVirtualTime:insert,insertByLocalTime:(i,t,...args)=>insert(byLocal(i,t),...args),
        removeByVirtualTime:remove,removeByVirtualTimeWithReplacement:remove,
        removeByLocalTime:(i,a,b,restore)=>remove(byLocal(i,a),byLocal(i,b),restore),
        getTimeline:()=>timeline(doc),getBackgroundTimeline:()=>timeline(back),
        getPeriodInfo:i=>info(doc,i),getBackgroundPeriodInfo:i=>info(back,i),
        getPeriodInfoWithTagsAcrossIndexes:(i,first)=>info(doc,i,first),
        getTrackCount:(i,type)=>tracks(i,type).length,getTrackInfo:(i,type,n)=>tracks(i,type)[n]??null,
        selectTrack:select,selectTrackString:(i,type,s)=>select(i,type,tracks(i,type).findIndex(t=>t.description===s||t.language===s)),
        setABRParameters(p){abr=p;return result();},
        getABRProfileCount:i=>period(i)?doc.profiles.length:0,
        getABRProfileInfoAtIndex:(i,n)=>period(i)?doc.profiles[n]?.info??null:null,
        getCuePoint:(i,n)=>period(i)?.cues[n]??null,
        setCuePointTags(list){cues=Array.from(list);return result();},
        getSubscribedTag:(i,n)=>period(i)?.tags[n]??null,
        getSubscribedTagForBackgroundManifest:(i,n)=>back?.periods[i]?.tags[n]??null,
        getTimelineSubscribedTag:n=>doc?.periods.flatMap(p=>p.tags)[n]??null,
        getTimelineSubscribedTagForBackgroundManifest:n=>back?.periods.flatMap(p=>p.tags)[n]??null,
        setSubscribedTags(list){tags=Array.from(list);return result();},
        setSubscribedTagsForBackgroundManifest(list){backgroundTags=Array.from(list);return result();},
        setBandwidth(n){if(!doc)return result(6);bandwidth=n>>>0;return result();},
        getPerceivedBandwidth:()=>bandwidth,getMediaPreferredStartTime:()=>doc?.preferred??0,
        setPauseAtPeriodEnd(i,user=0){if(!period(i))return result(18);pauses.set(i,user);return result();},
        clearPauseAtPeriodEnd(i){return result(pauses.delete(i)?0:18);},
        addCustomHeader(name,values){headers.set(name,Array.from(values).join(", "));}
    });
    return Object.defineProperties(view,{
        useRedirectedUrl:{set:x=>{follow=!!x;}},networkingParams:{get:()=>params,set:x=>{params=x;}},
        cookieHeader:{set:x=>{cookie=String(x);}},masterUpdateInterval:{set:x=>{refresh=Math.max(0,x|0);}},
        periods:{get:()=>doc?.periods??[]},hold:{get:()=>hold}
    });
}

)JS" R"JS(
export function avStream(view,source,{emit,stateValue}) {
    const video=document.createElement("video"), controller=new AbortController();
    video.playsInline=true;
    video.style.cssText="display:block;width:100%;height:100%;object-fit:fill";
    let p, state=0, hardware=true, fps=0, tick, wanted=false, current=0, hold=false, reverse,
        bufferTime=0,initialBufferTime=0,backBufferTime=0,style,caption=false;
    const listen=(name,fn)=>video.addEventListener(name,fn,{signal:controller.signal});
    function change(next) {
        if (state===next || controller.signal.aborted) return;
        state=next;
        emit(view,"AVPlayStateEvent","avPlayState",next);
    }
    function play() {
        clearInterval(reverse);
        wanted=true;
        if (p) video.play().catch(e=>{ if(e.name!=="AbortError" && wanted) {
            change(8); emit(view,"AVStatusEvent","avStatus","error",16,e.message);
        }});
        return result();
    }
    function pause() { clearInterval(reverse);wanted=false;video.pause();return result(); }
    const position=()=>p?Math.max(0,video.currentTime-p.local+p.start):0;
    function open(next,offset) {
        const reload=next.url!==p?.url;
        p=next;
        if (reload) { video.src=next.url; change(2); }
        if (offset!==video.currentTime) video.currentTime=offset;
        if (wanted && reload) play();
    }
    const update=()=>{
        const t=position();
        const active=periodAt(source.periods,t)??source.periods[0];
        if (active) open(active,active.local+Math.max(0,t-active.start));
        else {pause();video.removeAttribute("src");p=null;change(0);}
    };
    function seek(t) {
        const next=periodAt(source?.periods??[],t)??(t===duration(source?.periods??[])?source?.periods.at(-1):null);
        if (!next||t<0) return result(25);
        open(next,next.local+t-next.start);return result();
    }
    function advance() {
        if(!p) return;
        const t=position(), i=source.periods.indexOf(p);
        if(t>=source.hold&&!hold){hold=true;pause();seek(source.hold);return;}
        if(t<source.hold)hold=false;
        if (!p.duration || t<p.start+p.duration) return;
        if (source.pauses.has(i)){
            pause();emit(view,"AVPauseAtPeriodEndEvent","avPauseAtPeriodEnd",source.pauses.get(i));
            source.pauses.delete(i);
        }
        const next=source.periods[i+1];
        if (next) open(next,next.local+Math.max(0,t-next.start));
        else {pause();change(5);}
    }
    function buffers(back) {
        const t=video.currentTime,b=video.buffered;
        for(let i=0;i<b.length;i++) if (t>=b.start(i)&&t<=b.end(i)) return back?t-b.start(i):b.end(i)-t;
        return 0;
    }
    const captions=()=>{
        for (const track of video.textTracks) if (["subtitles","captions"].includes(track.kind)) {
            track.mode=caption?"showing":"disabled";
            if(style && track.activeCues) for (const cue of track.activeCues) {
                cue.snapToLines=false;cue.line=100-Math.max(0,Math.min(100,Number(style.bottomInset)||0));
            }
        }
    };
    listen("loadedmetadata",()=>{
        if (p&&!p.duration&&Number.isFinite(video.duration)) p.duration=video.duration;
        captions();change(1);
    });
    listen("playing",()=>change(3));listen("pause",()=>{if(state!==5)change(4);});
    listen("waiting",()=>change(2));listen("ended",advance);
    listen("error",()=>{if(p) {change(8);emit(view,"AVStatusEvent","avStatus","error",16,video.error?.message??"media");}});
    listen("timeupdate",()=>{
        const time=performance.now(),frames=video.getVideoPlaybackQuality?.().totalVideoFrames??0;
        if (tick && time-tick>100) fps=Math.max(0,(frames-current)*1000/(time-tick));
        tick=time; current=frames; advance();
    });
    const feed={video,attach(callback){callback(video,true);},detach(){video.remove();},
        listenForFrame(callback){
            if (video.requestVideoFrameCallback) {
                const id=video.requestVideoFrameCallback(callback);
                return ()=>video.cancelVideoFrameCallback(id);
            }
            video.addEventListener("timeupdate",callback,{once:true});
            return ()=>video.removeEventListener("timeupdate",callback);
        }};
    const preload=()=>{video.preload=bufferTime||initialBufferTime?"auto":"metadata";};
    function rewind(n) {
        if (!p||!(n>0)) return result(18);
        pause();change(7);
        reverse=setInterval(()=>{const t=position()-n/10;seek(Math.max(0,t));if(t<=0){pause();change(4);}},100);
        return result();
    }
    function fastForward(n) {
        if (!(n>0)) return result(18);
        try {video.playbackRate=n;}catch{return result(16);}
        return play();
    }
    Object.assign(view,{video,feed,update,
        dispose(){controller.abort();pause();source?.streams.delete(view);video.remove();video.removeAttribute("src");video.load();p=null;state=0;},
        play,pause,resume(){play();return true;},seek,
        step(n){pause();return seek(position()+(n|0)/(fps||30));},
        seekToLocalTime(i,t){const local=source?.periods[i];return local?seek(local.start+t-local.local):result(25);},
        seekToLivePoint:()=>seek(view.clientLivePoint),
        seekToKeyFrame(t){const status=seek(t);if(!status.result) video.fastSeek?.(video.currentTime);return status;},
        setPlaySpeed(n){if(n<0)rewind(-n);else if(!n)pause();else fastForward(n);},fastForward,rewind
    });
    Object.defineProperties(view,{
        bufferTime:{set:n=>{bufferTime=Math.max(0,n);preload();}},
        initialBufferTime:{set:n=>{initialBufferTime=Math.max(0,n);preload();}},
        backBufferTime:{set:n=>{backBufferTime=Math.max(0,n);}},
        backBufferLength:{get:()=>Math.min(buffers(true),backBufferTime||Infinity)},
        bufferLength:{get:()=>buffers(false)},time:{get:position},frameTime:{get:()=>video.currentTime},
        currentFPS:{get:()=>video.paused?0:fps},droppedFrames:{get:()=>video.getVideoPlaybackQuality?.().droppedVideoFrames??0},
        volume:{get:()=>video.volume,set:v=>{video.volume=Math.min(1,Math.max(0,v));}},
        decoderType:{get:()=>video.readyState?"browser":"undefined"},renderType:{get:()=>video.readyState?"video":"undefined"},
        playState:{get:()=>stateValue(state)},useHardwareDecoder:{get:()=>hardware,set:v=>{hardware=!!v;}},
        captionsEnabled:{get:()=>caption,set:v=>{caption=!!v;captions();}},captionStyle:{set:v=>{style=v;captions();}},
        clientLivePoint:{get:()=>video.seekable.length?video.seekable.end(video.seekable.length-1):duration(source?.periods??[])}
    });
    if(source?.streams) {source.streams.add(view);if(source.periods.length) update();}
    return view;
}
)JS";
}
