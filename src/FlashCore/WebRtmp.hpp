#pragma once

#include <string_view>

namespace flash::web
{
inline constexpr std::string_view rtmp_runtime = R"JS(const messageLimit = 0xffffff, bufferLimit = 32 * 1024 * 1024;
const u24 = (data, pos) => data[pos] * 65536 + data[pos + 1] * 256 + data[pos + 2];
const view = data => new DataView(data.buffer, data.byteOffset, data.byteLength);
const join = (first, second) => {
    if (!first.length) return second;
    const bytes = new Uint8Array(first.length + second.length);
    bytes.set(first);
    bytes.set(second, first.length);
    return bytes;
};
const word = value => {
    const data = new Uint8Array(4);
    view(data).setUint32(0, value);
    return data;
};
const defer = () => {
    let resolve, reject;
    const promise = new Promise((ok, fail) => { resolve = ok; reject = fail; });
    return {promise, resolve, reject};
};

function rtmpSocket(address, receive, closed, handshake) {
    const endpoint = new URL(address);
    endpoint.protocol = endpoint.protocol === "https:" ? "wss:" : "ws:";
    const ws = new WebSocket(endpoint);
    ws.binaryType = "arraybuffer";
    const channels = new Map();
    let input = new Uint8Array(0), begun = false, ended = false, inChunk = 128, outChunk = 128;
    let acknowledged = 0, received = 0, window = 0, allocation = 0;
    const close = error => {
        if (ended) return;
        ended = true;
        input = new Uint8Array(0);
        channels.clear();
        ws.close();
        closed(error);
    };
    const push = bytes => {
        if (ended || ws.readyState !== WebSocket.OPEN) throw new Error("Connexion RTMP fermée.");
        if (ws.bufferedAmount + bytes.length > bufferLimit) throw new Error("Tampon de transmission RTMP saturé.");
        for (let offset = 0; offset < bytes.length; offset += 256 * 1024)
            ws.send(bytes.subarray(offset, offset + 256 * 1024));
    };

    function send(type, stream, payload, timestamp = 0) {
        if (payload.length > messageLimit) throw new RangeError("Message RTMP trop volumineux.");
        timestamp >>>= 0;
        const channel = type < 8 ? 2 : type === 8 ? 4 : type === 9 ? 6 : type === 15 || type === 18 ? 5 : 3;
        const extended = timestamp >= 0xffffff;
        const stamp = extended ? 0xffffff : timestamp;
        const parts = Math.max(1, Math.ceil(payload.length / outChunk));
        const bytes = new Uint8Array(11 + payload.length + parts * (extended ? 5 : 1));
        bytes.set([channel, stamp >>> 16, stamp >>> 8, stamp, payload.length >>> 16, payload.length >>> 8, payload.length, type]);
        const fields = view(bytes);
        fields.setUint32(8, stream, true);
        let output = 12;
        for (let offset = 0, part = 0; part < parts; offset += outChunk, ++part) {
            if (part) bytes[output++] = 0xc0 | channel;
            if (extended) { fields.setUint32(output, timestamp); output += 4; }
            const chunk = payload.subarray(offset, offset + outChunk);
            bytes.set(chunk, output);
            output += chunk.length;
        }
        push(bytes);
    }

    function control(type, data) {
        const fields = view(data);
        if (type === 1 && data.length === 4) {
            const size = fields.getUint32(0);
            if (size === 0 || size > 1024 * 1024) throw new Error("Taille de bloc RTMP invalide.");
            inChunk = size;
        } else if (type === 2 && data.length === 4) {
            const message = channels.get(fields.getUint32(0));
            if (message?.body) {
                allocation -= message.length;
                message.body = null;
                message.offset = 0;
            }
        } else if (type === 4 && data.length >= 6 && fields.getUint16(0) === 6) {
            const pong = data.slice(0, 6);
            pong[1] = 7;
            send(4, 0, pong);
        } else if (type === 5 && data.length === 4) {
            window = fields.getUint32(0);
        } else if (type === 6 && data.length === 5) {
            const size = fields.getUint32(0);
            if (size) send(5, 0, word(size));
        }
    }

    function consume() {
        const fields = view(input);
        let position = 0;
        while (position < input.length && !ended) {
            let pos = position;
            const basic = input[pos++], format = basic >>> 6;
            let channel = basic & 63;
            if (channel < 2) {
                const extra = channel + 1;
                if (pos + extra > input.length) break;
                channel = 64 + input[pos] + (extra === 2 ? input[pos + 1] * 256 : 0);
                pos += extra;
            }
            const previous = channels.get(channel), continuation = format === 3 && previous?.body;
            const headerSize = [11, 7, 3, 0][format];
            if (pos + headerSize > input.length) break;
            if (format && !previous || format !== 3 && previous?.body)
                throw new Error("En-tête RTMP inattendu.");
            const stamp = format === 3 ? 0 : u24(input, pos);
            const extended = format === 3 ? previous.extended : stamp === 0xffffff;
            const length = format < 2 ? u24(input, pos + 3) : previous.length;
            const type = format < 2 ? input[pos + 6] : previous.type;
            const stream = format === 0 ? fields.getUint32(pos + 7, true) : previous.stream;
            pos += headerSize;
            if (pos + (extended ? 4 : 0) > input.length) break;
            const timestamp = extended ? fields.getUint32(pos) : stamp;
            if (extended) pos += 4;
            const offset = continuation ? previous.offset : 0;
            const size = Math.min(inChunk, length - offset);
            if (pos + size > input.length) break;
            let message = previous;
            if (!continuation) {
                if (!previous && channels.size >= 256 || allocation + length > bufferLimit)
                    throw new Error("Tampon de réception RTMP saturé.");
                const delta = format === 3 ? previous.delta : timestamp;
                const time = format === 0 ? timestamp : (previous.time + delta) >>> 0;
                message = {length, type, stream, time, delta, extended, offset: 0, body: new Uint8Array(length)};
                channels.set(channel, message);
                allocation += length;
            }
            message.body.set(input.subarray(pos, pos + size), offset);
            message.offset += size;
            position = pos + size;
            if (message.offset === length) {
                const body = message.body;
                message.body = null;
                allocation -= length;
                if (type <= 6) control(type, body);
                else receive(type, stream, body);
            }
        }
        if (!ended && position) input = input.slice(position);
    }

    ws.addEventListener("open", () => {
        const hello = new Uint8Array(1537);
        hello[0] = 3;
        view(hello).setUint32(1, Math.trunc(Date.now() / 1000));
        crypto.getRandomValues(hello.subarray(9));
        push(hello);
    });
    ws.addEventListener("message", event => {
        if (ended) return;
        try {
            const bytes = new Uint8Array(event.data);
            if (input.length + bytes.length > bufferLimit) throw new Error("Bloc RTMP trop volumineux.");
            input = join(input, bytes);
            received += bytes.length;
            if (!begun) {
                if (input.length < 3073) return;
                if (input[0] !== 3) throw new Error("Version de poignée de main RTMP inconnue.");
                const echo = input.slice(1, 1537);
                view(echo).setUint32(4, Math.trunc(Date.now() / 1000));
                push(echo);
                input = input.slice(3073);
                begun = true;
                send(1, 0, word(4096));
                outChunk = 4096;
                handshake();
            }
            consume();
            if (!ended && window && received - acknowledged >= window) {
                acknowledged = received;
                send(3, 0, word(received));
            }
        } catch (error) { close(error); }
    });
    ws.addEventListener("close", () => close(new Error("Le serveur a fermé la connexion RTMP.")));
    ws.addEventListener("error", () => close(new Error("Connexion au serveur RTMP impossible.")));
    return {send, close};
}

)JS" R"JS(export const sharedEvent = Object.freeze({use: 1, release: 2, requestChange: 3, change: 4, success: 5,
    send: 6, status: 7, clear: 8, remove: 9, requestRemove: 10, useSuccess: 11});

export function openRtmpSession(endpoint, uri, encoding, args, codec, events) {
    const connection = defer();
    const requests = new Map(), publishers = new Map(), subscriptions = new Map();
    const timeout = 12000;
    let sequence = 0, ended = false, negotiated = encoding;

    function sendCommand(stream, method, transaction, object, values, version = 0) {
        socket.send(version === 3 ? 17 : 20, stream, codec.encode(method, transaction, object, values, version));
    }
    function transaction(stream, method, object, values, version) {
        if (ended) return Promise.reject(new Error("Connexion RTMP fermée."));
        const id = ++sequence;
        return new Promise((resolve, reject) => {
            const timer = setTimeout(() => {
                requests.delete(id);
                reject(new Error("Le serveur RTMP ne répond pas à " + method + "."));
            }, timeout);
            requests.set(id, {resolve, reject, timer});
            try { sendCommand(stream, method, id, object, values, version); }
            catch (error) {
                clearTimeout(timer);
                requests.delete(id);
                reject(error);
            }
        });
    }
    const startup = setTimeout(() => socket.close(new Error("Ouverture de la connexion RTMP expirée.")), timeout);
    const socket = rtmpSocket(endpoint, (type, stream, body) => {
        if (type === 16 || type === 19) {
            const packet = codec.decodeShared(body, type);
            subscriptions.get(packet.name)?.receive(packet);
            return;
        }
        if (type !== 17 && type !== 20) return;
        const [method, id, object, ...values] = codec.decode(body, type);
        if (method === "_result" || method === "_error") {
            const request = requests.get(id);
            if (!request) return;
            clearTimeout(request.timer);
            requests.delete(id);
            if (method === "_result") request.resolve(values);
            else request.reject(values[0] ?? new Error("Commande RTMP refusée."));
        } else if (method === "onStatus" || method === "onFCUnpublish") {
            const info = values[0] ?? object;
            let publisher = publishers.get(stream);
            if (!publisher && method === "onFCUnpublish") {
                const matching = [...publishers.values()].filter(item =>
                    item.stopping && (!info?.details || item.name === info.details));
                if (matching.length === 1) publisher = matching[0];
            }
            if (publisher && info) publisher.report(info);
            else if (info) events.status(info);
        } else if (typeof method === "string") {
            Promise.resolve().then(() => events.command(method, values)).then(
                result => { if (id > 0 && !ended) sendCommand(stream, "_result", id, null, [result], negotiated); },
                error => {
                    if (id > 0 && !ended) sendCommand(stream, "_error", id, null,
                        [{code: "NetConnection.Call.Failed", level: "error", description: String(error.message ?? error)}]);
                }).catch(error => socket.close(error));
        }
    }, error => {
        ended = true;
        clearTimeout(startup);
        connection.reject(error);
        for (const request of requests.values()) {
            clearTimeout(request.timer);
            request.reject(error);
        }
        requests.clear();
        for (const publisher of publishers.values()) publisher.failed(error);
        publishers.clear();
        for (const subscriber of subscriptions.values()) subscriber.closed(error);
        subscriptions.clear();
        events.closed(error);
    }, () => {
        const destination = new URL(uri);
        const app = destination.pathname.slice(1) + destination.search;
        const info = {app, tcUrl: uri, flashVer: "LNX 32,0,0,465", objectEncoding: encoding,
            fpad: false, capabilities: 15, audioCodecs: 4071, videoCodecs: 252, videoFunction: 1};
        transaction(0, "connect", info, args, 0).then(values => {
            const reply = values.find(value => value && typeof value.code === "string") ?? values[0];
            if (reply?.code !== "NetConnection.Connect.Success")
                throw reply ?? new Error("Connexion refusée par le serveur RTMP.");
            negotiated = reply.objectEncoding === 0 ? 0 : encoding;
            clearTimeout(startup);
            connection.resolve(reply);
        }).catch(error => socket.close(error));
    });

    async function publish(name, mode, {fail, status, signal}) {
        await connection.promise;
        if (signal.aborted) throw signal.reason;
        sendCommand(0, "releaseStream", 0, null, [name]);
        sendCommand(0, "FCPublish", 0, null, [name]);
        const [stream] = await transaction(0, "createStream", null, [], 0);
        if (!Number.isInteger(stream) || stream <= 0 || stream > 0xffffffff)
            throw new Error("Le serveur RTMP a renvoyé un identifiant de flux invalide.");
        const ready = defer(), stopped = defer();
        // The unpublish acknowledgement can arrive during an asynchronous cancellation.
        stopped.promise.catch(() => {});
        let active = false, removed = false, lastMediaTimestamp = 0;
        const remove = () => {
            if (removed) return;
            removed = true;
            publishers.delete(stream);
            if (!ended) sendCommand(0, "deleteStream", 0, null, [stream]);
        };
        const abort = () => ready.reject(signal.reason);
        signal.addEventListener("abort", abort, {once: true});
        const publisher = {
            name, stopping: false,
            report(info) {
                if (info.code === "NetStream.Publish.Start") ready.resolve();
                else if (info.code === "NetStream.Unpublish.Success") stopped.resolve();
                else if (info.level === "error") this.failed(info);
                else status(info);
            },
            failed(error) {
                ready.reject(error);
                stopped.reject(error);
                if (active) fail(error);
            },
        };
        publishers.set(stream, publisher);
        const timer = setTimeout(() => ready.reject(new Error("Publication RTMP non confirmée.")), timeout);
        try {
            if (signal.aborted) throw signal.reason;
            sendCommand(stream, "publish", 0, null, [name, mode]);
            await ready.promise;
            active = true;
        } catch (error) {
            remove();
            throw error;
        } finally {
            clearTimeout(timer);
            signal.removeEventListener("abort", abort);
        }
        return {
            media(type, timestamp, payload) {
                if (type === 18)
                    payload = join(codec.metadataPrefix, payload);
                else lastMediaTimestamp = Math.max(lastMediaTimestamp, timestamp);
                socket.send(type, stream, payload, timestamp);
            },
            data(handler, values) {
                socket.send(negotiated === 3 ? 15 : 18, stream,
                    codec.encodeData(handler, values, negotiated), lastMediaTimestamp);
            },
            async stop() {
                if (!active) return;
                active = false;
                publisher.stopping = true;
                try {
                    const reply = transaction(0, "FCUnpublish", null, [name], 0);
                    await Promise.race([reply, stopped.promise]);
                } finally { remove(); }
            },
            close() { active = false; remove(); },
        };
    }

    function subscribe(name, persistent, receive, closed) {
        if (ended || subscriptions.has(name)) throw new Error("Abonnement RTMP indisponible : " + name);
        const subscriber = {receive, closed};
        subscriptions.set(name, subscriber);
        const send = (version, updates) => {
            if (subscriptions.get(name) !== subscriber) throw new Error("Abonnement RTMP fermé.");
            socket.send(negotiated === 3 ? 16 : 19, 0, codec.encodeShared(name, version, persistent, updates, negotiated));
        };
        try { send(0, [{type: sharedEvent.use}]); }
        catch (error) { subscriptions.delete(name); throw error; }
        return {send, close(version) {
            if (subscriptions.get(name) !== subscriber) return;
            try { if (!ended) send(version, [{type: sharedEvent.release}]); }
            finally { subscriptions.delete(name); }
        }};
    }

    return {
        ready: connection.promise,
        call: async (method, values, response) => {
            await connection.promise;
            if (response) return (await transaction(0, method, null, values, negotiated))[0];
            sendCommand(0, method, 0, null, values, negotiated);
        },
        publish,
        subscribe,
        close: () => socket.close(new Error("Connexion RTMP fermée.")),
    };
}

export function flvMessages(send) {
    let pending = new Uint8Array(0), header = false;
    return {
        append(data) {
            pending = join(pending, data);
            if (pending.length > bufferLimit) throw new RangeError("Bloc FLV trop volumineux.");
            let offset = 0;
            const fields = view(pending);
            if (!header) {
                if (pending.length < 9) return;
                if (pending[0] !== 70 || pending[1] !== 76 || pending[2] !== 86 || pending[3] !== 1)
                    throw new Error("En-tête FLV invalide.");
                offset = fields.getUint32(5);
                if (offset < 9 || offset > 65536) throw new Error("Taille d’en-tête FLV invalide.");
                if (offset + 4 > pending.length) return;
                offset += 4;
                header = true;
            }
            while (offset + 11 <= pending.length) {
                const length = u24(pending, offset + 1), end = offset + 11 + length;
                if (end + 4 > pending.length) break;
                if (fields.getUint32(end) !== length + 11) throw new Error("Balise FLV invalide.");
                const type = pending[offset];
                if (type === 8 || type === 9 || type === 18)
                    send(type, u24(pending, offset + 4) + pending[offset + 7] * 2 ** 24, pending.subarray(offset + 11, end));
                offset = end + 4;
            }
            if (offset) pending = pending.slice(offset);
        },
        end() {
            if (!header || pending.length) throw new Error("Séquence FLV incomplète.");
        },
    };
}
)JS";
}
