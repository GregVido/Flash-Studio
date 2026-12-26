#pragma once
#include <string_view>

namespace flash::web
{
// Loaded only by projects opting into browser equivalents of private AVM1
// services. Standard exports retain the observed desktop player behavior.
inline constexpr std::string_view avm1_browser = R"JS(
// Only explicitly public, immutable raster responses can persist. The
// CacheStorage namespace belongs to one entry movie, never to the origin
// as a whole. Store metadata rather than keeping decoded images alive.
async function imageCache(source) {
    const slots = new Map(), limit = 8 * 1024 * 1024;
    let cache, epoch = 0, bytes = 0, pending = Promise.resolve();
    try {
        if (source.origin !== location.origin || !globalThis.caches) return;
        cache = await caches.open("flashstudio:avm1:images:" + encodeURIComponent(source.pathname));
    } catch { return; }
    function drop(url) {
        const item = slots.get(url);
        if (!item) return;
        bytes -= item.size;
        slots.delete(url);
        pending = pending.then(()=>cache.delete(url)).catch(()=>{});
    }
    function remember(url,size,until) {
        bytes += size;
        slots.set(url,{size,until});
        while (bytes > limit || slots.size > 32) drop(slots.keys().next().value);
    }
    try {
        for (const request of await cache.keys()) {
            const response = await cache.match(request);
            if (!response) continue;
            const size = Number(response.headers.get("x-bytes")), until = Number(response.headers.get("x-until"));
            if (size > 0 && size <= limit && until > Date.now()) remember(request.url,size,until);
            else await cache.delete(request);
        }
    } catch { return; }
    function eligible(url,options) {
        return url.origin === location.origin && !url.search && !url.hash && !url.username && !url.password &&
            options.method === "GET" && !options.integrity && options.headers.keys().next().done;
    }
    return {
        usage() {
            for (const [url,slot] of slots) if (slot.until <= Date.now()) drop(url);
            return bytes;
        },
        purge() {
            epoch++;
            for (const url of slots.keys()) drop(url);
        },
        async fetch(url,options,signal) {
            const request = () => fetch(url,{...options,signal});
            if (!eligible(url,options)) return {response:await request()};
            const id = epoch, key = url.href;
            const slot = slots.get(key);
            if (slot && slot.until > Date.now()) {
                const hit = await cache.match(key).catch(()=>null);
                if (hit && epoch === id) return {response:hit};
            }
            if (slot && slots.get(key) === slot) drop(key);
            const response = await request();
            const policy = response.headers.get("cache-control") || "";
            const ttl = Number(policy.match(/(?:^|,)\s*max-age=(\d+)\s*(?:,|$)/i)?.[1]) -
                Number(response.headers.get("age") || 0);
            if (response.status !== 200 || response.redirected || response.headers.has("vary") ||
                !(ttl > 0) || /private|no-store|no-cache/i.test(policy) ||
                !/\bpublic\b/i.test(policy) || !/\bimmutable\b/i.test(policy)) return {response};
            const until = Date.now()+1000*Math.min(ttl,86400);
            return {response, store(blob) {
                if (!blob.size || blob.size > limit || !/^image\/(?:png|jpeg|gif|webp)$/i.test(blob.type)) return;
                pending = pending.then(async()=>{
                    if (epoch !== id || slots.has(key) || signal.aborted) return;
                    await cache.put(key,new Response(blob,{headers:{"x-bytes":String(blob.size),"x-until":String(until)}}));
                    if (epoch !== id || signal.aborted) { await cache.delete(key); return; }
                    remember(key,blob.size,until);
                }).catch(()=>{});
                return pending;
            }};
        }
    };
}

function domainName(text) {
    if (typeof text !== "string" || !text || text.length > 255 || /[\s/?#@:<>\\%]/.test(text)) return;
    try {
        const name = new URL("https://"+text).hostname;
        if (name.length <= 253 && name.split(".").every(part=>/^[a-z0-9](?:[a-z0-9-]{0,61}[a-z0-9])?$/i.test(part)))
            return name;
    } catch {}
}

// Never expose absolute paths or load the chosen file as code.
function chooseMovie(callback) {
    if (typeof callback !== "function" || !navigator.userActivation?.isActive) return;
    const picker = document.createElement("input");
    picker.type = "file";
    picker.accept = ".swf";
    picker.oncancel = () => callback(null);
    picker.onchange = async () => {
        const file = picker.files[0];
        let name = null;
        if (file && /\.swf$/i.test(file.name) && file.size >= 8) {
            try {
                const bytes = new Uint8Array(await file.slice(0,8).arrayBuffer());
                if (/[CFZ]WS/.test(String.fromCharCode(...bytes.slice(0,3))) && bytes[3])
                    name = file.name.split(/[\\/]/).pop();
            } catch {}
        }
        callback(name);
    };
    picker.click();
}

function mesh(clip,bitmap,vertices,indices,uvt,smooth) {
    if (!clip?.view?.graphics || !bitmap || !Array.isArray(vertices) || !Array.isArray(uvt)) return;
    const count = vertices.length / 2;
    if (count < 3 || !Number.isInteger(count) || count > 32768 ||
        (uvt.length !== count*2 && uvt.length !== count*3) ||
        (indices != null && (!Array.isArray(indices) || indices.length > 98304 ||
            indices.some(i=>!Number.isInteger(i) || i < 0 || i >= count))) ||
        !(indices?.length ?? count) || (indices?.length ?? count)%3 ||
        !vertices.every(Number.isFinite) || !uvt.every(Number.isFinite)) return;
    const g = clip.view.graphics;
    g.beginBitmapFill(bitmap,null,false,Boolean(smooth));
    try { g.drawTriangles(vertices,indices,uvt); }
    finally { g.endFill(); }
}

export async function browserServices(source, fileAction, storage) {
    const cache = await imageCache(source);
    let pointer, active = false, dx = 0, dy = 0, report;
    return {
        cache,
        move() {
            if (!active) return;
            const clip = pointer?.deref();
            if (!clip || clip.detached || !clip.parent) { pointer = null; active = false; return; }
            const {mouseX,mouseY} = clip.parent.view;
            if (Number.isFinite(mouseX) && Number.isFinite(mouseY)) {
                clip.view.x = mouseX + dx;
                clip.view.y = mouseY + dy;
            }
        },
        methods(objects, bitmap) {
            return {
                "AssetCache.getDiskUsage"() { return cache?.usage(); },
                "AssetCache.purge"() { cache?.purge(); },
                "RemoteLSOUsage.getURLPageSupport"() {
                    if (report) URL.revokeObjectURL(report);
                    const body = JSON.stringify(storage(),null,2);
                    return report = URL.createObjectURL(new Blob([body],{type:"application/json"}));
                },
                "System.security.escapeDomain":domainName,
                "System.security.chooseLocalSwfPath":chooseMovie,
                "Mouse.setTrailer"(target) {
                    const clip = objects.get(target)?.clip;
                    pointer = clip?.parent && !clip.detached ? new WeakRef(clip) : null;
                },
                "Mouse.setTrailerMode"(enabled) { active = Boolean(enabled); },
                "Mouse.setTrailerPosition"(x,y) {
                    if (Number.isFinite(x) && Number.isFinite(y)) { dx=x; dy=y; }
                },
                "MovieClip.beginMeshFill"(image,...args) {
                    if (bitmap(image)) mesh(objects.get(this)?.clip,image,...args);
                },
                "flash.net.FileReference.convertToPPT"() { fileAction(this,presentation); },
                "flash.net.FileReference.deleteConvertedPPT"() { fileAction(this,null); }
            };
        }
    };
}
)JS" R"JS(
// A single image is already compressed. Store it losslessly in an OOXML
// package without a codec dependency or a second compressed image buffer.
function archive(entries) {
    const encode = new TextEncoder();
    const parts = [], directory = [];
    const table = Uint32Array.from({length:256},(_,i)=>{
        for (let bit = 0; bit < 8; bit++) i = (i>>>1) ^ ((i&1) ? 0xedb88320 : 0);
        return i;
    });
    let offset = 0, size = 0;
    for (const [path,content] of Object.entries(entries)) {
        const name = encode.encode(path);
        const data = typeof content === "string" ? encode.encode(content) : content;
        let crc = -1;
        for (const byte of data) crc = (crc>>>8)^table[(crc^byte)&255];
        const local = new DataView(new ArrayBuffer(30)), central = new DataView(new ArrayBuffer(46));
        local.setUint32(0,0x04034b50,true);
        local.setUint16(4,20,true);
        local.setUint16(12,33,true);
        local.setUint32(14,~crc,true);
        local.setUint32(18,data.length,true);
        local.setUint32(22,data.length,true);
        local.setUint16(26,name.length,true);
        central.setUint32(0,0x02014b50,true);
        central.setUint16(4,20,true);
        new Uint8Array(central.buffer).set(new Uint8Array(local.buffer,4),6);
        central.setUint32(42,offset,true);
        parts.push(local,name,data);
        directory.push(central,name);
        offset += 30+name.length+data.length;
        size += 46+name.length;
    }
    const end = new DataView(new ArrayBuffer(22));
    end.setUint32(0,0x06054b50,true);
    end.setUint16(8,directory.length/2,true);
    end.setUint16(10,directory.length/2,true);
    end.setUint32(12,size,true);
    end.setUint32(16,offset,true);
    return [...parts,...directory,end];
}

async function presentation(file,signal) {
    if (file.size > 16*1024*1024) throw Error("Image exceeds 16 MiB");
    const bytes = new Uint8Array(await file.arrayBuffer());
    if (signal.aborted) return;
    const ext = [137,80,78,71,13,10,26,10].every((v,i)=>bytes[i]===v) ? "png" :
        bytes[0]===255 && bytes[1]===216 && bytes[2]===255 ? "jpeg" : null;
    if (!ext) throw Error("Expected a PNG or JPEG image");
    const image = await createImageBitmap(file);
    const {width,height} = image;
    image.close();
    if (signal.aborted) return;
    const scale = Math.min(12192000/width,6858000/height);
    const w = Math.round(width*scale), h = Math.round(height*scale);
    const pos = '<a:off x="'+Math.floor((12192000-w)/2)+'" y="'+Math.floor((6858000-h)/2)+'"/><a:ext cx="'+w+'" cy="'+h+'"/>';
    const ns = "http://schemas.openxmlformats.org/";
    const doc = ns+"officeDocument/2006/relationships";
    const mime = "application/vnd.openxmlformats-officedocument.";
    const attrs = ' xmlns:p="'+ns+'presentationml/2006/main" xmlns:a="'+ns+'drawingml/2006/main" xmlns:r="'+doc+'"';
    function rels(...items) {
        return '<Relationships xmlns="'+ns+'package/2006/relationships">'+items.map(([type,target],i)=>
            '<Relationship Id="rId'+(i+1)+'" Type="'+doc+'/'+type+'" Target="'+target+'"/>').join("")+'</Relationships>';
    }
    const tree = '<p:spTree><p:nvGrpSpPr><p:cNvPr id="1" name="Group"/><p:cNvGrpSpPr/><p:nvPr/></p:nvGrpSpPr><p:grpSpPr/>';
    const color = '<p:clrMap bg1="lt1" tx1="dk1" bg2="lt2" tx2="dk2" accent1="accent1" accent2="accent2" accent3="accent3" accent4="accent4" accent5="accent5" accent6="accent6" hlink="hlink" folHlink="folHlink"/>';
    const picture = '<p:pic><p:nvPicPr><p:cNvPr id="2" name="Picture"/><p:cNvPicPr/><p:nvPr/></p:nvPicPr>'+
        '<p:blipFill><a:blip r:embed="rId2"/><a:stretch><a:fillRect/></a:stretch></p:blipFill>'+
        '<p:spPr><a:xfrm>'+pos+'</a:xfrm><a:prstGeom prst="rect"><a:avLst/></a:prstGeom></p:spPr></p:pic>';
    const colors = ["dk1","lt1","dk2","lt2","accent1","accent2","accent3","accent4","accent5","accent6","hlink","folHlink"]
        .map((key,i)=>'<a:'+key+'><a:srgbClr val="'+["000000","FFFFFF","142238","F2F6FF","54E6CF","91ACFF","FFB16E","B9AFFF","46709B","3C807A","006699","663399"][i]+'"/></a:'+key+'>').join("");
    const fonts = ["majorFont","minorFont"].map(key=>'<a:'+key+'><a:latin typeface="Arial"/><a:ea typeface=""/><a:cs typeface=""/></a:'+key+'>').join("");
    const fills = '<a:solidFill><a:schemeClr val="phClr"/></a:solidFill>';
    const theme = '<a:theme'+attrs+' name="Flash Studio"><a:themeElements><a:clrScheme name="Studio">'+colors+
        '</a:clrScheme><a:fontScheme name="Studio">'+fonts+'</a:fontScheme><a:fmtScheme name="Studio">'+
        '<a:fillStyleLst>'+fills.repeat(3)+'</a:fillStyleLst><a:lnStyleLst>'+('<a:ln>'+fills+'</a:ln>').repeat(3)+
        '</a:lnStyleLst><a:effectStyleLst>'+'<a:effectStyle><a:effectLst/></a:effectStyle>'.repeat(3)+
        '</a:effectStyleLst><a:bgFillStyleLst>'+fills.repeat(3)+'</a:bgFillStyleLst></a:fmtScheme></a:themeElements></a:theme>';
    const parts = {"presentation.xml":"presentation.main","slideMasters/slideMaster1.xml":"slideMaster",
        "slideLayouts/slideLayout1.xml":"slideLayout","slides/slide1.xml":"slide"};
    const types = '<Types xmlns="'+ns+'package/2006/content-types"><Default Extension="rels" ContentType="application/vnd.openxmlformats-package.relationships+xml"/>'+
        '<Default Extension="xml" ContentType="application/xml"/><Default Extension="'+ext+'" ContentType="image/'+ext+'"/>'+
        '<Override PartName="/ppt/theme/theme1.xml" ContentType="'+mime+'theme+xml"/>'+
        Object.entries(parts).map(([name,type])=>'<Override PartName="/ppt/'+name+'" ContentType="'+mime+'presentationml.'+type+'+xml"/>').join("")+'</Types>';
    const pages = archive({
        "[Content_Types].xml":types,
        "_rels/.rels":rels(["officeDocument","ppt/presentation.xml"]),
        "ppt/presentation.xml":'<p:presentation'+attrs+'><p:sldMasterIdLst><p:sldMasterId id="2147483648" r:id="rId1"/></p:sldMasterIdLst>'+
            '<p:sldIdLst><p:sldId id="256" r:id="rId2"/></p:sldIdLst><p:sldSz cx="12192000" cy="6858000"/><p:notesSz cx="6858000" cy="9144000"/></p:presentation>',
        "ppt/_rels/presentation.xml.rels":rels(["slideMaster","slideMasters/slideMaster1.xml"],["slide","slides/slide1.xml"]),
        "ppt/slideMasters/slideMaster1.xml":'<p:sldMaster'+attrs+'><p:cSld>'+tree+'</p:spTree></p:cSld>'+color+
            '<p:sldLayoutIdLst><p:sldLayoutId id="2147483649" r:id="rId1"/></p:sldLayoutIdLst></p:sldMaster>',
        "ppt/slideMasters/_rels/slideMaster1.xml.rels":rels(["slideLayout","../slideLayouts/slideLayout1.xml"],["theme","../theme/theme1.xml"]),
        "ppt/slideLayouts/slideLayout1.xml":'<p:sldLayout'+attrs+' type="blank"><p:cSld>'+tree+'</p:spTree></p:cSld></p:sldLayout>',
        "ppt/slideLayouts/_rels/slideLayout1.xml.rels":rels(["slideMaster","../slideMasters/slideMaster1.xml"]),
        "ppt/theme/theme1.xml":theme,
        "ppt/slides/slide1.xml":'<p:sld'+attrs+'><p:cSld>'+tree+picture+'</p:spTree></p:cSld></p:sld>',
        "ppt/slides/_rels/slide1.xml.rels":rels(["slideLayout","../slideLayouts/slideLayout1.xml"],["image","../media/image1."+ext]),
        ["ppt/media/image1."+ext]:bytes
    });
    return new File(pages,file.name.replace(/\.[^.]+$/,"")+".pptx",{type:mime+"presentationml.presentation"});
}
)JS";
}
