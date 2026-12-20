#pragma once

#include <string_view>

namespace flash::web
{
inline constexpr std::string_view devices_runtime = R"JS(import { MicrophoneEnhancedOptions } from "./streaming.js";

const clamp = (x,lo,hi) => Math.min(hi,Math.max(lo,Number(x)||0));

export function cameraControls(camera, videos, activity) {
    let previous, active=false, last=0, count=0, time=0, fps=0, level=-1, canvas, sample;
    const frame = () => videos.values().next().value;
    function pixels(rect) {
        const video=frame();
        if (!video?.videoWidth) throw new Error("No camera frame available");
        const w=camera.width|0,h=camera.height|0;
        if (w*h>16777216) throw new RangeError("Camera resolution");
        canvas ??= document.createElement("canvas");
        canvas.width=w; canvas.height=h;
        const ctx=canvas.getContext("2d",{willReadFrequently:true});
        ctx.drawImage(video,0,0,w,h);
        const area=rect.intersection(new rect.constructor(0,0,w,h));
        const values=[];
        if (!area.isEmpty()) {
            const bytes=ctx.getImageData(area.x,area.y,area.width,area.height).data;
            for (let i=0;i<bytes.length;i+=4)
                values.push(((bytes[i+3]<<24)|(bytes[i]<<16)|(bytes[i+1]<<8)|bytes[i+2])>>>0);
        }
        return [area,values];
    }
    Object.assign(camera,{
        motionLevel:50,motionTimeout:2000,keyFrameInterval:15,loopback:false,
        setMotionLevel(value, timeout=2000) {
            camera.motionLevel=clamp(value,0,100); camera.motionTimeout=Math.max(0,timeout|0);
        },
        setKeyFrameInterval(n) { camera.keyFrameInterval=clamp(n|0,1,300); },
        setLoopback(value=false) { camera.loopback=Boolean(value); },
        setCursor(value) { for(const video of videos) video.style.cursor=value?"auto":"none"; },
        drawToBitmapData(dest) { const [area,data]=pixels(dest.rect); if (data.length) dest.setVector(area,data); },
        copyToByteArray(rect,dest) { for(const color of pixels(rect)[1]) dest.writeUnsignedInt(color); },
        copyToVector(rect,dest) {
            const data=pixels(rect)[1];
            if (dest.length<data.length) throw new RangeError("Camera destination too small");
            for(let i=0;i<data.length;i++) dest[i]=data[i];
        }
    });
    Object.defineProperties(camera,{
        activityLevel:{get:()=>level},currentFPS:{get:()=>fps},
        position:{get:()=>({user:"front",environment:"back"})[frame()?.srcObject?.getVideoTracks()[0]?.getSettings().facingMode]??"unknown"}
    });
    let timer;
    function stop() {
        clearInterval(timer); previous=null; active=false; fps=count=time=0; level=-1; canvas=sample=null;
    }
    function start() {
        stop();
        sample=document.createElement("canvas");
        sample.width=32;sample.height=24;
        const ctx=sample.getContext("2d",{willReadFrequently:true});
        timer=setInterval(()=>{
            const video=frame();
            if (!video?.videoWidth) return;
            const now=performance.now(), n=video.getVideoPlaybackQuality()?.totalVideoFrames;
            if (time && n>=count) fps=(n-count)*1000/(now-time);
            count=n;time=now;
            ctx.drawImage(video,0,0,32,24);
            const bytes=ctx.getImageData(0,0,32,24).data;
            let moved=0;
            if (previous) for(let i=1;i<bytes.length;i+=4) if (Math.abs(bytes[i]-previous[i])>12) moved++;
            previous=bytes;level=moved*400/bytes.length;
            if (level>camera.motionLevel) last=now;
            const next=level>camera.motionLevel || (active && now-last<camera.motionTimeout);
            if(next!==active) activity(active=next);
        },250);
    }
    return {start,stop};
}

export function microphoneControls(mic, enhanced, input, mixer, transform, notify) {
    let gain=50, muted=true, current, generation=0, level=-1, active=false, last=0, volume=transform();
    Object.defineProperties(mic,{
        muted:{get:()=>muted},activityLevel:{get:()=>level},
        gain:{get:()=>gain,set:value=>{ gain=clamp(value,0,100); update(); }},
        soundTransform:{get:()=>volume,set:value=>{volume=value||transform();update();}}
    });
    function update() {
        if(!current) return;
        current.amp.gain.value=(gain/50)*volume.volume;
        current.pan.pan.value=clamp(volume.pan,-1,1);
    }
    function release() {
        generation++;
        if(!current) return;
        clearInterval(current.timer);
        for (const track of current.stream.getTracks()) track.stop();
        for (const node of [current.source,current.amp,current.pan,current.meter]) node.disconnect();
        muted=true;level=-1;active=false;current=null;
        window.removeEventListener("pagehide",release);
    }
    Object.assign(mic,{
        codec:enhanced?"Speex":"NellyMoser",framesPerPacket:2,encodeQuality:6,noiseSuppressionLevel:0,
        enableVAD:true,silenceLevel:10,silenceTimeout:2000,useEchoSuppression:enhanced,
        enhancedOptions:enhanced?new MicrophoneEnhancedOptions():null,
        setSilenceLevel(value,timeout=-1) { mic.silenceLevel=clamp(value,0,100); if(timeout>=0) mic.silenceTimeout=timeout|0; },
        setUseEchoSuppression(value) {
            mic.useEchoSuppression=Boolean(value);
            current?.stream.getAudioTracks()[0]?.applyConstraints(input()).catch(()=>notify("status",false));
        },
        setLoopBack(state=true) {
            release();
            if (!state) return;
            const ticket=generation,ctx=mixer();
            navigator.mediaDevices.getUserMedia({video:false,audio:input()}).then(stream=>{
                if (ticket!==generation || !ctx) { for(const track of stream.getTracks()) track.stop(); return; }
                const source=ctx.createMediaStreamSource(stream),amp=ctx.createGain(),pan=ctx.createStereoPanner(),meter=ctx.createAnalyser();
                meter.fftSize=1024;
                const wave=new Float32Array(meter.fftSize);
                source.connect(amp).connect(pan).connect(meter).connect(ctx.destination);
                const timer=setInterval(()=>{
                    meter.getFloatTimeDomainData(wave);
                    let sum=0;
                    for(const value of wave) sum+=value*value;
                    level=Math.min(100,Math.sqrt(sum/wave.length)*100);
                    const now=performance.now();
                    if(level>mic.silenceLevel) last=now;
                    const next=level>mic.silenceLevel || (active && now-last<mic.silenceTimeout);
                    if (next!==active) notify("activity",active=next);
                },100);
                current={source,amp,pan,meter,timer,stream};
                window.addEventListener("pagehide",release);
                update();muted=false;notify("status",true);
            },()=>{ if (generation===ticket) notify("status",false); });
        }
    });
}
)JS";
}
