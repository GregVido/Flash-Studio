#pragma once

#include <string_view>

namespace flash::web
{
inline constexpr std::string_view text_runtime = R"JS(import {as3Errors} from "./builtins.js";
const NS = "http://www.w3.org/2000/svg";
const elements = new Set(["a", "b", "br", "em", "font", "i", "li", "p", "s", "span", "strong", "textformat", "u"]);
const discard = new Set(["script", "style", "iframe", "object", "embed", "svg", "math", "template"]);
const pixels = value => Math.max(0, Number.isFinite(Number(value)) ? Number(value) : 0);
const color = value => {
    if (typeof value === "number") return "#" + (value & 0xffffff).toString(16).padStart(6, "0");
    const css = String(value ?? "").trim();
    const hex = css.match(/^(?:#|0x)([\da-f]{1,6})$/i)?.[1] ?? css.match(/^([\da-f]{6})$/i)?.[1];
    return hex ? "#" + hex.padStart(6, "0") : css;
};

const embeddedFonts = new Map(), namedFonts = new Map(), cffFonts = new Map(), embeddedLineHeights = new Map();
const glyphReaders = new Map(), deviceFonts = new Map();

export function resolveTextFont(family, embedded, bold, italic, face = null, kind = null) {
    const name = String(family).trim(), key = name.toLowerCase();
    const familyName = bold || italic ? name.replace(/(?:\s+(?:bold|italic|oblique))+$/i, "") : name;
    const fallback = ({ _sans: "sans-serif", _serif: "serif", _typewriter: "monospace",
        "arial bold": "Arial", "arial italic": "Arial", "arial bold italic": "Arial" })[key] ?? familyName;
    if (!embedded) return fallback;
    const variant = bold && italic ? "boldItalic" : bold ? "bold" : italic ? "italic" : "regular";
    const fonts = kind === "embeddedCFF" ? cffFonts : namedFonts;
    const loaded = key === face?.fontName?.toLowerCase() && face.family ? face.family :
        fonts.get(key + ":" + variant) ?? fonts.get(key + ":regular");
    return loaded ? loaded + ", " + fallback : fallback;
}

export function isEmbeddedTextFont(name, style) {
    const key = String(name).toLowerCase() + ":" + String(style);
    return namedFonts.has(key);
}

export function isCffFont(name, style) {
    return cffFonts.has(String(name).toLowerCase() + ":" + style);
}

export function deviceFontCompatible(name, bold, italic) {
    name = String(name ?? "").trim();
    if (!name || /^_(?:sans|serif|typewriter)$/i.test(name)) return false;
    const prefix = (italic ? "italic " : "") + (bold ? "bold " : "") + "48px ";
    const key = prefix + name.toLowerCase();
    if (deviceFonts.has(key)) return deviceFonts.get(key);
    const context = (deviceFontCompatible.context ??= document.createElement("canvas").getContext("2d"));
    const sample = "AaWwMmIi170+!?Φ字";
    const compatible = ["monospace", "serif"].some(fallback => {
        context.font = prefix + fallback;
        const fallbackWidth = context.measureText(sample).width;
        context.font = prefix + JSON.stringify(name) + ", " + fallback;
        return context.measureText(sample).width !== fallbackWidth;
    });
    if (deviceFonts.size === 256) deviceFonts.clear();
    deviceFonts.set(key, compatible);
    return compatible;
}

export function embeddedGlyphIndex(family, code) {
    return glyphReaders.get(family.split(",")[0])?.(code) || 0;
}

export function embeddedFontHasGlyphs(face, text) {
    if (text == null) throw new as3Errors.TypeError("Chaîne de caractères manquante.", 2007);
    const glyphs = glyphReaders.get(face?.family);
    text = String(text);
    if (!glyphs || !text) return false;
    for (const character of text) if (!glyphs(character.codePointAt(0))) return false;
    return true;
}

)JS" R"JS(function cmapGlyphs(view, format) {
    if (format === 4) {
        if (view.byteLength < 16) return null;
        const segments = view.getUint16(6) >>> 1, start = 16 + 2 * segments;
        const deltas = start + 2 * segments, offsets = deltas + 2 * segments;
        if (!segments || offsets + 2 * segments > view.byteLength) return null;
        return code => {
            if (code > 0xffff) return false;
            let first = 0, last = segments;
            while (first < last) {
                const mid = (first + last) >>> 1;
                if (view.getUint16(14 + 2 * mid) < code) first = mid + 1;
                else last = mid;
            }
            if (first === segments) return false;
            const begin = view.getUint16(start + 2 * first);
            if (code < begin) return false;
            const delta = view.getInt16(deltas + 2 * first), at = offsets + 2 * first;
            const relative = view.getUint16(at);
            if (!relative) return (code + delta) & 0xffff;
            const index = at + relative + 2 * (code - begin);
            if (index + 2 > view.byteLength) return false;
            const glyph = view.getUint16(index);
            return glyph && ((glyph + delta) & 0xffff);
        };
    }
    if (format === 12 || format === 13) {
        if (view.byteLength < 16) return null;
        const groups = view.getUint32(12);
        if (groups > Math.floor((view.byteLength - 16) / 12)) return null;
        return code => {
            let first = 0, last = groups;
            while (first < last) {
                const mid = (first + last) >>> 1;
                if (view.getUint32(20 + 12 * mid) < code) first = mid + 1;
                else last = mid;
            }
            if (first === groups) return false;
            const at = 16 + 12 * first, begin = view.getUint32(at);
            return code >= begin && (view.getUint32(at + 8) + (format === 12 ? code - begin : 0));
        };
    }
    if (format === 0 && view.byteLength >= 262)
        return code => code < 256 && view.getUint8(6 + code);
    if (format === 6 && view.byteLength >= 10) {
        const first = view.getUint16(6), count = view.getUint16(8);
        if (10 + 2 * count > view.byteLength) return null;
        return code => code >= first && code < first + count && view.getUint16(10 + 2 * (code - first));
    }
    return null;
}

function embeddedGlyphs(bytes) {
    const font = new DataView(bytes);
    if (font.byteLength < 12) return null;
    const count = Math.min(font.getUint16(4), Math.floor((font.byteLength - 12) / 16));
    for (let i = 0; i < count; i++) {
        const record = 12 + i * 16;
        if (font.getUint32(record) !== 0x636d6170) continue;
        const start = font.getUint32(record + 8), length = font.getUint32(record + 12);
        if (length < 4 || start + length > font.byteLength) return null;
        const table = new DataView(bytes.slice(start, start + length)), maps = [];
        const records = Math.min(table.getUint16(2), Math.floor((length - 4) / 8));
        for (let index = 0; index < records; index++) {
            const at = 4 + index * 8, platform = table.getUint16(at), encoding = table.getUint16(at + 2);
            if (platform !== 0 && (platform !== 3 || ![0, 1, 10].includes(encoding))) continue;
            const offset = table.getUint32(at + 4);
            if (offset > length - 8) continue;
            const format = table.getUint16(offset), wide = format === 12 || format === 13;
            const size = wide ? table.getUint32(offset + 4) : table.getUint16(offset + 2);
            if (!size || offset + size > length) continue;
            const read = cmapGlyphs(new DataView(table.buffer, offset, size), format);
            if (read) maps.push(read);
        }
        return maps.length ? code => {
            for (const read of maps) {
                const glyph = read(code);
                if (glyph) return glyph;
            }
            return 0;
        } : null;
    }
    return null;
}

function embeddedMetrics(bytes) {
    if (bytes.byteLength < 12) return null;
    const table = new DataView(bytes);
    let units = 0, ascent = 0, descent = 0;
    const count = Math.min(table.getUint16(4), Math.floor((bytes.byteLength - 12) / 16));
    for (let i = 0; i < count; ++i) {
        const entry = 12 + i * 16, tag = table.getUint32(entry), start = table.getUint32(entry + 8);
        const length = table.getUint32(entry + 12);
        if (start + length > bytes.byteLength) continue;
        if (tag === 0x68656164 && length >= 20) units = table.getUint16(start + 18); // head
        if (tag === 0x68686561 && length >= 8) { // hhea
            ascent = table.getInt16(start + 4);
            descent = -table.getInt16(start + 6);
        }
    }
    return units && ascent > 0 && descent >= 0 ? [ascent / units, descent / units] : null;
}

export function loadFonts(scene, page) {
    const faces = [...Object.values(scene.fonts ?? {}), ...Object.values(scene.fontClasses ?? {})];
    return Promise.all(faces.filter(face => face.url).map(face => {
        const url = new URL(face.url, page).href;
        let entry = embeddedFonts.get(url);
        if (!entry) {
            const family = "flash-embedded-" + embeddedFonts.size;
            const weight = face.fontStyle.toLowerCase().includes("bold") ? "bold" : "normal";
            const style = face.fontStyle.toLowerCase().includes("italic") ? "italic" : "normal";
            const ready = fetch(url).then(response => {
                if (!response.ok) throw new Error("Police indisponible.");
                return response.arrayBuffer();
            }).then(async bytes => {
                const metrics = embeddedMetrics(bytes);
                const descriptors = { weight, style };
                if (metrics) {
                    descriptors.ascentOverride = 100 * metrics[0] + "%";
                    descriptors.descentOverride = 100 * metrics[1] + "%";
                    descriptors.lineGapOverride = "0%";
                }
                const font = await new FontFace(family, bytes, descriptors).load();
                document.fonts.add(font);
                if (metrics) embeddedLineHeights.set(family, metrics[0] + metrics[1]);
                const glyphs = embeddedGlyphs(bytes);
                if (glyphs) glyphReaders.set(family, glyphs);
                fontHeights.clear();
                return true;
            }).catch(() => false);
            entry = { family, ready };
            embeddedFonts.set(url, entry);
        }
        return entry.ready.then(loaded => {
            if (!loaded) return;
            const fonts = face.fontType === "embeddedCFF" ? cffFonts : namedFonts;
            if (face.fontName) fonts.set(face.fontName.toLowerCase() + ":" + face.fontStyle, entry.family);
            face.family = entry.family;
        });
    }));
}

export class TextFormat {
    constructor(font = null, size = null, color = null, bold = null, italic = null, underline = null, url = null,
        target = null, align = null, leftMargin = null, rightMargin = null, indent = null, leading = null) {
        Object.assign(this, {font, size, color, bold, italic, underline, url, target, align, leftMargin, rightMargin, indent, leading,
            blockIndent: null, bullet: null, kerning: null, letterSpacing: null, display: "block", tabStops: null});
    }
}

export class TextRun {
    constructor(beginIndex, endIndex, textFormat) {
        Object.assign(this, {beginIndex: beginIndex | 0, endIndex: endIndex | 0, textFormat});
    }
}

const textFormatDefaults = Object.freeze({
    font: "Times", size: 12, color: 0, bold: false, italic: false, underline: false, url: "", target: "",
    align: "left", leftMargin: 0, rightMargin: 0, indent: 0, leading: 0, blockIndent: 0,
    bullet: false, kerning: false, letterSpacing: 0, display: "block", tabStops: [],
});
const textFormatKeys = Object.keys(textFormatDefaults);
const paragraphFormatKeys = new Set(["align", "leftMargin", "rightMargin", "indent", "leading", "blockIndent", "bullet", "tabStops", "display"]);

function flashTextColor(value) {
    if (typeof value === "number") return value & 0xffffff;
    const fill = color(value);
    if (/^#[\da-f]{6}$/i.test(fill)) return parseInt(fill.slice(1), 16);
    if (CSS.supports("color", fill)) {
        measureContext.fillStyle = fill;
        const hex = measureContext.fillStyle;
        if (typeof hex === "string" && /^#[\da-f]{6}$/i.test(hex)) return parseInt(hex.slice(1), 16);
    }
    return 0;
}

function mergeTextFormat(base, changes) {
    const format = {...base};
    for (const key of textFormatKeys) {
        const value = changes?.[key];
        if (value != null) format[key] = key === "tabStops" ? Array.from(value, stop => stop | 0) :
            key === "color" ? flashTextColor(value) : value;
    }
    return format;
}

const copyTextFormat = value => Object.assign(new TextFormat(), value,
    value?.tabStops == null ? null : {tabStops: value.tabStops.slice()});
const sameFormatValue = (left, right) => left === right ||
    (Array.isArray(left) && Array.isArray(right) && left.length === right.length && left.every((value, i) => value === right[i]));
const sameTextFormat = (left, right) => left === right || textFormatKeys.every(key => sameFormatValue(left[key], right[key]));

function textRunSlice(runs, begin, end, offset = 0) {
    const result = [];
    for (const run of runs) {
        if (run.beginIndex >= end) break;
        const start = Math.max(run.beginIndex, begin), stop = Math.min(run.endIndex, end);
        if (start < stop) result.push(new TextRun(start + offset, stop + offset, run.textFormat));
    }
    return result;
}

function joinTextRuns(runs) {
    const result = [];
    for (const run of runs) {
        const last = result.at(-1);
        if (last?.endIndex === run.beginIndex && sameTextFormat(last.textFormat, run.textFormat)) last.endIndex = run.endIndex;
        else result.push(run);
    }
    return result;
}

function textRestriction(pattern) {
    if (pattern == null) return () => true;
    const tokens = [...pattern.matchAll(/\\[\s\S]|[\s\S]/g)].map(match => match[0]);
    const included = new Uint8Array(65536);
    let include = true;
    if (tokens[0] === "^") included.fill(1);
    for (let index = 0; index < tokens.length; index++) {
        const token = tokens[index];
        if (token === "^") { include = !include; continue; }
        const start = token.at(-1).charCodeAt(0);
        let end = start;
        if (tokens[index + 1] === "-" && index + 2 < tokens.length && tokens[index + 2] !== "^") {
            end = tokens[index + 2].at(-1).charCodeAt(0);
            index += 2;
        }
        if (end >= start) included.fill(include, start, end + 1);
    }
    return code => Boolean(included[code]);
}

export class TextLineMetrics {
    constructor(x, width, height, ascent, descent, leading) {
        Object.assign(this, { x: Number(x), width: Number(width), height: Number(height),
            ascent: Number(ascent), descent: Number(descent), leading: Number(leading) });
    }
}

export class StyleSheet {
    #styles = new Map();
    #listeners = new Set();
    #scheduled = false;
    #changed() {
        if (this.#scheduled || !this.#listeners.size) return;
        this.#scheduled = true;
        queueMicrotask(() => {
            this.#scheduled = false;
            for (const ref of this.#listeners) {
                const changed = ref.deref();
                if (changed) changed();
                else this.#listeners.delete(ref);
            }
        });
    }
    observe(listener) {
        const reference = new WeakRef(listener);
        this.#listeners.add(reference);
        return () => this.#listeners.delete(reference);
    }
    setStyle(name, value) {
        if (value == null) this.#styles.delete(name.toLowerCase());
        else this.#styles.set(name.toLowerCase(), { ...value });
        this.#changed();
    }
    getStyle(name) { return { ...this.#styles.get(name.toLowerCase()) }; }
    clear() { this.#styles.clear(); this.#changed(); }
    get styleNames() { return [...this.#styles.keys()]; }
    parseCSS(text) {
        for (const [, selectors, declarations] of String(text).matchAll(/([^{}]+)\{([^{}]*)\}/g)) {
            const style = {};
            for (const entry of declarations.split(";")) {
                const colon = entry.indexOf(":");
                if (colon < 0) continue;
                const key = entry.slice(0, colon).trim().replace(/-([a-z])/g, (_, c) => c.toUpperCase());
                style[key] = entry.slice(colon + 1).trim();
            }
            for (const selector of selectors.trim().split(/\s*,\s*/))
                if (/^[.]?[\w-]+$/.test(selector))
                    this.setStyle(selector, style);
        }
    }
    transform(style) {
        const format = new TextFormat();
        if (style == null) return format;
        if (style.fontFamily != null) format.font = String(style.fontFamily).split(",")[0].trim();
        for (const [css, field] of [["fontSize", "size"], ["marginLeft", "leftMargin"], ["marginRight", "rightMargin"],
            ["textIndent", "indent"], ["leading", "leading"], ["letterSpacing", "letterSpacing"]]) {
            const value = parseFloat(style[css]);
            if (Number.isFinite(value)) format[field] = value;
        }
        if (style.fontWeight != null) format.bold = String(style.fontWeight).toLowerCase() === "bold";
        if (style.fontStyle != null) format.italic = String(style.fontStyle).toLowerCase() === "italic";
        if (style.textDecoration != null) format.underline = String(style.textDecoration).toLowerCase() === "underline";
        if (style.textAlign != null) format.align = String(style.textAlign).toLowerCase();
        const fill = color(style.color);
        if (fill && CSS.supports("color", fill)) {
            measureContext.save();
            measureContext.fillStyle = fill;
            const rendered = measureContext.fillStyle;
            measureContext.restore();
            if (rendered.startsWith("#")) format.color = parseInt(rendered.slice(1), 16);
            else {
                const rgb = rendered.match(/^rgba?\((\d+),\s*(\d+),\s*(\d+)/);
                if (rgb) format.color = (+rgb[1] << 16) | (+rgb[2] << 8) | +rgb[3];
            }
        }
        return format;
    }
}

function formatting(node, style, resolveFont) {
    if (!style) return;
    const size = parseFloat(style.fontSize ?? style.size);
    if (Number.isFinite(size) && size > 0) node.style.fontSize = size + "px";
    const fill = color(style.color);
    if (fill && CSS.supports("color", fill)) node.style.color = fill;
    const family = style.fontFamily ?? style.font;
    if (family) node.style.fontFamily = resolveFont(family, style);
    if (style.bold != null || style.fontWeight) node.style.fontWeight = style.bold || style.fontWeight === "bold" ? "bold" : "normal";
    if (style.italic != null || style.fontStyle) node.style.fontStyle = style.italic || style.fontStyle === "italic" ? "italic" : "normal";
    if (style.underline != null || style.textDecoration) node.style.textDecoration = style.underline || style.textDecoration === "underline" ? "underline" : "none";
    if (style.letterSpacing != null) {
        const spacing = parseFloat(style.letterSpacing);
        if (Number.isFinite(spacing)) node.style.letterSpacing = spacing + "px";
    }
    if (style.kerning != null) node.style.fontKerning = style.kerning ? "normal" : "none";
    const align = style.textAlign ?? style.align;
    if (["left", "right", "center", "justify"].includes(align)) node.style.textAlign = align;
}

const measureContext = document.createElement("canvas").getContext("2d");
const fontHeights = new Map();
function fontSpec(style) {
    return [style.fontStyle || "normal", style.fontWeight || "normal", style.fontSize, style.fontFamily].join(" ");
}

function fontHeight(style) {
    const embedded = embeddedLineHeights.get(style.fontFamily.split(",", 1)[0]);
    if (embedded) return embedded * parseFloat(style.fontSize);
    const spec = fontSpec(style);
    if (!fontHeights.has(spec)) {
        measureContext.font = spec;
        const metrics = measureContext.measureText("M");
        const height = metrics.fontBoundingBoxAscent + metrics.fontBoundingBoxDescent;
        if (fontHeights.size >= 128) fontHeights.delete(fontHeights.keys().next().value);
        fontHeights.set(spec, height || parseFloat(style.fontSize) * 1.12);
    }
    return fontHeights.get(spec);
}

const htmlTextFormats = new WeakMap();
function setTextLink(node, href, target, emit) {
    if (href.startsWith("event:")) {
        node.href = "#";
        node.addEventListener("click", event => {
            event.preventDefault(); event.stopPropagation(); emit("link", {text: href.slice(6)});
        });
    } else if (href) {
        try {
            const url = new URL(href, location.href);
            if (url.protocol === "http:" || url.protocol === "https:") {
                node.href = url.href;
                if (target === "_blank") {
                    node.target = "_blank";
                    node.rel = "noopener noreferrer";
                }
            }
        } catch { /* Invalid Flash link. */ }
    }
}

function appendHtml(target, html, sheet, emit, multiline, resolveFont, condenseWhite, inlineImage) {
    const template = document.createElement("template");
    // Flash accepts nested text links, which the HTML parser otherwise moves outside their styled spans.
    template.innerHTML = html.replace(/<(\/?)[aA](?=[\s>])/g, "<$1flash-link");
    const add = (parent, item) => {
        if (item.nodeType === Node.TEXT_NODE) {
            parent.append(document.createTextNode(condenseWhite ? item.data.replace(/[\t\n\r ]+/g, " ") : item.data));
            return;
        }
        if (item.nodeType !== Node.ELEMENT_NODE || discard.has(item.localName)) return;
        const kind = item.localName === "flash-link" ? "a" : item.localName;
        if (kind === "img") { inlineImage(parent, item); return; }
        if (kind === "tab" || kind === "br" || kind === "sbr") {
            if (kind === "tab") parent.append(document.createTextNode("\t"));
            else if (multiline) parent.append(document.createElement("br"));
            // The HTML parser treats Flash's self-closing sbr and tab as container tags.
            for (const child of item.childNodes) add(parent, child);
            return;
        }
        if (!elements.has(kind)) {
            for (const child of item.childNodes) add(parent, child);
            return;
        }
        const node = document.createElement(kind === "font" ? "span" : kind === "textformat" ? "div" : kind);
        const parsed = {};
        if (kind === "b" || kind === "strong") parsed.bold = true;
        if (kind === "i" || kind === "em") parsed.italic = true;
        if (kind === "u") parsed.underline = true;
        if (kind === "li") parsed.bullet = true;
        if (kind === "a") { node.style.color = "inherit"; node.style.textDecoration = "none"; }
        formatting(node, sheet?.getStyle(kind), resolveFont);
        for (const name of item.classList) formatting(node, sheet?.getStyle("." + name), resolveFont);
        if (kind === "p") {
            node.style.margin = "0";
            const align = item.getAttribute("align")?.toLowerCase();
            if (["left", "right", "center", "justify"].includes(align)) parsed.align = node.style.textAlign = align;
            // Empty Flash paragraphs occupy a line, which is also used to align authored hotspots.
            if (multiline && !item.textContent && !item.querySelector("br,sbr"))
                node.append(document.createElement("br"));
        }
        if (kind === "font") {
            const size = item.getAttribute("size");
            const face = item.getAttribute("face");
            parsed.color = item.getAttribute("color");
            parsed.font = face;
            // A face can explicitly return to regular weight without canceling a surrounding <b> tag.
            if (face && !item.closest("b,strong")) parsed.bold = /\bbold\b/i.test(face);
            if (face && !item.closest("i,em")) parsed.italic = /\b(?:italic|oblique)\b/i.test(face);
            if (size && !/^[+-]/.test(size)) parsed.size = parseFloat(size);
            if (size && /^[+-]\d+(\.\d+)?$/.test(size)) parsed.sizeDelta = Number(size);
            formatting(node, parsed, resolveFont);
            // In saved SWF HTML a face can switch from the field's bold font to a regular run.
            if (face && !node.style.fontWeight && !item.closest("b,strong")) node.style.fontWeight = "normal";
            if (face && !node.style.fontStyle && !item.closest("i,em")) node.style.fontStyle = "normal";
            const spacing = parseFloat(item.getAttribute("letterspacing"));
            if (Number.isFinite(spacing)) { parsed.letterSpacing = spacing; node.style.letterSpacing = spacing + "px"; }
            const kerning = item.getAttribute("kerning");
            if (kerning === "0" || kerning === "1") {
                parsed.kerning = kerning === "1";
                node.style.fontKerning = parsed.kerning ? "normal" : "none";
            }
            if (size && /^[+-]\d+(\.\d+)?$/.test(size))
                node.style.fontSize = "calc(1em " + size[0] + " " + pixels(size.slice(1)) + "px)";
        }
        if (kind === "textformat")
            for (const [field, property] of [["leftMargin", "paddingLeft"], ["rightMargin", "paddingRight"], ["indent", "textIndent"],
                ["blockIndent", "marginLeft"], ["leading", null]]) {
                const raw = item.getAttribute(field.toLowerCase()), number = Number(raw);
                if (raw !== null && Number.isFinite(number)) {
                    parsed[field] = number;
                    if (property) node.style[property] = number + "px";
                }
            }
        if (kind === "a") {
            parsed.url = item.getAttribute("href") ?? "";
            parsed.target = item.getAttribute("target") ?? "";
            setTextLink(node, parsed.url, parsed.target, emit);
        }
        if (Object.keys(parsed).length) htmlTextFormats.set(node, parsed);
        parent.append(node);
        for (const child of item.childNodes) add(node, child);
    };
    for (const item of template.content.childNodes) add(target, item);
}

)JS" R"JS(function textSelectionRuns(content, text) {
    const only = content.firstChild;
    if (only && only === content.lastChild && only.nodeType === Node.TEXT_NODE && only.length === text.length)
        return [{ node: only, start: 0 }];
    const walker = document.createTreeWalker(content, NodeFilter.SHOW_TEXT);
    const comparable = text.replace(/\r\n/g, "\u200b\n").replace(/\r/g, "\n");
    const runs = [];
    let offset = 0;
    for (let node = walker.nextNode(); node; node = walker.nextNode()) {
        if (!node.length) continue;
        // The rendered text can have line breaks between DOM text runs.
        const start = comparable.indexOf(node.data, offset);
        if (start < 0) continue;
        runs.push({ node, start });
        offset = start + node.length;
    }
    return runs;
}

function textSelectionPoint(content, runs, index) {
    let point = [content, 0];
    for (const { node, start } of runs) {
        if (index < start) return point;
        if (index <= start + node.length) return [node, index - start];
        point = [node, node.length];
    }
    return index ? [content, content.childNodes.length] : point;
}

function textSelectionOffset(runs, node, offset, length) {
    const direct = runs.find(run => run.node === node);
    if (direct) return direct.start + offset;
    const point = document.createRange();
    point.setStart(node, offset);
    point.collapse(true);
    let previous = 0;
    for (const run of runs) {
        const relation = point.comparePoint(run.node, 0);
        if (relation >= 0) return relation === 0 ? run.start : previous;
        previous = run.start + run.node.length;
    }
    return length;
}

)JS" R"JS(function textParagraphs(text) {
    const result = [];
    let start = 0;
    for (const match of text.matchAll(/\r\n|[\r\n]/g)) {
        const end = match.index + match[0].length;
        result.push({start, end, contentEnd: match.index});
        start = end;
    }
    result.push({start, end: text.length, contentEnd: text.length});
    return result;
}

function lineOfCharacter(lines, index, length) {
    if (index < 0 || index >= length) return -1;
    let low = 0, high = lines.length - 1;
    while (low < high) {
        const middle = (low + high) >>> 1;
        if (lines[middle].end <= index) low = middle + 1;
        else high = middle;
    }
    return low;
}

// Render paragraph breaks with CSS while preserving the original UTF-16 offsets.
function visibleText(text, password) {
    const lines = text.includes("\r") ? text.replace(/\r\n/g, "\u200b\n").replace(/\r/g, "\n") : text;
    return password ? lines.replace(/[^\n\u200b]/g, "\u2022") : lines;
}

function verticalTextMetrics(style) {
    measureContext.font = fontSpec(style);
    const {fontBoundingBoxAscent, fontBoundingBoxDescent} = measureContext.measureText("M");
    if (fontBoundingBoxAscent > 0) return [fontBoundingBoxAscent, fontBoundingBoxDescent];
    const size = parseFloat(style.fontSize);
    return [size * 0.8, size * 0.2];
}

function measureTextRows(sample, text, paragraphs, left, top, wordWrap, includeCharacters) {
    const origin = sample.getBoundingClientRect();
    const style = getComputedStyle(sample);
    const [defaultAscent, defaultDescent] = verticalTextMetrics(style);
    const advance = parseFloat(style.lineHeight);
    const range = document.createRange();
    const runs = textSelectionRuns(sample, text).map(({node, start}) => ({node, start, end: start + node.length,
        metrics: verticalTextMetrics(getComputedStyle(node.parentElement))}));
    const boxes = includeCharacters ? new Float32Array(text.length * 2).fill(NaN) : null;
    const measure = (run, start, end) => {
        range.setStart(run.node, start - run.start);
        range.setEnd(run.node, end - run.start);
        return range.getBoundingClientRect();
    };
    const rows = [];
    let runIndex = 0, nextTop = top;
    const newRow = (start, end, y) => ({start, end, left: Infinity, right: -Infinity, top: y, bottom: y + advance,
        center: undefined, glyphHeight: 0, ascent: 0, descent: 0});
    for (const {start, end, contentEnd} of paragraphs) {
        let row = newRow(start, end, nextTop);
        while (runIndex < runs.length && runs[runIndex].end <= start) runIndex++;
        for (let entry = runIndex; entry < runs.length && runs[entry].start < contentEnd; entry++) {
            const run = runs[entry], limit = Math.min(contentEnd, run.end);
            for (let index = Math.max(start, run.start); index < limit;) {
                const first = measure(run, index, index + 1);
                let stop = limit;
                if (wordWrap && limit > index + 1 && measure(run, limit - 1, limit).top > first.top) {
                    // Glyphs in a single styled run share a vertical position up to the next wrap.
                    let lo = index + 1, hi = limit;
                    while (lo < hi) {
                        const mid = (lo + hi) >>> 1;
                        if (measure(run, mid, mid + 1).top > first.top) hi = mid;
                        else lo = mid + 1;
                    }
                    stop = lo;
                }
                const box = stop === index + 1 ? first : measure(run, index, stop);
                const x = box.left - origin.left + left, y = box.top - origin.top + top;
                const center = y + box.height / 2;
                if (wordWrap && row.center !== undefined && center - row.center > Math.min(box.height, row.glyphHeight) / 2) {
                    row.end = index;
                    rows.push(row);
                    row = newRow(index, end, y);
                }
                if (row.center === undefined) {
                    row.center = center;
                    row.glyphHeight = box.height;
                    row.top = y;
                    row.bottom = y + box.height;
                }
                row.left = Math.min(row.left, x);
                row.right = Math.max(row.right, x + box.width);
                row.top = Math.min(row.top, y);
                row.bottom = Math.max(row.bottom, y + box.height);
                row.ascent = Math.max(row.ascent, run.metrics[0]);
                row.descent = Math.max(row.descent, run.metrics[1]);
                if (boxes)
                    for (let char = index; char < stop; char++) {
                        const glyph = char === index ? first : measure(run, char, char + 1);
                        const offset = char * 2;
                        boxes[offset] = glyph.left - origin.left + left;
                        boxes[offset + 1] = glyph.width;
                    }
                index = stop;
            }
        }
        if (row.left === Infinity) {
            row.left = row.right = left;
            row.ascent = defaultAscent;
            row.descent = defaultDescent;
        }
        rows.push(row);
        nextTop = Math.max(row.top + advance, row.bottom);
    }
    return {rows, boxes};
}

)JS" R"JS(const cutoffTables = new Map(), renderingObservers = new Set();
let antiAlias = "default", displayMode = "lcd", maxLevel = 4;
function invalidateRendering() {
    for (const reference of renderingObservers) {
        const update = reference.deref();
        if (update) update();
        else renderingObservers.delete(reference);
    }
}
const tableKey = (name, style, colorType) => JSON.stringify([String(name).toLowerCase(), style, colorType]);
export const TextRenderer = {
    get antiAliasType() { return antiAlias; },
    set antiAliasType(value) {
        antiAlias = ["on", "default"].includes(value) ? value : "off";
        invalidateRendering();
    },
    get displayMode() { return displayMode; },
    set displayMode(value) { displayMode = value === "crt" ? "crt" : "lcd"; invalidateRendering(); },
    get maxLevel() { return maxLevel; },
    set maxLevel(value) { maxLevel = (value | 0) === 3 ? 3 : 4; invalidateRendering(); },
    setAdvancedAntiAliasingTable(fontName, style, colorType, entries) {
        if (!entries) throw new as3Errors.TypeError("Table de rendu manquante.", 2007);
        const key = tableKey(fontName, style, colorType);
        const rows = entries.map(({fontSize, insideCutoff, outsideCutoff}) =>
            ({size: Number(fontSize), bias: (Number(insideCutoff) + Number(outsideCutoff)) / 2 - 0.5}));
        if (rows.length) cutoffTables.set(key, rows.sort((a, b) => a.size - b.size));
        else cutoffTables.delete(key);
        invalidateRendering();
    },
};

function strokeBias(format) {
    if (!cutoffTables.size) return 0;
    const style = format.bold ? format.italic ? "boldItalic" : "bold" : format.italic ? "italic" : "regular";
    const colorType = Number(format.color) > 0x7fffff ? "light" : "dark";
    const rows = cutoffTables.get(tableKey(format.font, style, colorType));
    if (!rows) return 0;
    const i = rows.findIndex(row => row.size >= format.size);
    if (i <= 0) return rows.at(i).bias;
    const a = rows[i - 1], b = rows[i];
    return a.bias + (b.bias - a.bias) * (format.size - a.size) / (b.size - a.size);
}

)JS" R"JS(// BitmapData.draw is synchronous, even for text fields outside the stage.
// Resolve line breaks on a detached copy at its local size, then issue Canvas
// commands so the caller's transform, masks and alpha still apply.
const bitmapTextPlans = new WeakMap();
function bitmapTextRuns(body, width, height) {
    const sample = body.cloneNode(true), content = sample.firstElementChild;
    Object.assign(sample.style, {position:"fixed", top:"0", left:"0", width:width + "px",
        height:height + "px", visibility:"hidden", pointerEvents:"none"});
    sample.inert = true;
    content.removeAttribute("contenteditable");
    const password = content.querySelector('input[type="password"]');
    if (password) content.textContent = visibleText(password.value, true);
    document.body.append(sample);
    try {
        const runs = [], origin = sample.getBoundingClientRect();
        const walker = document.createTreeWalker(content, NodeFilter.SHOW_TEXT);
        const range = document.createRange();
        for (let text; (text = walker.nextNode());) {
            if (!text.length) continue;
            const style = getComputedStyle(text.parentElement);
            const font = fontSpec(style), [ascent] = verticalTextMetrics(style);
            const measure = (from, to) => {
                range.setStart(text, from);
                range.setEnd(text, to);
                return range.getBoundingClientRect();
            };
            for (let first = 0; first < text.length;) {
                const start = measure(first, first + 1);
                let end = text.length;
                // Split only at rendered line breaks, preserving kerning and
                // surrogate pairs within each run instead of painting glyphs.
                if (measure(end - 1, end).top > start.top) {
                    let lo = first + 1;
                    while (lo < end) {
                        const mid = (lo + end) >>> 1;
                        if (measure(mid, mid + 1).top > start.top) end = mid;
                        else lo = mid + 1;
                    }
                    end = lo;
                }
                const box = measure(first, end);
                const value = text.data.slice(first, end).replace(/[\r\n]+$/g, "");
                if (value && box.width) runs.push({value, font, color:style.color, kerning:style.fontKerning,
                    spacing:style.letterSpacing, underline:style.textDecorationLine.includes("underline"),
                    x:box.left - origin.left, y:box.top - origin.top + ascent, width:box.width});
                first = end;
            }
        }
        return runs;
    } finally { sample.remove(); }
}

export function paintTextField(node, context) {
    const width = Number(node.getAttribute("width")), height = Number(node.getAttribute("height"));
    if (!(width > 0 && height > 0)) return;
    const body = node.firstElementChild, content = body.firstElementChild;
    let runs = bitmapTextPlans.get(node);
    if (!runs) {
        runs = bitmapTextRuns(body, width, height);
        bitmapTextPlans.set(node, runs);
    }
    context.translate(Number(node.getAttribute("x")), Number(node.getAttribute("y")));
    const clip = new Path2D();
    clip.rect(0, 0, width, height);
    context.clip(clip);
    if (body.style.backgroundColor && body.style.backgroundColor !== "transparent") {
        context.fillStyle = body.style.backgroundColor;
        context.fillRect(0, 0, width, height);
    }
    if (node.hasAttribute("data-flash-border")) {
        context.strokeStyle = node.getAttribute("data-flash-border");
        context.lineWidth = 1;
        context.strokeRect(0.5, 0.5, width - 1, height - 1);
    }
    context.translate(-body.scrollLeft, -body.scrollTop);
    context.globalAlpha *= Number(content.style.opacity || 1);
    context.textBaseline = "alphabetic";
    for (const run of runs) {
        context.font = run.font;
        context.fontKerning = run.kerning;
        context.letterSpacing = run.spacing === "normal" ? "0px" : run.spacing;
        context.fillStyle = run.color;
        context.fillText(run.value, run.x, run.y);
        if (run.underline) context.fillRect(run.x, run.y + 1, run.width, 1);
    }
}

)JS" R"JS(export function createTextField(definition = {}, emit = () => {}, face, rectangle, loadInlineImage) {
    const [x, y, width, height] = (definition.bounds ?? [0, 0, 2000, 2000]).map(value => value / 20);
    const node = document.createElementNS(NS, "foreignObject");
    // Let the browser lay out text at its real font size inside a scene measured in twips.
    node.setAttribute("transform", "scale(20)");
    node.setAttribute("data-flash-text", "");
    for (const [key, value] of Object.entries({ x, y, width, height })) node.setAttribute(key, value);
    const body = document.createElement("div"), content = document.createElement("div");
    const size = (definition.height ?? 240) / 20;
    const [left, right] = (definition.margins ?? [0, 0]).map(value => value / 20);
    const gutter = 2;
    const initialFormat = mergeTextFormat(textFormatDefaults, {
        size, color: definition.fill ?? "#000000",
        align: ["left", "right", "center", "justify"][definition.alignment] ?? "left",
        font: face?.fontName,
        bold: face?.fontStyle.toLowerCase().includes("bold"), italic: face?.fontStyle.toLowerCase().includes("italic"),
        leftMargin: left, rightMargin: right, indent: (definition.indent ?? 0) / 20, leading: (definition.leading ?? 0) / 20,
    });
    const values = {
        type: definition.editable ? "input" : "dynamic", displayAsPassword: Boolean(definition.password),
        selectable: definition.selectable !== false, wordWrap: Boolean(definition.wrap), multiline: Boolean(definition.multiline),
        border: Boolean(definition.border), background: Boolean(definition.border), borderColor: 0, backgroundColor: 0xffffff,
        maxChars: definition.maximum ?? 0, styleSheet: null, autoSize: definition.autoSize ?? "none",
        embedFonts: Boolean(definition.embedFonts || definition.fontClass),
        condenseWhite: false, mouseWheelEnabled: false,
        alwaysShowSelection: false, useRichTextClipboard: false,
        antiAliasType: "normal", gridFitType: "pixel", sharpness: 0, thickness: 0,
    };
    let html = Boolean(definition.html), source = definition.text ?? "";
    let defaultFormat = initialFormat, baseFormat = initialFormat, storedRuns = null;
    let restrict = null, acceptsInput = textRestriction(null), horizontalScroll = 0, verticalScroll = 1;
    let fieldWidth = width, fieldHeight = height, horizontalShift = 0, measured, unobserve, layout, paragraphCache;
    let anchor = 0, caret = 0, selectionPending = false;
    let composition, images, renderObserver;
    let beforeEdit;
    Object.assign(body.style, {
        width: "100%", height: "100%", boxSizing: "border-box", overflow: "hidden",
    });
    Object.assign(content.style, { lineHeight: "1.12", fontFamily: "Arial, sans-serif", outline: "none", opacity: definition.alpha ?? 1 });
    body.append(content);
    node.append(body);
    const resolveFont = (family, style) => resolveTextFont(!face && family === "Times" ? "Times New Roman" : family, values.embedFonts,
        style.bold || style.fontWeight === "bold", style.italic || style.fontStyle === "italic", face);

    function measure() {
        if (measured) return measured;
        if (!source) return measured = [0, 0];
        if (!html && !storedRuns && !values.wordWrap && !/[\n\r\t]/.test(source)) {
            measureContext.font = fontSpec(content.style);
            const text = values.displayAsPassword ? "\u2022".repeat(source.length) : source;
            return measured = [measureContext.measureText(text).width + (parseFloat(content.style.textIndent) || 0) +
                text.length * (Number(baseFormat.letterSpacing) || 0),
                parseFloat(content.style.lineHeight)];
        }
        const sample = content.cloneNode(true);
        sample.removeAttribute("contenteditable");
        Object.assign(sample.style, {
            position: "absolute", visibility: "hidden", pointerEvents: "none", left: "-100000px", top: "0",
            minWidth: "0", width: "max-content",
            maxWidth: values.wordWrap ? Math.max(1, fieldWidth - paddingWidth()) + "px" : "none",
        });
        document.body.append(sample);
        const box = sample.getBoundingClientRect();
        measured = [box.width, box.height];
        sample.remove();
        return measured;
    }

    const paddingLeft = () => gutter + pixels(baseFormat.leftMargin) + pixels(baseFormat.blockIndent);
    const paddingRight = () => gutter + pixels(baseFormat.rightMargin);
    const paddingWidth = () => paddingLeft() + paddingRight();
    const passwordInput = () => values.displayAsPassword && values.type === "input" ? content.firstElementChild : null;
    const plainText = () => {
        if (!html) return source;
        if (content.isConnected) return content.innerText.replace(/\n/g, "\r");
        // Detached TextFields still expose line breaks from Flash HTML markup.
        const append = (node, parts) => {
            if (node.nodeType === Node.TEXT_NODE) parts.push(node.data);
            else if (node.nodeName === "BR") parts.push("\r");
            else {
                for (const child of node.childNodes) append(child, parts);
                if (["P", "DIV", "LI"].includes(node.nodeName) && parts.at(-1) !== "\r") parts.push("\r");
            }
        };
        const parts = [];
        for (const child of content.childNodes) append(child, parts);
        return parts.join("");
    };
    const boundedIndex = (index, length) => Math.min(length, Math.max(0, index | 0));

    function currentTextRuns(text) {
        if (storedRuns) return storedRuns;
        if (!html) return text.length ? [new TextRun(0, text.length, baseFormat)] : [];
        const formats = new WeakMap();
        const formatOf = node => {
            if (!node || node === content) return baseFormat;
            let format = formats.get(node);
            if (!format) {
                const inherited = formatOf(node.parentElement), parsed = htmlTextFormats.get(node);
                format = parsed ? mergeTextFormat(inherited, parsed) : inherited;
                if (parsed?.sizeDelta != null) format.size = Math.max(1, Number(inherited.size) + parsed.sizeDelta);
                formats.set(node, format);
            }
            return format;
        };
        const result = [];
        let last = 0;
        for (const {node, start} of textSelectionRuns(content, text)) {
            if (start > last) result.push(new TextRun(last, start, baseFormat));
            last = start + node.length;
            result.push(new TextRun(start, last, formatOf(node.parentElement)));
        }
        if (last < text.length) result.push(new TextRun(last, text.length, baseFormat));
        return joinTextRuns(result);
    }

    function formatRange(length, begin, end) {
        const start = begin === -1 ? 0 : begin | 0;
        const stop = end === -1 ? (begin === -1 ? length : start + 1) : end | 0;
        if (start < 0 || stop > length || stop < start)
            throw new as3Errors.RangeError("Plage de texte hors limites.", 2006);
        return [start, stop];
    }

    function replaceRange(text, begin, end, value, inserted = null, rerender = true) {
        const runs = currentTextRuns(text);
        const format = runs.find(run => run.endIndex > begin)?.textFormat ?? runs.at(-1)?.textFormat ?? defaultFormat;
        const additions = inserted ?? (value.length ? [new TextRun(0, value.length, format)] : []);
        const combined = [...textRunSlice(runs, 0, begin),
            ...textRunSlice(additions, 0, value.length, begin),
            ...textRunSlice(runs, end, text.length, begin + value.length - end)];
        source = text.slice(0, begin) + value + text.slice(end);
        html = false;
        storedRuns = joinTextRuns(combined);
        if (begin === text.length && value.length) defaultFormat = storedRuns.at(-1).textFormat;
        if (rerender) render();
        else { measured = layout = undefined; updateBounds(); }
    }

    function requireEditableStyles() {
        if (values.styleSheet) throw new as3Errors.Error("Le champ de texte utilise une feuille de styles.", 2009);
    }

    function syncInput(next) {
        if (html) {
            source = beforeEdit?.text ?? "";
            storedRuns = beforeEdit?.runs ?? null;
            html = false;
        }
        beforeEdit = undefined;
        const old = source;
        let from = 0, suffix = 0;
        while (from < old.length && from < next.length && old[from] === next[from]) from++;
        while (suffix < old.length - from && suffix < next.length - from &&
            old[old.length - suffix - 1] === next[next.length - suffix - 1]) suffix++;
        const entered = next.slice(from, next.length - suffix);
        let allowed = entered;
        if (restrict !== null) allowed = entered.split("").filter(char => acceptsInput(char.charCodeAt(0))).join("");
        if (values.maxChars > 0) allowed = allowed.slice(0, Math.max(0, values.maxChars - from - suffix));
        const redraw = allowed !== entered || Boolean(storedRuns) && !passwordInput();
        if (storedRuns) replaceRange(old, from, old.length - suffix, allowed, null, redraw);
        else {
            source = old.slice(0, from) + allowed + old.slice(old.length - suffix);
            if (redraw) renderContent();
            else { measured = layout = undefined; updateBounds(); }
        }
        if (redraw) field.setSelection(from + allowed.length, from + allowed.length);
        emit("change");
    }

    function renderRuns() {
        const append = (parent, run) => {
            const format = run.textFormat, piece = document.createElement(format.url ? "a" : "span");
            formatting(piece, format, resolveFont);
            if (format.url) setTextLink(piece, format.url, format.target, emit);
            piece.textContent = visibleText(source.slice(run.beginIndex, run.endIndex), values.displayAsPassword);
            parent.append(piece);
        };
        if (!storedRuns.some(run => [...paragraphFormatKeys].some(key => !sameFormatValue(run.textFormat[key], baseFormat[key])))) {
            for (const run of storedRuns) append(content, run);
            return;
        }
        for (const row of paragraphs(source)) {
            const runs = textRunSlice(storedRuns, row.start, row.contentEnd);
            const format = runs[0]?.textFormat ?? baseFormat, line = document.createElement("div");
            line.style.textAlign = format.align;
            line.style.marginInlineStart = (Number(format.leftMargin) + Number(format.blockIndent) -
                Number(baseFormat.leftMargin) - Number(baseFormat.blockIndent)) + "px";
            line.style.marginInlineEnd = (Number(format.rightMargin) - Number(baseFormat.rightMargin)) + "px";
            line.style.textIndent = Number(format.indent) + "px";
            const leading = Number(format.leading) || 0;
            line.style.lineHeight = Math.max(1, fontHeight(content.style) + leading) + "px";
            const shift = ((Number(baseFormat.leading) || 0) - leading) / 2;
            if (shift) Object.assign(line.style, {position:"relative", top:shift + "px"});
            if (format.bullet) {
                line.style.display = "list-item";
                line.style.listStylePosition = "inside";
            }
            if (format.tabStops?.[0] > 0) line.style.tabSize = format.tabStops[0] + "px";
            if (!runs.length) line.append(document.createElement("br"));
            for (const run of runs) append(line, run);
            content.append(line);
        }
    }

    function scrollRows() {
        const text = plainText();
        const rows = textLayout(text).rows;
        let lastStart = rows.findIndex(row => row.top >= rows.at(-1).bottom - field.height + gutter);
        if (lastStart < 0) lastStart = rows.length - 1;
        return {rows, max: Math.max(1, lastStart + 1)};
    }

    function applyScroll() {
        if (body.scrollLeft !== horizontalScroll) body.scrollLeft = horizontalScroll;
        if (verticalScroll <= 1) { body.scrollTop = 0; return; }
        const {rows, max} = scrollRows();
        verticalScroll = Math.min(verticalScroll, max);
        body.scrollTop = Math.max(0, rows[verticalScroll - 1].top - gutter);
    }

    function paragraphs(text) {
        if (paragraphCache?.text !== text) paragraphCache = {text, rows: textParagraphs(text)};
        return paragraphCache.rows;
    }

    function textLayout(text, includeCharacters = false) {
        const available = Number(node.getAttribute("width")) - paddingWidth();
        if (layout?.text === text && layout.available === available && (!includeCharacters || layout.boxes)) return layout;
        // Measure once in local pixels, independently of display-list transforms and focus.
        const sample = content.cloneNode(true);
        sample.removeAttribute("contenteditable");
        Object.assign(sample.style, {position: "fixed", left: "0", top: "0", visibility: "hidden",
            pointerEvents: "none", width: Math.max(1, available) + "px"});
        if (passwordInput()) sample.textContent = visibleText(text, true);
        document.body.append(sample);
        try {
            return layout = {text, available, ...measureTextRows(sample, text, paragraphs(text), paddingLeft(),
                gutter + (parseFloat(content.style.top) || 0),
                values.wordWrap, includeCharacters)};
        } finally { sample.remove(); }
    }

    const lines = text => values.wordWrap ? textLayout(text).rows : paragraphs(text);
    function checkedLine(rows, index) {
        const row = rows[index | 0];
        if (!row) throw new RangeError("Indice de ligne hors limites.");
        return row;
    }

    function atPoint(rows, x, y) {
        return rows.findIndex(row => x >= row.left && x < row.right && y >= row.top && y < row.bottom);
    }

    function readSelection() {
        const input = passwordInput();
        if (input && !selectionPending) {
            const backward = input.selectionDirection === "backward";
            anchor = backward ? input.selectionEnd : input.selectionStart;
            caret = backward ? input.selectionStart : input.selectionEnd;
            return;
        }
        const selection = document.getSelection();
        const text = plainText();
        if (selectionPending || !selection || !content.contains(selection.anchorNode) || !content.contains(selection.focusNode)) {
            anchor = Math.min(anchor, text.length);
            caret = Math.min(caret, text.length);
            return;
        }
        const runs = textSelectionRuns(content, text);
        anchor = textSelectionOffset(runs, selection.anchorNode, selection.anchorOffset, text.length);
        caret = textSelectionOffset(runs, selection.focusNode, selection.focusOffset, text.length);
    }

    function applySelection() {
        showSelection();
        const text = plainText();
        const begin = boundedIndex(anchor, text.length), end = boundedIndex(caret, text.length);
        const input = passwordInput();
        if (input) {
            input.setSelectionRange(Math.min(begin, end), Math.max(begin, end), begin > end ? "backward" : "forward");
        } else {
            // An unfocused input remembers its range without taking focus from another field.
            if (!content.isConnected || (values.type === "input" && document.activeElement !== content)) return;
            if (values.type !== "input" && (!values.selectable ||
                document.activeElement?.matches("input, textarea, [contenteditable=true], [contenteditable=plaintext-only]"))) return;
            const selection = document.getSelection();
            if (!selection) return;
            const runs = textSelectionRuns(content, text);
            selection.setBaseAndExtent(...textSelectionPoint(content, runs, begin), ...textSelectionPoint(content, runs, end));
        }
        selectionPending = false;
    }

    let selectionOverlay;
    function showSelection() {
        selectionOverlay?.remove();
        selectionOverlay = null;
        if (!values.alwaysShowSelection || anchor === caret || content.contains(document.activeElement) ||
            values.displayAsPassword || !content.isConnected) return;
        const runs = textSelectionRuns(content, plainText());
        const range = document.createRange();
        range.setStart(...textSelectionPoint(content, runs, Math.min(anchor, caret)));
        range.setEnd(...textSelectionPoint(content, runs, Math.max(anchor, caret)));
        const origin = body.getBoundingClientRect();
        if (!origin.width || !origin.height) return;
        const overlay = document.createElement("span");
        overlay.dataset.flashSelection = "";
        overlay.style.pointerEvents = "none";
        const sx = body.offsetWidth / origin.width, sy = body.offsetHeight / origin.height;
        for (const rect of range.getClientRects()) {
            const item = document.createElement("span");
            Object.assign(item.style, {position: "absolute", backgroundColor: "Highlight", opacity: ".35",
                left: (rect.left - origin.left) * sx + body.scrollLeft + "px", width: rect.width * sx + "px",
                top: (rect.top - origin.top) * sy + body.scrollTop + "px", height: rect.height * sy + "px"});
            overlay.append(item);
        }
        body.style.position = "relative";
        selectionOverlay = overlay;
        body.append(overlay);
    }

    function updateBounds() {
        bitmapTextPlans.delete(node);
        const mode = values.autoSize;
        const automatic = mode === "left" || mode === "center" || mode === "right";
        const [textWidth, textHeight] = automatic ? measure() : [0, 0];
        const nextWidth = automatic && !values.wordWrap ? Math.max(0.05, Math.ceil((textWidth + paddingWidth()) * 20) / 20) : fieldWidth;
        const nextHeight = automatic ? Math.ceil((textHeight + 2 * gutter) * 20) / 20 : fieldHeight;
        const anchor = mode === "right" ? 1 : mode === "center" ? 0.5 : 0;
        horizontalShift = (fieldWidth - nextWidth) * anchor;
        for (const [key, value] of [["x", x + horizontalShift], ["width", nextWidth], ["height", nextHeight]])
            if (node.getAttribute(key) !== String(value)) node.setAttribute(key, value);
    }

    function inlineImage(parent, item) {
        const src = item.getAttribute("src");
        if (!src || !loadInlineImage) return;
        const image = loadInlineImage(parent, src, pixels(item.getAttribute("width")), pixels(item.getAttribute("height")));
        if (!image) return;
        (images ??= new Map()).set(item.id || String(images.size), image);
    }

    function renderContent() {
        measured = undefined;
        layout = undefined;
        if (images) {
            for (const image of images.values()) image.close();
            images.clear();
        }
        content.replaceChildren();
        if (values.displayAsPassword && values.type === "input") {
            const input = document.createElement("input");
            input.type = "password";
            input.value = source;
            input.maxLength = values.maxChars || 524288;
            Object.assign(input.style, { font: "inherit", color: "inherit", width: "100%", border: "0", background: "transparent" });
            content.removeAttribute("contenteditable");
            content.append(input);
        } else {
            content.contentEditable = values.type === "input" ? "plaintext-only" : "false";
            if (html) appendHtml(content, source, values.styleSheet, emit, values.multiline || values.wordWrap, resolveFont, values.condenseWhite, inlineImage);
            else if (storedRuns?.length) renderRuns();
            else content.textContent = visibleText(source, values.displayAsPassword);
        }
        updateBounds();
        applyScroll();
        if (selectionPending) applySelection();
    }

)JS" R"JS(    function updateRendering() {
        const advanced = values.antiAliasType === "advanced";
        if (advanced && !renderObserver) {
            renderObserver = new WeakRef(updateRendering);
            renderingObservers.add(renderObserver);
        } else if (!advanced && renderObserver) {
            renderingObservers.delete(renderObserver);
            renderObserver = null;
        }
        content.style.textRendering = !advanced ? "" : values.gridFitType === "pixel" ? "optimizeLegibility" : "geometricPrecision";
        content.style.webkitFontSmoothing = !advanced ? "" : antiAlias === "off" ? "none" :
            displayMode === "lcd" && maxLevel === 4 ? "subpixel-antialiased" : "antialiased";
        const width = advanced ? values.thickness / 200 + strokeBias(baseFormat) : 0;
        content.style.webkitTextStrokeWidth = width > 0 ? width + "px" : "";
        content.style.filter = advanced && (values.sharpness || width < 0) ?
            "contrast(" + (1 + values.sharpness / 800) + ") opacity(" + Math.max(.25, 1 + Math.min(width, 0) / 2) + ")" : "";
    }
    function render() {
        node.toggleAttribute("data-flash-passive-text", !values.selectable && values.type !== "input");
        content.style.whiteSpace = html && values.condenseWhite ? (values.multiline || values.wordWrap ? "normal" : "nowrap") :
            (values.multiline || values.wordWrap ? "pre-wrap" : "pre");
        content.style.overflowWrap = values.wordWrap ? "anywhere" : "normal";
        body.style.userSelect = values.selectable || values.type === "input" ? "text" : "none";
        if (values.border) node.setAttribute("data-flash-border", color(values.borderColor));
        else node.removeAttribute("data-flash-border");
        body.style.boxShadow = values.border ? "inset 0 0 0 1px " + color(values.borderColor) : "none";
        body.style.backgroundColor = values.background ? color(values.backgroundColor) : "transparent";
        body.style.padding = `${gutter}px ${paddingRight()}px ${gutter}px ${paddingLeft()}px`;
        Object.assign(content.style, {fontSize: size + "px", fontFamily: "Arial, sans-serif",
            textIndent: Number(baseFormat.indent) + "px", tabSize: baseFormat.tabStops?.[0] > 0 ? baseFormat.tabStops[0] + "px" : ""});
        formatting(content, baseFormat, resolveFont);
        updateRendering();
        const leading = Number(baseFormat.leading) || 0;
        // Flash places leading after the glyphs. CSS centers it above and
        // below the baseline, so move the ink back without changing the advance.
        content.style.lineHeight = Math.max(0.05, fontHeight(content.style) + leading) + "px";
        content.style.position = leading ? "relative" : "";
        content.style.top = leading ? -leading / 2 + "px" : "";
        renderContent();
    }
    content.addEventListener("beforeinput", () => {
        if (html && !beforeEdit) {
            const text = plainText();
            beforeEdit = {text, runs: currentTextRuns(text)};
        }
    });
    content.addEventListener("input", event => {
        const password = passwordInput();
        if (!event.isComposing && (event.target === content || event.target === password))
            syncInput(password?.value ?? content.innerText.replace(/\n/g, "\r"));
    });
    content.addEventListener("compositionstart", () => {
        readSelection();
        composition = {start: Math.min(anchor, caret), end: Math.max(anchor, caret)};
    });
    content.addEventListener("compositionupdate", event => {
        if (composition) composition.end = composition.start + (event.data?.length ?? 0);
    });
    content.addEventListener("compositionend", () => {
        composition = null;
        const text = passwordInput()?.value ?? content.innerText.replace(/\n/g, "\r");
        if (text !== source) syncInput(text);
    });
    content.addEventListener("keydown", event => {
        if (event.key === "Enter" && !values.multiline && event.target === content) event.preventDefault();
    });
    content.addEventListener("focusin", () => {
        if (values.alwaysShowSelection) showSelection();
        if (selectionPending) queueMicrotask(() => { if (selectionPending) applySelection(); });
    });
    content.addEventListener("focusout", () => {
        readSelection();
        if (values.alwaysShowSelection) showSelection();
    });
    content.addEventListener("copy", event => {
        if (values.displayAsPassword || !values.useRichTextClipboard || !event.clipboardData) return;
        const selection = document.getSelection();
        if (!selection?.rangeCount || !content.contains(selection.getRangeAt(0).commonAncestorContainer)) return;
        const wrapper = document.createElement("div");
        wrapper.append(selection.getRangeAt(0).cloneContents());
        event.clipboardData.setData("text/html", wrapper.innerHTML);
        event.clipboardData.setData("text/plain", selection.toString());
        event.preventDefault();
    });
    body.addEventListener("wheel", event => {
        if (!values.mouseWheelEnabled || !event.deltaY) return;
        const previous = verticalScroll;
        field.scrollV = previous + Math.sign(event.deltaY);
        if (verticalScroll !== previous) event.preventDefault();
    }, {passive: false});

    const field = { node, focus() {
        if (values.type !== "input") return false;
        const editor = passwordInput() ?? content;
        editor.focus({ preventScroll: true });
        if (document.activeElement !== editor) return false;
        if (selectionPending) applySelection();
        return true;
    }, getImageReference(id) { return images?.get(String(id)) ?? null; },
    get searchText() { return values.displayAsPassword ? "" : plainText(); },
    get textInteractionMode() { return "normal"; },
    get selectionAnchorIndex() { readSelection(); return anchor; },
    get selectionActiveIndex() { readSelection(); return caret; },
    get compositionStartIndex() { return composition?.start ?? -1; },
    get compositionEndIndex() { return composition?.end ?? -1; },
    get verticalTextLayout() { return false; },
    selectRange(begin, end) { field.setSelection(begin, end); },
    getTextInRange(begin, end) { return plainText().substring(begin, end); },
    getTextBounds(begin, end) {
        const length = plainText().length;
        let bounds;
        for (let i = boundedIndex(begin, length), limit = boundedIndex(end, length); i < limit; i++) {
            const box = field.getCharBoundaries(i);
            if (box) bounds = bounds ? bounds.union(box) : box;
        }
        return bounds ?? rectangle(0, 0, 0, 0);
    },
    updateComposition(text, attributes, start, end) {
        const first = composition?.start ?? field.selectionBeginIndex;
        const last = composition?.end ?? field.selectionEndIndex;
        text = String(text ?? "");
        replaceRange(plainText(), first, last, text);
        composition = {start: first, end: first + text.length};
        for (const span of attributes ?? []) {
            if (span.selected) { start = span.relativeStart; end = span.relativeEnd; }
        }
        field.setSelection(first + boundedIndex(start, text.length), first + boundedIndex(end, text.length));
    },
    confirmComposition(text = null, preserveSelection = false) {
        if (!composition) return;
        const {start, end} = composition;
        composition = null;
        if (text != null) replaceRange(plainText(), start, end, String(text));
        const after = text == null ? end : start + String(text).length;
        if (!preserveSelection) field.setSelection(after, after);
    },
    setSelection(beginIndex, endIndex) {
        const length = plainText().length;
        anchor = boundedIndex(beginIndex, length);
        caret = boundedIndex(endIndex, length);
        selectionPending = true;
        applySelection();
    }, setTextFormat(format, beginIndex = -1, endIndex = -1) {
        requireEditableStyles();
        if (format == null) throw new as3Errors.TypeError("Format de texte manquant.", 2007);
        const text = plainText(), [begin, end] = formatRange(text.length, beginIndex, endIndex);
        if (begin === end) return;
        const previous = currentTextRuns(text);
        const characterChanges = {}, paragraphChanges = {};
        for (const key of textFormatKeys)
            if (format[key] != null) (paragraphFormatKeys.has(key) ? paragraphChanges : characterChanges)[key] = format[key];
        let updated = previous;
        if (Object.keys(paragraphChanges).length) {
            const rows = paragraphs(text);
            const start = rows[lineOfCharacter(rows, begin, text.length)].start;
            const stop = rows[lineOfCharacter(rows, end - 1, text.length)].end;
            updated = [...textRunSlice(updated, 0, start),
                ...textRunSlice(updated, start, stop).map(run => new TextRun(run.beginIndex, run.endIndex, mergeTextFormat(run.textFormat, paragraphChanges))),
                ...textRunSlice(updated, stop, text.length)];
        }
        updated = joinTextRuns([...textRunSlice(updated, 0, begin),
            ...textRunSlice(updated, begin, end).map(run => new TextRun(run.beginIndex, run.endIndex, mergeTextFormat(run.textFormat, characterChanges))),
            ...textRunSlice(updated, end, text.length)]);
        readSelection();
        source = text;
        html = false;
        storedRuns = updated;
        selectionPending = true;
        render();
    }, getTextFormat(beginIndex = -1, endIndex = -1) {
        const text = plainText(), [begin, end] = formatRange(text.length, beginIndex, endIndex);
        const runs = textRunSlice(currentTextRuns(text), begin, end);
        if (!runs.length) return new TextFormat();
        const result = copyTextFormat(runs[0].textFormat);
        for (const run of runs.slice(1))
            for (const key of textFormatKeys) if (!sameFormatValue(result[key], run.textFormat[key])) result[key] = null;
        return result;
    }, getTextRuns(beginIndex = -1, endIndex = -1) {
        const text = plainText(), [begin, end] = formatRange(text.length, beginIndex, endIndex);
        const runs = textRunSlice(currentTextRuns(text), begin, end);
        const result = [];
        for (const run of runs) {
            let start = run.beginIndex;
            const add = stop => { if (stop > start) result.push(new TextRun(start, stop, copyTextFormat(run.textFormat))); start = stop; };
            const part = text.slice(start, run.endIndex);
            for (const match of part.matchAll(/\r\n|[\r\n]/g)) {
                const at = run.beginIndex + match.index;
                add(at);
                add(at + match[0].length);
            }
            add(run.endIndex);
        }
        return result;
    }, getRawText() {
        return plainText().replace(/\r\n?/g, "\n");
    }, getXMLText(beginIndex = -1, endIndex = -1) {
        const text = plainText(), [begin, end] = formatRange(text.length, beginIndex, endIndex);
        const doc = document.implementation.createDocument("", "flashrichtext");
        doc.documentElement.setAttribute("version", "1");
        for (const run of textRunSlice(currentTextRuns(text), begin, end)) {
            const node = doc.createElement("textformat");
            for (const key of textFormatKeys) {
                const value = run.textFormat[key];
                if (value != null && (key !== "bullet" || value) && (key !== "tabStops" || value.length))
                    node.setAttribute(key, value);
            }
            node.textContent = "(" + text.slice(run.beginIndex, run.endIndex).replace(/\r\n?/g, "\n") + ")";
            doc.documentElement.append(node);
        }
        return new XMLSerializer().serializeToString(doc);
    }, insertXMLText(beginIndex, endIndex, xml, isRich = true) {
        requireEditableStyles();
        if (!isRich) { field.replaceText(beginIndex, endIndex, xml); return; }
        const doc = new DOMParser().parseFromString(String(xml ?? ""), "application/xml");
        if (doc.documentElement?.localName !== "flashrichtext") return;
        const pieces = [], runs = [];
        let offset = 0;
        for (const node of doc.documentElement.children) {
            if (node.localName !== "textformat") continue;
            const payload = node.textContent;
            const piece = (payload.startsWith("(") && payload.endsWith(")") ? payload.slice(1, -1) : payload).replace(/\n/g, "\r");
            const style = {};
            for (const key of textFormatKeys) {
                const value = node.getAttribute(key);
                if (value === null) continue;
                const baseline = textFormatDefaults[key];
                style[key] = typeof baseline === "number" ? Number(value) : typeof baseline === "boolean" ? value === "true" :
                    Array.isArray(baseline) ? value.split(",").filter(Boolean).map(Number) : value;
            }
            pieces.push(piece);
            if (piece.length) runs.push(new TextRun(offset, offset + piece.length, mergeTextFormat(defaultFormat, style)));
            offset += piece.length;
        }
        const text = plainText();
        const begin = boundedIndex(beginIndex, text.length), end = boundedIndex(endIndex, text.length);
        if (begin <= end) replaceRange(text, begin, end, pieces.join(""), runs);
    }, appendText(value) {
        requireEditableStyles();
        const text = plainText();
        replaceRange(text, text.length, text.length, String(value ?? ""));
    }, replaceText(beginIndex, endIndex, value) {
        requireEditableStyles();
        const text = plainText(), begin = boundedIndex(beginIndex, text.length), end = boundedIndex(endIndex, text.length);
        if (begin > end) return;
        readSelection();
        selectionPending = true;
        replaceRange(text, begin, end, String(value ?? ""));
    }, replaceSelectedText(value) {
        readSelection();
        field.replaceText(Math.min(anchor, caret), Math.max(anchor, caret), value);
    }, getLineOffset(lineIndex) {
        return checkedLine(lines(plainText()), lineIndex).start;
    }, getLineLength(lineIndex) {
        const row = checkedLine(lines(plainText()), lineIndex);
        return row.end - row.start;
    }, getLineText(lineIndex) {
        const text = plainText(), row = checkedLine(lines(text), lineIndex);
        return text.slice(row.start, row.end);
    }, getLineIndexOfChar(charIndex) {
        const text = plainText();
        return lineOfCharacter(lines(text), charIndex | 0, text.length);
    }, getFirstCharInParagraph(charIndex) {
        const text = plainText(), rows = paragraphs(text);
        return rows[lineOfCharacter(rows, charIndex | 0, text.length)]?.start ?? -1;
    }, getParagraphLength(charIndex) {
        const text = plainText(), rows = paragraphs(text);
        const row = rows[lineOfCharacter(rows, charIndex | 0, text.length)];
        return row ? row.end - row.start : -1;
    }, getLineMetrics(lineIndex) {
        const row = checkedLine(textLayout(plainText()).rows, lineIndex);
        const {left, right, ascent, descent} = row;
        const leading = Number(baseFormat.leading) || 0;
        return new TextLineMetrics(left, right - left, ascent + descent, ascent, descent, leading);
    }, getCharBoundaries(charIndex) {
        const text = plainText(), index = charIndex | 0;
        if (index < 0 || index >= text.length) return null;
        const {rows, boxes} = textLayout(text, true), at = index * 2;
        const row = rows[lineOfCharacter(rows, index, text.length)];
        return Number.isFinite(boxes[at]) ? rectangle(boxes[at] - body.scrollLeft, row.top - body.scrollTop,
            boxes[at + 1], row.bottom - row.top) : null;
    }, getLineIndexAtPoint(x, y) {
        if (!(x >= 0 && y >= 0 && x < field.width && y < field.height)) return -1;
        return atPoint(textLayout(plainText()).rows, Number(x) + body.scrollLeft, Number(y) + body.scrollTop);
    }, getCharIndexAtPoint(x, y) {
        if (!(x >= 0 && y >= 0 && x < field.width && y < field.height)) return -1;
        const {rows, boxes} = textLayout(plainText(), true);
        x = Number(x) + body.scrollLeft;
        y = Number(y) + body.scrollTop;
        const row = rows[atPoint(rows, x, y)];
        if (!row) return -1;
        for (let index = row.start; index < row.end; ++index) {
            const at = index * 2, left = boxes[at];
            if (x >= left && x < left + boxes[at + 1]) return index;
        }
        return -1;
    } };
    const refreshStyles = () => { if (html) render(); };
    for (const key of Object.keys(values))
        Object.defineProperty(field, key, { enumerable: true, get: () => values[key], set: value => {
            if (key === "sharpness" || key === "thickness") {
                const limit = key === "sharpness" ? 400 : 200;
                value = Math.max(-limit, Math.min(limit, Number(value) || 0));
            } else if (key === "gridFitType" && !["pixel", "subpixel"].includes(value)) value = "none";
            else if (key === "antiAliasType" && value !== "advanced") value = "normal";
            else if (key === "alwaysShowSelection" || key === "useRichTextClipboard") value = Boolean(value);
            if (values[key] === value) return;
            values[key] = value;
            if (key === "alwaysShowSelection") { showSelection(); return; }
            if (key === "useRichTextClipboard") return;
            if (key === "styleSheet") { unobserve?.(); unobserve = value?.observe?.(refreshStyles); }
            render();
        } });
    Object.defineProperties(field, {
        offsetX: { value: () => horizontalShift },
        defaultTextFormat: {enumerable: true, get: () => copyTextFormat(defaultFormat), set(value) {
            if (value == null) throw new as3Errors.TypeError("Format de texte manquant.", 2007);
            const updated = mergeTextFormat(defaultFormat, value);
            if (sameTextFormat(defaultFormat, updated)) return;
            defaultFormat = updated;
            if (!source) { baseFormat = defaultFormat; render(); }
        }},
        restrict: {enumerable: true, get: () => restrict, set(value) {
            restrict = value == null ? null : String(value);
            acceptsInput = textRestriction(restrict);
        }},
        text: { enumerable: true, get: plainText, set: value => {
            value = String(value ?? "");
            const plain = !html && !storedRuns && baseFormat === defaultFormat;
            if (plain && source === value) return;
            html = false;
            source = value;
            storedRuns = null;
            baseFormat = defaultFormat;
            horizontalScroll = 0;
            verticalScroll = 1;
            if (plain) renderContent(); else render();
        } },
        htmlText: { enumerable: true, get: () => html ? source : content.innerHTML, set: value => {
            value = String(value ?? "");
            if (html && source === value) return;
            html = true;
            source = value;
            storedRuns = null;
            baseFormat = defaultFormat;
            horizontalScroll = 0;
            verticalScroll = 1;
            render();
        } },
        textColor: { enumerable: true, get: () => {
            return field.getTextFormat().color ?? defaultFormat.color;
        }, set: value => {
            defaultFormat = mergeTextFormat(defaultFormat, {color: value});
            if (!source) { baseFormat = defaultFormat; render(); }
            else {
                const text = plainText();
                const runs = currentTextRuns(text).map(run =>
                    new TextRun(run.beginIndex, run.endIndex, mergeTextFormat(run.textFormat, {color: value})));
                source = text;
                html = false;
                storedRuns = joinTextRuns(runs);
                render();
            }
        } },
        width: { enumerable: true, get: () => Number(node.getAttribute("width")),
            set: value => { fieldWidth = pixels(value); measured = undefined; updateBounds(); } },
        height: { enumerable: true, get: () => Number(node.getAttribute("height")),
            set: value => { fieldHeight = pixels(value); updateBounds(); } },
        textWidth: { enumerable: true, get: () => measure()[0] },
        textHeight: { enumerable: true, get: () => measure()[1] },
        numLines: { enumerable: true, get: () => lines(plainText()).length },
        length: { enumerable: true, get: () => field.text.length },
        caretIndex: { enumerable: true, get: () => { readSelection(); return caret; } },
        selectionBeginIndex: { enumerable: true, get: () => { readSelection(); return Math.min(anchor, caret); } },
        selectionEndIndex: { enumerable: true, get: () => { readSelection(); return Math.max(anchor, caret); } },
        selectedText: { enumerable: true, get: () => {
            readSelection();
            return plainText().slice(Math.min(anchor, caret), Math.max(anchor, caret));
        } },
        scrollH: {enumerable: true, get: () => horizontalScroll, set: value => {
            const next = Math.min(field.maxScrollH, Math.abs(value | 0));
            if (next === horizontalScroll) return;
            horizontalScroll = body.scrollLeft = next;
            emit("scroll");
        }},
        maxScrollH: {enumerable: true, get: () => values.wordWrap ? 0 :
            Math.max(0, Math.ceil(measure()[0] + paddingWidth() - field.width))},
        scrollV: {enumerable: true, get: () => verticalScroll, set: value => {
            const next = Math.min(scrollRows().max, Math.max(1, value | 0));
            if (next === verticalScroll) return;
            verticalScroll = next;
            applyScroll();
            emit("scroll");
        }},
        maxScrollV: {enumerable: true, get: () => scrollRows().max},
        bottomScrollV: {enumerable: true, get: () => {
            const {rows} = scrollRows(), first = Math.min(verticalScroll - 1, rows.length - 1);
            const limit = rows[first].top + field.height - gutter * 2;
            let last = first;
            while (last + 1 < rows.length && rows[last + 1].top < limit) last++;
            return last + 1;
        }},
    });
    render();
    return field;
}
)JS" R"JS(
const xmlObjects = new WeakMap();
export const xmlScope = {uri: ""};
let xmlErrorNamespace;
export const isXml = (value, kind) => xmlObjects.has(value) && (kind === "XMLList" || xmlObjects.get(value).kind === "XML");
export const xmlProperty = (value, key) => xmlObjects.get(value)?.property(key);
// The E4X Proxy enumerates its entries. Reflection inspects the callable API instead.
export const xmlMethods = value => xmlObjects.get(value)?.api;
export function disposeXML(value) {
    for (const node of xmlObjects.get(value)?.nodes ?? []) {
        xmlNotifications.delete(node);
        node.parentNode?.removeChild(node);
        node.replaceChildren?.();
    }
}
const xmlDefaults = Object.freeze({ignoreComments:true, ignoreProcessingInstructions:true, ignoreWhitespace:true,
    prettyPrinting:true, prettyIndent:2});
const xmlSettings = {...xmlDefaults};

export function installXmlSettings(type) {
    const descriptors = {
        defaultSettings: {value: () => ({...xmlDefaults})},
        settings: {value: () => ({...xmlSettings})},
        setSettings: {value(values = null) {
            if (values == null) Object.assign(xmlSettings, xmlDefaults);
            else for (const key of Object.keys(xmlDefaults))
                if (typeof values[key] === typeof xmlDefaults[key]) type[key] = values[key];
        }},
    };
    for (const key of Object.keys(xmlDefaults))
        descriptors[key] = {get: () => xmlSettings[key], set: value => {
            xmlSettings[key] = key === "prettyIndent" ? value | 0 : Boolean(value);
        }};
    Object.defineProperties(type, descriptors);
}

function separateXmlAttributes(source) {
    const markup = /<!--[\s\S]*?-->|<!\[CDATA\[[\s\S]*?\]\]>|<\?[\s\S]*?\?>|<(?![!?/])(?:"[^"]*"|'[^']*'|[^<>"'])*>/g;
    return source.replace(markup, tag => tag[1] === "!" || tag[1] === "?" ? tag :
        tag.replace(/("[^"]*"|'[^']*')(?=[^\s="'<>/]+\s*=)/g, "$1 "));
}

function parseXmlDocument(xml) {
    const parser = new DOMParser();
    const invalid = document => {
        if (!document.getElementsByTagName("parsererror").length) return false;
        if (xmlErrorNamespace === undefined)
            xmlErrorNamespace = parser.parseFromString("<", "application/xml").getElementsByTagName("parsererror")[0]?.namespaceURI ?? null;
        return document.getElementsByTagNameNS(xmlErrorNamespace, "parsererror").length > 0;
    };
    let document = parser.parseFromString(xml, "application/xml");
    if (invalid(document)) {
        // Flash accepts adjacent quoted attributes. Retain the original string for callers that hash it.
        const separated = separateXmlAttributes(xml);
        if (xml === separated || invalid(document = parser.parseFromString(separated, "application/xml")))
            throw new SyntaxError("XML ActionScript invalide.");
    }
    return document;
}

export function scriptXml(value, kind = "XML") {
    if (isXml(value, kind)) return value;
    const source = String(value ?? "");
    const wrapped = kind === "XMLList";
    if (/<!DOCTYPE/i.test(source)) throw new SyntaxError("Type de document XML non pris en charge.");
    if (!wrapped && !source.trimStart().startsWith("<")) {
        const plain = xmlSettings.ignoreWhitespace ? source.trim() : source;
        return xmlView([document.createTextNode(plain)], kind);
    }
    const fragment = parseXmlDocument(wrapped ? "<entries>" + source + "</entries>" : source.trim());
    const root = fragment.documentElement;
    // Visit only nodes subject to E4X filtering. NodeIterator tracks removals,
    // including adjacent comments and text, without copying each child list.
    const mask = (xmlSettings.ignoreComments ? NodeFilter.SHOW_COMMENT : 0) |
        (xmlSettings.ignoreProcessingInstructions ? NodeFilter.SHOW_PROCESSING_INSTRUCTION : 0) |
        (xmlSettings.ignoreWhitespace ? NodeFilter.SHOW_TEXT : 0);
    if (mask) {
        const iterator = fragment.createNodeIterator(root, mask);
        for (let node; (node = iterator.nextNode());) {
            if (node.nodeType === Node.TEXT_NODE) {
                const text = node.data.trim();
                if (text) { if (text !== node.data) node.data = text; continue; }
            }
            node.remove();
        }
    }
    return xmlView(wrapped ? [...root.childNodes] : [root], kind);
}

function serializeXml(node, serializer) {
    if (node.nodeType === Node.ATTRIBUTE_NODE) return node.value;
    if (!xmlSettings.prettyPrinting || !node.children?.length) return serializer.serializeToString(node);
    const root = node.cloneNode(true), work = [[root, 0]];
    const width = Math.min(128, Math.max(0, xmlSettings.prettyIndent));
    while (work.length) {
        const [element, depth] = work.pop();
        const children = [...element.childNodes];
        if (!children.length || children.some(child => child.nodeType === Node.TEXT_NODE || child.nodeType === Node.CDATA_SECTION_NODE))
            continue;
        const prefix = "\n" + " ".repeat(Math.min(8192, width * (depth + 1)));
        for (const child of children) {
            child.before(element.ownerDocument.createTextNode(prefix));
            if (child.nodeType === Node.ELEMENT_NODE) work.push([child, depth + 1]);
        }
        element.append(element.ownerDocument.createTextNode("\n" + " ".repeat(Math.min(8192, width * depth))));
    }
    return serializer.serializeToString(root);
}

const xmlEscape = (value, attribute = false) => String(value).replace(/[&<>"']/g, char =>
    ({ "&": "&amp;", "<": "&lt;", ">": "&gt;", '"': attribute ? "&quot;" : '"', "'": attribute ? "&apos;" : "'" })[char]);

export class XMLNode {
    #children = [];
    #parent = null;
    attributes = Object.create(null);

    constructor(type, value) {
        this.nodeType = Number(type) >>> 0;
        this.nodeName = this.nodeType === 1 && value != null ? String(value) : null;
        this.nodeValue = this.nodeType === 3 && value != null ? String(value) : null;
    }

    get childNodes() { return this.#children.slice(); }
    get firstChild() { return this.#children[0] ?? null; }
    get lastChild() { return this.#children.at(-1) ?? null; }
    get parentNode() { return this.#parent; }
    get nextSibling() { return this.#sibling(1); }
    get previousSibling() { return this.#sibling(-1); }
    get localName() { return this.nodeName == null ? null : this.nodeName.slice(this.nodeName.lastIndexOf(":") + 1); }
    get prefix() {
        if (this.nodeName == null) return null;
        const index = this.nodeName.indexOf(":");
        return index === -1 ? "" : this.nodeName.slice(0, index);
    }
    get namespaceURI() { return this.nodeName == null ? null : this.getNamespaceForPrefix(this.prefix); }

    #sibling(offset) {
        const siblings = this.#parent?.#children;
        return siblings?.[siblings.indexOf(this) + offset] ?? null;
    }

    #insert(node, before) {
        if (!(node instanceof XMLNode) || node === before) return;
        if (before !== null && before?.#parent !== this) return;
        for (let ancestor = this; ancestor !== null; ancestor = ancestor.#parent)
            if (ancestor === node) throw new RangeError("Un nœud XML ne peut pas contenir un de ses parents.");
        node.removeNode();
        const index = before === null ? this.#children.length : this.#children.indexOf(before);
        this.#children.splice(index, 0, node);
        node.#parent = this;
    }

    appendChild(node) { this.#insert(node, null); }
    insertBefore(node, before) { this.#insert(node, before ?? null); }
    hasChildNodes() { return this.#children.length !== 0; }
    removeNode() {
        if (!this.#parent) return;
        const siblings = this.#parent.#children;
        siblings.splice(siblings.indexOf(this), 1);
        this.#parent = null;
    }
    cloneNode(deep) {
        const result = new XMLNode(this.nodeType, this.nodeName ?? this.nodeValue);
        Object.assign(result.attributes, this.attributes);
        if (deep) for (const child of this.#children) result.appendChild(child.cloneNode(true));
        return result;
    }

    getNamespaceForPrefix(prefix) {
        const key = prefix ? "xmlns:" + prefix : "xmlns";
        for (let node = this; node; node = node.#parent) {
            if (Object.hasOwn(node.attributes, key)) return String(node.attributes[key]);
        }
        return prefix === "xml" ? "http://www.w3.org/XML/1998/namespace" : "";
    }

    getPrefixForNamespace(uri) {
        const seen = new Set();
        for (let node = this; node; node = node.#parent) {
            for (const [key, value] of Object.entries(node.attributes)) {
                if ((key !== "xmlns" && !key.startsWith("xmlns:")) || seen.has(key)) continue;
                if (String(value) === String(uri)) return key === "xmlns" ? "" : key.slice(6);
                seen.add(key);
            }
        }
        if (uri === "http://www.w3.org/XML/1998/namespace") return "xml";
        return uri ? null : "";
    }

    toString() {
        if (this.nodeType === 3) return xmlEscape(this.nodeValue ?? "");
        const children = this.#children.join("");
        if (!this.nodeName) return children;
        let open = "<" + this.nodeName;
        for (const [name, value] of Object.entries(this.attributes)) open += ' ' + name + '="' + xmlEscape(value, true) + '"';
        return children.length ? open + ">" + children + "</" + this.nodeName + ">" : open + " />";
    }
}

export class XMLDocument extends XMLNode {
    ignoreWhite = false;
    idMap = null;
    docTypeDecl = null;
    xmlDecl = null;

    constructor(source = null) {
        super(1, null);
        if (source != null) this.#parse(source, false);
    }

    createElement(name) { return new XMLNode(1, name); }
    createTextNode(value) { return new XMLNode(3, value); }
    parseXML(source) { this.#parse(source, true); }

    #parse(source, indexIds) {
        const text = String(source ?? "").replace(/^\uFEFF/, "");
        const declaration = text.match(/^<\?xml\s[\s\S]*?\?>/);
        const body = declaration ? text.slice(declaration[0].length) : text;
        const hasDoctype = /<!DOCTYPE\s/.test(body);
        const document = parseXmlDocument(hasDoctype ? text : "<entries>" + body + "</entries>");
        const entries = hasDoctype ? document.childNodes : document.documentElement.childNodes;
        const ids = indexIds ? Object.create(null) : null;
        const convert = node => {
            if (node.nodeType === 3 || node.nodeType === 4)
                return this.ignoreWhite && /^\s*$/.test(node.nodeValue) ? null : this.createTextNode(node.nodeValue);
            if (node.nodeType !== 1) return null;
            const element = this.createElement(node.nodeName);
            for (const attribute of node.attributes) element.attributes[attribute.name] = attribute.value;
            if (ids && Object.hasOwn(element.attributes, "id")) ids[element.attributes.id] = element;
            for (const child of node.childNodes) {
                const next = convert(child);
                if (next) element.appendChild(next);
            }
            return element;
        };
        const children = Array.from(entries, convert).filter(Boolean);
        while (this.lastChild) this.lastChild.removeNode();
        for (const child of children) this.appendChild(child);
        this.xmlDecl = declaration?.[0] ?? null;
        this.docTypeDecl = document.doctype ? new XMLSerializer().serializeToString(document.doctype) : null;
        this.idMap = ids;
    }

    toString() { return (this.xmlDecl ?? "") + (this.docTypeDecl ?? "") + super.toString(); }
}

export class Namespace {
    constructor(prefix, uri) {
        if (arguments.length < 2) {
            this.uri = prefix instanceof Namespace || prefix instanceof QName ? String(prefix.uri ?? "") :
                arguments.length ? String(prefix) : "";
            this.prefix = prefix instanceof Namespace ? prefix.prefix : this.uri ? undefined : "";
        } else {
            this.uri = String(uri);
            this.prefix = prefix === undefined ? undefined : String(prefix);
            if (!this.uri && this.prefix) throw new TypeError("Préfixe XML sans URI.");
        }
        Object.freeze(this);
    }
    toString() { return this.uri; }
    valueOf() { return this.uri; }
}

export class QName {
    constructor(uri, localName) {
        if (uri instanceof QName && arguments.length === 1) {
            this.uri = uri.uri;
            this.localName = uri.localName;
        } else if (arguments.length < 2) {
            this.localName = arguments.length ? String(uri) : "";
            this.uri = this.localName === "*" ? null : xmlScope.uri;
        } else {
            this.uri = uri == null ? null : String(uri);
            this.localName = String(localName);
        }
    }
    toString() { return this.uri === null ? "*::" + this.localName : this.uri ? this.uri + "::" + this.localName : this.localName; }
    valueOf() { return this; }
}

)JS" R"JS(const xmlNotifications = new WeakMap(), renamedNodes = new WeakMap();
let renameVersion = 0;
function xmlView(nodes, kind = "XMLList") {
    // DOM has no renameNode. Resolve replacements through existing E4X aliases as well.
    let version = renameVersion;
    function resolve() {
        if (version === renameVersion) return;
        version = renameVersion;
        for (let i = 0; i < nodes.length; ++i)
            while (renamedNodes.has(nodes[i])) nodes[i] = renamedNodes.get(nodes[i]);
    }
    function notify(node, command, value, detail = null) {
        for (let item = node; item; item = item.ownerElement ?? item.parentElement) {
            const handler = xmlNotifications.get(item);
            if (handler) handler(xmlView([item], "XML"), command, xmlView([node], "XML"), value, detail);
        }
    }
    const xmlns = "http://www.w3.org/2000/xmlns/";
    const matches = (node, name) => name instanceof QName ?
        (name.localName === "*" || node.localName === name.localName) && (name.uri === null || (node.namespaceURI ?? "") === name.uri) :
        name === "*" || (node.localName === String(name) &&
            (node.namespaceURI ?? "") === (node.nodeType === Node.ATTRIBUTE_NODE ? "" : xmlScope.uri));
    const children = (parent, name) => [...(parent.children ?? [])].filter(child => matches(child, name));
    const matching = name => nodes.flatMap(node => children(node, name));
    const attrs = name => nodes.flatMap(node => [...(node.attributes ?? [])].filter(attribute =>
        attribute.namespaceURI !== xmlns && matches(attribute, name)));
    const indexName = /^(0|[1-9]\d*)$/;
    const property = key => {
        if (indexName.test(key)) return nodes[key] ? xmlView([nodes[key]], "XML") : undefined;
        if (key.startsWith("@")) return xmlView(attrs(key.slice(1)));
        // A public Multiname also searches the active default namespace. Keep
        // both sets of children in document order, unlike an explicit QName.
        if (!xmlScope.uri || key === "*") return xmlView(matching(key));
        return xmlView(nodes.flatMap(parent => [...(parent.children ?? [])].filter(child =>
            child.localName === key && (!child.namespaceURI || child.namespaceURI === xmlScope.uri))));
    };
    const serialized = () => {
        const serializer = new XMLSerializer();
        return nodes.map(node => serializeXml(node, serializer)).join("\n");
    };
    const text = () => simple() ? nodes.filter(node => node.nodeType !== Node.COMMENT_NODE &&
        node.nodeType !== Node.PROCESSING_INSTRUCTION_NODE).map(node => node.textContent ?? "").join("") : serialized();
    const replacements = value => {
        const entries = xmlObjects.get(value)?.nodes;
        return entries ? entries.map(child => child.nodeType === Node.ATTRIBUTE_NODE ? child.value : child.cloneNode(true)) : [String(value)];
    };
    const edit = (value, operation) => {
        const parent = nodes[0];
        if (!parent || parent.nodeType !== Node.ELEMENT_NODE) return view;
        const before = operation === "replaceChildren" ? [...parent.childNodes] : [];
        const entries = replacements(value);
        parent[operation](...entries);
        for (const child of before) notify(parent, "nodeRemoved", xmlView([child], "XML"));
        for (const child of entries) notify(parent, "nodeAdded", typeof child === "string" ? child : xmlView([child], "XML"));
        return view;
    };
    const insert = (reference, value, after) => {
        const parent = nodes.length === 1 ? nodes[0] : null;
        if (parent?.nodeType !== Node.ELEMENT_NODE) return undefined;
        if (reference === null) return edit(value, after ? "prepend" : "append");
        const child = xmlObjects.get(reference)?.nodes[0];
        if (!child || child.parentNode !== parent) return undefined;
        child[after ? "after" : "before"](...replacements(value));
        notify(parent, "nodeAdded", value);
        return view;
    };
    const namespaces = includeParents => {
        const bindings = new Map();
        for (let node = nodes[0]; node; node = includeParents ? node.parentElement : null)
            for (const attr of node.attributes ?? [])
                if (attr.namespaceURI === xmlns) {
                    const prefix = attr.name === "xmlns" ? "" : attr.localName;
                    if (!bindings.has(prefix)) bindings.set(prefix, new Namespace(prefix, attr.value));
                }
        return [...bindings.values()];
    };
    const nodeKind = node => {
        switch (node?.nodeType) {
            case Node.ELEMENT_NODE: return "element";
            case Node.ATTRIBUTE_NODE: return "attribute";
            case Node.TEXT_NODE: case Node.CDATA_SECTION_NODE: return "text";
            case Node.COMMENT_NODE: return "comment";
            case Node.PROCESSING_INSTRUCTION_NODE: return "processing-instruction";
            default: return undefined;
        }
    };
    const parentOf = node => node?.ownerElement ?? node?.parentElement;
    function single() {
        resolve();
        if (nodes.length !== 1) throw new TypeError("Une seule valeur XML est requise.");
        return nodes[0];
    }
    function rename(local, namespace, change) {
        const node = single(), attribute = node.nodeType === Node.ATTRIBUTE_NODE;
        if (!attribute && node.nodeType !== Node.ELEMENT_NODE) return;
        const uri = namespace?.uri ?? node.namespaceURI ?? "";
        let prefix = namespace ? namespace.prefix : node.prefix;
        if (uri && !prefix) prefix = node.lookupPrefix(uri);
        if (attribute && uri && !prefix) {
            let suffix = 0;
            do { prefix = "ns" + suffix++; } while (node.lookupNamespaceURI(prefix));
        }
        const qualified = (uri && prefix ? prefix + ":" : "") + local;
        const doc = node.ownerDocument, parent = parentOf(node);
        let replacement;
        if (attribute) {
            replacement = doc.createAttributeNS(uri || null, qualified);
            replacement.value = node.value;
            if (parent) {
                parent.removeAttributeNode(node);
                parent.setAttributeNodeNS(replacement);
            }
        } else {
            replacement = doc.createElementNS(uri || null, qualified);
            for (const attr of Array.from(node.attributes)) {
                node.removeAttributeNode(attr);
                replacement.setAttributeNodeNS(attr);
            }
            while (node.firstChild) replacement.appendChild(node.firstChild);
            node.replaceWith(replacement);
        }
        const target = attribute ? parent : replacement;
        if (target && namespace) {
            const declaration = prefix ? "xmlns:" + prefix : "xmlns";
            if (uri || target.hasAttribute(declaration)) target.setAttributeNS(xmlns, declaration, uri);
        }
        renamedNodes.set(node, replacement);
        ++renameVersion;
        nodes[0] = replacement;
        if (xmlNotifications.has(node)) {
            xmlNotifications.set(replacement, xmlNotifications.get(node));
            xmlNotifications.delete(node);
        }
        notify(replacement, change, change === "namespaceSet" ? namespace : local,
            change === "namespaceSet" ? new Namespace(node.prefix ?? "", node.namespaceURI ?? "") : node.localName);
    }
    const simple = () => nodes.length <= 1 ? !nodes[0]?.children?.length &&
        !["comment", "processing-instruction"].includes(nodeKind(nodes[0])) :
        nodes.every(node => nodeKind(node) !== "element");
    const filteredChildren = (type, name = "*") => xmlView(nodes.flatMap(node =>
        [...(node.childNodes ?? [])].filter(child => child.nodeType === type &&
            (type !== Node.PROCESSING_INSTRUCTION_NODE || name === "*" || child.target === String(name)))));
    // Indexed XMLList access, text and attribute reads dominate E4X walks.
    // Avoid constructing the mutation and namespace closures for each leaf.
    let api;
    const length = () => nodes.length;
    const attribute = name => xmlView(attrs(name));
    const methods = () => api ??= ({
        length,
        toString: text, toXMLString: serialized, valueOf: () => view, toJSON: () => kind,
        children: () => xmlView(nodes.flatMap(node => [...(node.childNodes ?? [])])),
        elements: (name = "*") => xmlView(matching(name)),
        child: name => xmlView(indexName.test(String(name)) ? nodes.flatMap(node => {
            const child = node.childNodes?.[Number(name)];
            return child ? [child] : [];
        }) : matching(name)),
        childIndex: () => {
            const node = nodes[0], parent = node?.parentElement;
            return parent ? Array.prototype.indexOf.call(parent.childNodes, node) : -1;
        },
        parent: () => {
            const parent = parentOf(nodes[0]);
            return parent && nodes.every(node => parentOf(node) === parent) ? xmlView([parent], "XML") : undefined;
        },
        nodeKind: () => nodeKind(nodes[0]),
        hasSimpleContent: simple,
        hasComplexContent: () => !simple() && nodes.some(node => node.nodeType === Node.ELEMENT_NODE),
        contains: value => {
            const other = xmlObjects.get(value)?.nodes;
            return other ? nodes.some(node => other.length === 1 && node.isEqualNode(other[0])) :
                simple() && nodes.length === 1 && text() === String(value);
        },
        propertyIsEnumerable: key => indexName.test(String(key)) && Number(key) < nodes.length,
        hasOwnProperty: key => key in view,
        attribute,
        attributes: () => xmlView(attrs("*")),
        descendants: (name = "*") => xmlView(nodes.flatMap(node => [...(node.getElementsByTagName?.("*") ?? [])]
            .filter(child => matches(child, name)))),
        addNamespace(value) {
            const target = single(), ns = new Namespace(value);
            if (target.nodeType === Node.ELEMENT_NODE && ns.prefix !== undefined &&
                (ns.prefix || target.namespaceURI)) {
                target.setAttributeNS(xmlns, ns.prefix ? "xmlns:" + ns.prefix : "xmlns", ns.uri);
                notify(target, "namespaceAdded", ns);
            }
            return view;
        },
        removeNamespace(value) {
            const root = single(), ns = new Namespace(value);
            if (root.nodeType !== Node.ELEMENT_NODE) return view;
            for (const target of [root, ...root.getElementsByTagName("*")]) {
                for (const attr of [...target.attributes]) {
                    if (attr.namespaceURI !== xmlns || attr.value !== ns.uri) continue;
                    const prefix = attr.name === "xmlns" ? "" : attr.localName;
                    if (ns.prefix !== undefined && ns.prefix !== prefix) continue;
                    const used = item => (item.prefix ?? "") === prefix && item.namespaceURI === ns.uri;
                    if (used(target) || [...target.attributes].some(used)) continue;
                    target.removeAttributeNode(attr);
                    notify(target, "namespaceRemoved", ns);
                }
            }
            return view;
        },
        setLocalName(value) {
            rename(value instanceof QName ? value.localName : String(value), null, "nameSet");
        },
        setName(value) {
            const name = new QName(value);
            rename(name.localName, new Namespace(name.uri ?? ""), "nameSet");
        },
        setNamespace(value) { rename(single().localName, new Namespace(value), "namespaceSet"); },
        ...(kind === "XML" ? {
            notification() { return xmlNotifications.get(single()) ?? null; },
            setNotification(handler) {
                if (handler == null) xmlNotifications.delete(single());
                else if (typeof handler === "function") xmlNotifications.set(single(), handler);
                else throw new TypeError("Fonction de notification XML attendue.");
            }
        } : {}),
        setChildren: value => edit(value, "replaceChildren"),
        appendChild: value => edit(value, "append"),
        prependChild: value => edit(value, "prepend"),
        insertChildBefore: (reference, value) => insert(reference, value, false),
        insertChildAfter: (reference, value) => insert(reference, value, true),
        replace(name, value) {
            const parent = nodes.length === 1 ? nodes[0] : null;
            if (parent?.nodeType !== Node.ELEMENT_NODE) return view;
            const first = indexName.test(String(name)) ? parent.childNodes[Number(name)] : null;
            const matching = first ? [first] : indexName.test(String(name)) ? [] :
                (name === "*" ? [...parent.childNodes] : children(parent, name));
            if (matching.length) {
                matching[0].replaceWith(...replacements(value));
                for (const node of matching.slice(1)) node.remove();
                notify(parent, "nodeChanged", value, xmlView(matching));
            }
            return view;
        },
        copy: () => xmlView(nodes.map(node => node.cloneNode(true)), kind),
        comments: () => filteredChildren(Node.COMMENT_NODE),
        processingInstructions: name => filteredChildren(Node.PROCESSING_INSTRUCTION_NODE, name),
        name: () => nodes[0]?.localName != null ? new QName(nodes[0].namespaceURI ?? "", nodes[0].localName) : null,
        localName: () => nodes[0]?.localName ?? null,
        namespace(prefix) {
            const node = nodes[0];
            if (!node) return undefined;
            if (prefix === undefined) return node.localName != null ? new Namespace(node.prefix ?? "", node.namespaceURI ?? "") : null;
            return namespaces(true).find(binding => binding.prefix === String(prefix));
        },
        namespaceDeclarations: () => namespaces(false),
        inScopeNamespaces: () => namespaces(true),
        text: () => xmlView(nodes.flatMap(node => [...(node.childNodes ?? [])].filter(child => nodeKind(child) === "text"))),
        normalize() {
            for (const node of nodes) node.normalize();
            return view;
        },
    });
    const view = new Proxy(Object.create(null), {
        get(_, key) {
            resolve();
            if (key === Symbol.toPrimitive) return text;
            if (typeof key !== "string") return undefined;
            if (!api) {
                if (key === "length") return length;
                if (key === "attribute") return attribute;
                if (key === "toString") return text;
                if (key === "toXMLString") return serialized;
                if (indexName.test(key)) return property(key);
            }
            if (Object.hasOwn(methods(), key)) return api[key];
            const value = property(key);
            if (Object.hasOwn(String.prototype, key) && typeof String.prototype[key] === "function" && !value.length() &&
                !nodes.some(node => node.children?.length))
                return (...args) => Reflect.apply(String.prototype[key], text(), args);
            return value;
        },
        set(_, key, value) {
            if (typeof key !== "string") return false;
            if (kind === "XMLList" && indexName.test(key)) {
                const index = Math.min(Number(key), nodes.length);
                const entries = xmlObjects.get(value)?.nodes;
                if (!entries) return false;
                nodes.splice(index, index < nodes.length ? 1 : 0, ...entries);
                return true;
            }
            if (key === "@*" || !key.startsWith("@")) return false;
            resolve();
            for (const node of nodes) {
                if (!node.setAttribute) continue;
                const name = key.slice(1), previous = node.getAttribute(name);
                node.setAttribute(name, String(value));
                notify(node, previous == null ? "attributeAdded" : "attributeChanged", name, previous ?? String(value));
            }
            return true;
        },
        has(_, key) {
            if (typeof key !== "string") return false;
            if (indexName.test(key)) return Number(key) < nodes.length;
            return Object.hasOwn(methods(), key) || (key.startsWith("@") ? attrs(key.slice(1)) : matching(key)).length > 0;
        },
        ownKeys: () => nodes.map((_, index) => String(index)),
        getOwnPropertyDescriptor: (_, key) => typeof key === "string" && indexName.test(key) && Number(key) < nodes.length ?
            {configurable: true, enumerable: true, value: property(key)} : undefined,
    });
    xmlObjects.set(view, {kind, get nodes() { resolve(); return nodes; },
        property(key) { resolve(); return property(key); }, get api() { return methods(); }});
    return view;
}
)JS";
}
