// Run with Node 22+ against an HTML5 export built by Flash Studio.
import assert from "node:assert/strict";
import {resolve} from "node:path";
import {pathToFileURL} from "node:url";
const load = name => import(pathToFileURL(resolve(process.argv[2],"__flashstudio",name+".js")));
const {TimeRange} = await load("streaming");
const {core,Metadata} = await load("tvmedia");
const {PSDKEventDispatcher,Timeline,events,tvTimeline,Placement}=await load("tvtimeline");
const {tvAds}=await load("tvads");
const key=core+".timeline";
const {AdBreakPlacement,DeleteRangeTimelineOperation}=tvTimeline[key+".operations"];
const {OpportunityGeneratorClient,ShimOpportunityGenerator}=tvAds[key+".generators"];
const {Ad,AdBreak}=tvTimeline[key+".advertising"];

const dispatcher=new PSDKEventDispatcher();
const seen=[];
const second=()=>seen.push("removed");
dispatcher.addEventListener(125,e=>{seen.push(e.actualPosition);dispatcher.removeEventListener(e.type,second);});
dispatcher.addEventListener(125,second);
dispatcher.dispatchEvent(new events.SeekEvent(125,4,7,true));
assert.deepEqual(seen,[7]);

const timeline=new Timeline(), range=new TimeRange(0,40);
const content=new AdBreak([new Ad("a",0,6),new Ad("b",0,3)]);
const insertion=new AdBreakPlacement(content,new Placement(1,5,0,1));
const deletion=new DeleteRangeTimelineOperation(new Placement(1,15,4,3));
timeline.apply([deletion,insertion]);
assert.equal(timeline.timelineItems[0].items[1].time,11);
assert.equal(timeline.convertToLocalTime(10),5);
assert.equal(timeline.convertToLocalTime(30),25);
assert.equal(timeline.convertToVirtualTime(25),30);
insertion.setInvalid();
timeline.apply([deletion,insertion]);
assert.equal(timeline.convertToVirtualTime(25),21);
const tags=new Metadata();
tags.setValue("DURATION","12");
const generator=new ShimOpportunityGenerator(0);
const found=[];
const client=new OpportunityGeneratorClient(timeline,op=>found.push(op));
const hold=client.hold(range);
assert(timeline.checkIfPositionIsReserved(12));
client.cancel(hold);
assert(!timeline.checkIfPositionIsReserved(12));
generator.configure({config:{adTags:["cue"]},timedMetadata:[{name:"cue",time:5,metadata:tags}]},client,0,0,range);
generator.update(3,range);
assert.equal(found.length,1);
assert.equal(found[0].placement.duration,12);
generator.cleanup();
console.log("TVSDK events, reservations, cue dispatch and timeline conversion OK");

// The same manifest parser handles master renditions, user metadata and edit points.
const {playlist,segmentedSource}=await load("avplay");
const root="https://example.invalid/path/";
const master=playlist('#EXTM3U\n#EXT-X-MEDIA:TYPE=AUDIO,NAME="VF, FR",LANGUAGE="fr",DEFAULT=YES\n#EXT-X-STREAM-INF:BANDWIDTH=1024,RESOLUTION=320x240\nlow/list.m3u8',root);
assert.equal(master.profiles[0].info.height,240);
assert.equal(master.profiles[0].uri,root+"low/list.m3u8");
assert.equal(master.tracks.audio[0].description,"VF, FR");
const sample="#EXTM3U\n#EXT-X-START:TIME-OFFSET=-1\n#EXTINF:2.5,\npart1.ts\n#EXT-X-DISCONTINUITY\n#EXT-X-CUE:ID=one\n#EXTINF:4,\npart2.ts\n#EXT-X-ENDLIST";
assert.throws(()=>playlist("#EXTM3U\n#EXTINF:-2",root));
const previousFetch=globalThis.fetch;
try {
    globalThis.fetch=async()=>new Response(sample);
    const messages=[];
    const src=segmentedSource({},{emit:(_,type,...args)=>messages.push([type,...args]),address:name=>root+name});
    src.setCuePointTags(["EXT-X-CUE"]);
    src.setSubscribedTags(["EXT-X-CUE"]);
    src.load("root.m3u8");
    src.loadManifest("insert.m3u8",123);
    await new Promise(resolve=>setImmediate(resolve));
    assert.equal(src.getMediaPreferredStartTime(),5.5);
    assert.equal(src.getPeriodInfo(1).virtualStartTime,2.5);
    assert.equal(src.getTimelineSubscribedTag(0).localTime,2.5);
    assert.equal(src.getCuePoint(1,0).dictionary.ID,"one");
    const handle=messages.find(([type])=>type==="AVManifestLoadEvent")[4];
    assert.equal(src.insertByLocalTime(0,1,handle,34,2).result,0);
    assert.equal(src.getTimeline().virtualDuration,11);
    assert.equal(src.getPeriodInfo(1).userData,34);
    assert.equal(src.removeByVirtualTime(1,7.5).result,0);
    assert.equal(src.getTimeline().virtualDuration,4.5);
    assert.equal(src.releaseManifest(handle).result,0);
    assert.notEqual(src.insertByVirtualTime(0,handle).result,0);
    src.dispose();
} finally { globalThis.fetch=previousFetch; }
console.log("Adaptive playlists, renditions, discontinuities and splices OK");

// No secrets or protected samples. Check provider dispatch, byte ownership, timeouts and refusal.
const {licenseServices}=await load("licenses");
const host={};
const {tv,flash}=licenseServices({host,bytes:b=>b.slice(),argumentError:TypeError});
const sdk=tv[core], native=flash["flash.net.drm"];
const manager=new sdk.DRMManager();
let error;
const listener=new sdk.DRMOperationCompleteListener(()=>assert.fail("Unexpected success"),code=>{error=code;});
assert.equal(native.DRMManager.isSupported,false);
await manager.initialize(listener);
assert.equal(error,3344);
const data=new Uint8Array([5,12,8]);
const byteArray={length:3,bytes:()=>data};
host.licenses={
    supported:true,
    describe:b=>({licenseID:String(b[0]),serverUrl:"https://example.invalid",policies:[]}),
    acquireLicense:async(b,setting,signal)=>{
        assert.equal(setting,1);
        assert.equal(signal.aborted,false);
        return {licenseID:String(b[0]),bytes:b};
    },
    initialize:signal=>new Promise((resolve,reject)=>signal.addEventListener("abort",()=>reject(new Error("cancel"))))
};
assert.equal(native.DRMManager.isSupported,true);
const metadata=manager.createMetadataFromBytes(byteArray);
data[0]=42;
let acquired;
await manager.acquireLicense(metadata,1,new sdk.DRMAcquireLicenseListener(value=>{acquired=value;}));
assert.equal(acquired.licenseID,"5");
const copy=acquired.toBytes();
copy[1]=0;
assert.equal(acquired.toBytes()[1],12);
manager.maxOperationTime=10;
await manager.initialize(listener);
assert.equal(error,3300);
console.log("License integration: missing provider, isolated bytes and cancellation OK");
