#pragma once

#include <string_view>

namespace flash::web
{
inline constexpr std::string_view flv_runtime = R"JS(const utf8 = new TextEncoder();
const zeros = size => new Uint8Array(size);
const bytes = (...values) => Uint8Array.of(...values);
const u16 = value => bytes(value >>> 8, value);
const u32 = value => bytes(value >>> 24, value >>> 16, value >>> 8, value);
const u64 = value => concat([u32(Math.floor(value / 2 ** 32)), u32(value)]);
const view = data => new DataView(data.buffer, data.byteOffset, data.byteLength);
const number24 = (data, pos) => data[pos] * 65536 + data[pos + 1] * 256 + data[pos + 2];
const matrix = concat([u32(0x10000), zeros(12), u32(0x10000), zeros(12), u32(0x40000000)]);
const limit = 32 * 1024 * 1024;
export class LegacyFlvCodec extends Error {}

function concat(parts) {
    const data = new Uint8Array(parts.reduce((size, part) => size + part.length, 0));
    let offset = 0;
    for (const part of parts) {
        data.set(part, offset);
        offset += part.length;
    }
    return data;
}

function box(type, ...parts) {
    return concat([u32(8 + parts.reduce((size, part) => size + part.length, 0)), utf8.encode(type), ...parts]);
}

const full = (type, flags, ...parts) => box(type, u32(flags), ...parts);

function avcSize(config) {
    if (config.length < 10 || config[0] !== 1 || !(config[5] & 31)) throw new Error("Configuration AVC invalide.");
    const end = 8 + view(config).getUint16(6);
    if (end > config.length) throw new Error("SPS AVC tronqué.");
    const rbsp = [];
    for (let i = 9, zeroCount = 0; i < end; i++) {
        const byte = config[i];
        if (zeroCount === 2 && byte === 3) { zeroCount = 0; continue; }
        rbsp.push(byte);
        zeroCount = byte === 0 ? zeroCount + 1 : 0;
    }
    let offset = 0;
    const read = size => {
        if (offset + size > rbsp.length * 8) throw new Error("SPS AVC invalide.");
        let value = 0;
        for (let i = 0; i < size; i++, offset++) value = value * 2 + ((rbsp[offset >>> 3] >>> (7 - (offset & 7))) & 1);
        return value;
    };
    const ue = () => {
        let leading = 0;
        while (!read(1)) if (++leading > 31) throw new Error("SPS AVC invalide.");
        return 2 ** leading - 1 + read(leading);
    };
    const se = () => {
        const value = ue();
        return value % 2 ? (value + 1) / 2 : -value / 2;
    };
    const profile = read(8);
    read(16);
    ue();
    let chroma = 1;
    if ([44, 83, 86, 100, 110, 118, 122, 128, 134, 135, 138, 139, 144, 244].includes(profile)) {
        const format = ue();
        if (format > 3) throw new Error("Format chroma AVC invalide.");
        chroma = format === 3 && read(1) ? 0 : format;
        ue(); ue(); read(1);
        if (read(1)) {
            for (let i = 0; i < (format === 3 ? 12 : 8); i++) {
                if (!read(1)) continue;
                let last = 8, next = 8;
                for (let j = 0; j < (i < 6 ? 16 : 64); j++) {
                    if (next) next = (last + se() + 256) & 255;
                    if (next) last = next;
                }
            }
        }
    }
    ue();
    const order = ue();
    if (order === 0) ue();
    if (order === 1) {
        read(1); se(); se();
        const count = ue();
        if (count > 255) throw new Error("Ordre d’image AVC invalide.");
        for (let i = 0; i < count; i++) se();
    }
    ue(); read(1);
    let width = (ue() + 1) * 16;
    const rows = ue() + 1, frame = read(1);
    let height = rows * (2 - frame) * 16;
    if (!frame) read(1);
    read(1);
    if (read(1)) {
        width -= (ue() + ue()) * (chroma === 1 || chroma === 2 ? 2 : 1);
        height -= (ue() + ue()) * (chroma === 1 ? 2 : 1) * (2 - frame);
    }
    if (width <= 0 || height <= 0 || width > 16384 || height > 16384) throw new Error("Dimensions AVC invalides.");
    return {width, height};
}

function trackConfig(kind, data) {
    let width = 0, height = 0, timescale = 1000, channels = 0, codec;
    if (kind === "video") {
        ({width, height} = avcSize(data));
        codec = "avc1." + [...data.subarray(1, 4)].map(byte => byte.toString(16).padStart(2, "0")).join("");
    } else {
        if (data.length < 2) throw new Error("Configuration AAC tronquée.");
        const object = data[0] >>> 3, index = ((data[0] & 7) << 1) | (data[1] >>> 7);
        timescale = [96000, 88200, 64000, 48000, 44100, 32000, 24000, 22050, 16000, 12000, 11025, 8000, 7350][index];
        const layout = (data[1] >>> 3) & 15;
        channels = layout === 7 ? 8 : layout;
        if (object !== 2 || !timescale || !channels || layout > 7 || data.length > 100)
            throw new LegacyFlvCodec("Profil AAC à convertir.");
        codec = "mp4a.40.2";
    }
    return {kind, data: data.slice(), width, height, timescale, channels, codec};
}

function initSegment({kind, data, width, height, timescale, channels}) {
    const video = kind === "video";
    let entry;
    if (video) {
        entry = box("avc1", zeros(6), u16(1), zeros(16), u16(width), u16(height), u32(0x480000), u32(0x480000),
            zeros(4), u16(1), zeros(32), u16(24), u16(0xffff), box("avcC", data));
    } else {
        const descriptor = (tag, body) => concat([bytes(tag, body.length), body]);
        const config = descriptor(4, concat([bytes(0x40, 0x15), zeros(11), descriptor(5, data)]));
        const esds = descriptor(3, concat([u16(1), bytes(0), config, descriptor(6, bytes(2))]));
        entry = box("mp4a", zeros(6), u16(1), zeros(8), u16(channels), u16(16), zeros(4),
            u32(Math.min(timescale, 65535) * 65536), full("esds", 0, esds));
    }
    const mvhd = full("mvhd", 0, zeros(8), u32(1000), zeros(4), u32(0x10000), u16(0x100), zeros(10), matrix, zeros(24), u32(2));
    const tkhd = full("tkhd", 7, zeros(8), u32(1), zeros(20), u16(video ? 0 : 0x100), zeros(2),
        matrix, u32(width * 65536), u32(height * 65536));
    const mdhd = full("mdhd", 0, zeros(8), u32(timescale), zeros(4), u16(0x55c4), zeros(2));
    const hdlr = full("hdlr", 0, zeros(4), utf8.encode(video ? "vide" : "soun"), zeros(13));
    const dinf = box("dinf", full("dref", 0, u32(1), full("url ", 1)));
    const stbl = box("stbl", full("stsd", 0, u32(1), entry), full("stts", 0, zeros(4)), full("stsc", 0, zeros(4)),
        full("stsz", 0, zeros(8)), full("stco", 0, zeros(4)));
    const minf = box("minf", video ? full("vmhd", 1, zeros(8)) : full("smhd", 0, zeros(4)), dinf, stbl);
    const trex = full("trex", 0, u32(1), u32(1), zeros(12));
    return concat([box("ftyp", utf8.encode("iso6"), u32(1), utf8.encode("iso6isommp41")),
        box("moov", mvhd, box("trak", tkhd, box("mdia", mdhd, hdlr, minf)), box("mvex", trex))]);
}

function fragment(samples, sequence) {
    const durations = new Uint8Array(samples.length * 16), table = view(durations);
    for (let i = 0; i < samples.length; i++) {
        const sample = samples[i], row = i * 16;
        table.setUint32(row, sample.duration);
        table.setUint32(row + 4, sample.data.length);
        table.setUint32(row + 8, sample.key ? 0x02000000 : 0x01010000);
        table.setInt32(row + 12, sample.composition);
    }
    const offset = u32(0);
    const moof = box("moof", full("mfhd", 0, u32(sequence)), box("traf",
        full("tfhd", 0x020000, u32(1)), full("tfdt", 0x01000000, u64(samples[0].dts)),
        full("trun", 0x01000f01, u32(samples.length), offset, durations)));
    view(moof).setUint32(moof.length - durations.length - 4, moof.length + 8);
    return concat([moof, u32(8 + samples.reduce((size, sample) => size + sample.data.length, 0)),
        utf8.encode("mdat"), ...samples.map(sample => sample.data)]);
}

)JS" R"JS(export function flvPlayback(video, {fail, metadata, readMetadata, seekPoint, bufferChanged, backBufferTime}) {
    if (typeof MediaSource === "undefined") throw new Error("MediaSource indisponible.");
    const tracks = new Map(), events = new AbortController();
    const ms = new MediaSource(), url = URL.createObjectURL(ms);
    let input = new Uint8Array(4096), first = 0, last = 0;
    let header = true, base = null, needVideo = false, needAudio = false;
    let ended = false, closed = false, pending = 0, release = [], parsedBytes = 0, flushScheduled = false;
    let sampleBytes = 0;
    const countsByType = {audio: 0, video: 0, data: 0};
    // Keep counters, never a second copy of media payloads. Bucket by decode time
    // for buffered bytes and independently by arrival time for network throughput.
    const timeline = new Map(), incoming = new Map();
    let peak = 0, windowBytes = 0;
    function account(kind, size, timestamp) {
        countsByType[kind] += size;
        const now = Math.floor(performance.now() / 100);
        let sample = incoming.get(now);
        if (!sample) {
            for (const [tick, prev] of incoming) if (tick <= now - 10) {
                windowBytes -= prev.audio + prev.video + prev.data;
                incoming.delete(tick);
            }
            incoming.set(now, sample = {audio:0, video:0, data:0});
        }
        sample[kind] += size;
        windowBytes += size;
        peak = Math.max(peak, windowBytes);
        const tick = Math.floor((timestamp - (base ?? timestamp)) / 100);
        let bucket = timeline.get(tick);
        if (!bucket) {
            if (timeline.size >= 4096) timeline.delete(timeline.keys().next().value);
            timeline.set(tick, bucket = {audio:0, video:0, data:0});
        }
        bucket[kind] += size;
    }
    function statistics() {
        const now = Math.floor(performance.now() / 100);
        const point = Math.floor(video.currentTime * 10);
        const result = {incoming:{audio:0,video:0,data:0}, buffered:{audio:0,video:0,data:0}, playback:0, dataTime:0};
        for (const [tick, sample] of incoming) if (tick > now - 10) {
            for (const kind of ["audio","video","data"]) result.incoming[kind] += sample[kind];
        }
        for (const [tick, sample] of timeline) {
            if (tick >= point) {
                for (const kind of ["audio","video","data"]) result.buffered[kind] += sample[kind];
                if (sample.data) result.dataTime = Math.max(result.dataTime,(tick-point)/10);
            }
            if (tick <= point && tick > point - 10 && !video.paused)
                result.playback += sample.audio + sample.video + sample.data;
        }
        result.current = result.incoming.audio + result.incoming.video + result.incoming.data;
        result.peak = peak;
        return result;
    }
    const listen = (target, type, callback) => target.addEventListener(type, callback, {signal: events.signal});
    const counts = () => { for (const next of release.splice(0)) next(); };
    const guarded = fn => {
        if (closed) return;
        try { fn(); } catch (error) { close(); fail(error); }
    };

    function pump() {
        if (ms.readyState !== "open" || needVideo && !tracks.has("video") || needAudio && !tracks.has("audio")) return;
        for (const track of tracks.values()) {
            if (!track.buffer) {
                const mime = track.kind + '/mp4; codecs="' + track.codec + '"';
                if (!MediaSource.isTypeSupported(mime)) throw new Error("Codec indisponible : " + track.codec);
                track.buffer = ms.addSourceBuffer(mime);
                listen(track.buffer, "updateend", () => guarded(() => { pump(); bufferChanged(); }));
                listen(track.buffer, "error", () => guarded(() => { throw new Error("Fragment média invalide."); }));
            }
            if (track.buffer.updating) continue;
            const ranges = track.buffer.buffered;
            const retention = backBufferTime();
            if (ranges.length && video.currentTime - ranges.start(0) > retention + 5) {
                track.buffer.remove(0, video.currentTime - retention);
                continue;
            }
            const data = track.queue.shift();
            if (data) {
                pending -= data.length;
                track.buffer.appendBuffer(data);
            }
        }
        if (pending < 1024 * 1024) counts();
        if (ended && tracks.size && [...tracks.values()].every(track => track.buffer && !track.buffer.updating && !track.queue.length))
            ms.endOfStream();
    }

    function enqueue(track, data) {
        if (data.length + pending > limit) throw new Error("Tampon FLV saturé.");
        track.queue.push(data);
        pending += data.length;
    }

    function addTrack(kind, config) {
        const previous = tracks.get(kind);
        const type = trackConfig(kind, config);
        if (previous) {
            if (config.length !== previous.data.length || config.some((byte, i) => byte !== previous.data[i]))
                throw new Error("Le codec a changé pendant le flux FLV.");
            return;
        }
        const track = {...type, sequence: 1, queue: [], samples: [], last: null, delta: kind === "video" ? 33 : 1024};
        tracks.set(kind, track);
        enqueue(track, initSegment(track));
    }

    function tag(type, timestamp, data, byteOffset) {
        if (type === 18) {
            account("data", data.length, timestamp);
            const info = readMetadata(data);
            if (info) metadata(info);
            return;
        }
        if (type !== 8 && type !== 9) return;
        const videoTag = type === 9, kind = videoTag ? "video" : "audio";
        account(kind, data.length, timestamp);
        const skip = videoTag ? 5 : 2;
        if (data.length < skip) throw new Error("Paquet FLV tronqué.");
        if (videoTag ? (data[0] & 15) !== 7 : (data[0] >>> 4) !== 10)
            throw new LegacyFlvCodec("Codec FLV à convertir.");
        if (data[1] === 0) { addTrack(kind, data.subarray(skip)); return; }
        if (data[1] !== 1) return;
        const track = tracks.get(kind);
        if (!track) throw new Error("Configuration de piste FLV manquante.");
        base ??= timestamp;
        let dts = Math.max(0, Math.round((timestamp - base) * track.timescale / 1000));
        const composition = videoTag ? (number24(data, 2) << 8) >> 8 : 0;
        if (track.last) {
            if (videoTag) {
                track.delta = Math.max(1, dts - track.last.dts);
            } else if (Math.abs(dts - track.last.dts - 1024) <= track.timescale * 0.003) {
                dts = track.last.dts + 1024;
            }
            track.last.duration = track.delta;
            track.samples.push(track.last);
            sampleBytes += track.last.data.length;
        }
        const key = !videoTag || data[0] >>> 4 === 1;
        track.last = {dts, duration: track.delta, key, composition, data: data.slice(skip)};
        if (seekPoint && key && (videoTag || !needVideo && !tracks.has("video")))
            seekPoint((timestamp + composition) / 1000, byteOffset);
    }

    function flush(final) {
        for (const track of tracks.values()) {
            if (final && track.last) {
                track.last.duration = track.delta;
                track.samples.push(track.last);
                track.last = null;
            }
            if (track.samples.length) {
                enqueue(track, fragment(track.samples, track.sequence++));
                track.samples = [];
            }
        }
        sampleBytes = 0;
        pump();
    }

    function append(data) {
        guarded(() => {
            if (ended) throw new Error("La séquence FLV est terminée.");
            const size = last - first + data.length;
            if (size > limit) throw new Error("Bloc FLV trop volumineux.");
            if (last + data.length > input.length) {
                if (size > input.length) {
                    const larger = new Uint8Array(Math.min(limit, Math.max(input.length * 2, size)));
                    larger.set(input.subarray(first, last));
                    input = larger;
                } else input.copyWithin(0, first, last);
                last -= first;
                first = 0;
            }
            input.set(data, last);
            last += data.length;
            let offset = first;
            const fields = view(input);
            if (header) {
                if (last < 9) return;
                if (input[0] !== 70 || input[1] !== 76 || input[2] !== 86 || input[3] !== 1)
                    throw new Error("En-tête FLV invalide.");
                offset = fields.getUint32(5);
                if (offset < 9 || offset > 65536) throw new Error("Taille d’en-tête FLV invalide.");
                if (offset + 4 > last) return;
                needVideo = Boolean(input[4] & 1);
                needAudio = Boolean(input[4] & 4);
                offset += 4;
                header = false;
            }
            while (offset + 11 <= last) {
                const size = number24(input, offset + 1), end = offset + 11 + size;
                if (end + 4 > last) break;
                if (input[offset] & 0x20 || fields.getUint32(end) !== size + 11)
                    throw new Error("Balise FLV invalide.");
                const timestamp = number24(input, offset + 4) + input[offset + 7] * 2 ** 24;
                tag(input[offset] & 31, timestamp, input.subarray(offset + 11, end), parsedBytes + offset - first);
                if (closed) return;
                offset = end + 4;
            }
            parsedBytes += offset - first;
            first = offset;
            if (first === last) first = last = 0;
            if (sampleBytes >= 1024 * 1024) flush(false);
            else if (!flushScheduled) {
                flushScheduled = true;
                queueMicrotask(() => guarded(() => {
                    flushScheduled = false;
                    if (!ended) flush(false);
                }));
            }
        });
    }

    function close() {
        if (closed) return;
        closed = true;
        events.abort();
        URL.revokeObjectURL(url);
        pending = 0;
        tracks.clear();
        input = new Uint8Array(0);
        counts();
    }
    listen(ms, "sourceopen", () => guarded(pump));
    video.src = url;
    return {
        append, close,
        origin: () => base,
        hasTrack: kind => tracks.has(kind),
        configured: () => !header && tracks.size > 0 && (!needVideo || tracks.has("video")) && (!needAudio || tracks.has("audio")),
        counts: () => ({...countsByType}), statistics,
        buffered: kind => tracks.get(kind)?.buffer?.buffered,
        configs: () => [...tracks].map(([kind, track]) => [kind, track.data]),
        resumeAt(configs, timestamp) {
            header = false;
            base = timestamp;
            for (const [kind, config] of configs) addTrack(kind, config);
        },
        end() {
            guarded(() => {
                if (header || last > first || !tracks.size) throw new Error("Séquence FLV incomplète.");
                ended = true;
                flush(true);
            });
        },
        drain() {
            return pending < 1024 * 1024 || closed ? Promise.resolve() : new Promise(resolve => release.push(resolve));
        },
    };
}
)JS";
}
