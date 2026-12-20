// Run from a page served alongside an HTML5 export. Pass a same-origin video URL.
export async function testPlayback(root,url) {
    const load=name=>import(new URL(name+".js",root));
    const {avStream,segmentedSource}=await load("avplay");
    const {core,MediaResource}=await load("tvmedia");
    const {tvPlayback}=await load("tvplay");
    const options={address:String,stateValue:state=>({state}),emit:(target,name,type,notificationType,result,description)=>{
        target.dispatchEvent(Object.assign(new Event(type),{notificationType,result,description}));
    }};
    const native=(name,src)=>name==="AVStream"?avStream(new EventTarget(),src,options):segmentedSource(new EventTarget(),options);
    const sdk=tvPlayback(native)[core].PSDK.pSDK;
    const player=sdk.createMediaPlayer(sdk.createDispatcher()), states=[];
    player.addEventListener(118,event=>states.push(event.status));
    const resource=new MediaResource(url,5,null);
    try {
        player.replaceCurrentResource(resource);
        const video=player.stream.video;
        video.muted=true;
        const wait=event=>new Promise((resolve,reject)=>{
            const timeout=setTimeout(()=>reject(new Error("Missing "+event+" in "+states)),5000);
            video.addEventListener(event,()=>{clearTimeout(timeout);resolve();},{once:true});
        });
        player.prepareToPlay();
        await wait("canplay");
        const ready=wait("playing");
        player.play();
        await ready;
        await wait("timeupdate");
        player.pause();
        const t=player.currentTime;
        const seek=wait("seeked");
        player.seek(500);
        await seek;
        if (!(t>0 && player.playbackRange.duration>=990 && Math.abs(player.currentTime-500)<5 &&
            states.includes(5) && states.includes(7) && player.playbackMetrics.time>0)) throw new Error(JSON.stringify([states,t,player.playbackRange.duration,player.currentTime,player.playbackMetrics.time]));
        return {states,elapsed:t,seek:player.currentTime,width:video.videoWidth};
    } finally {player.release();}
}
