#pragma once

#include <string_view>

namespace flash::web
{
inline constexpr std::string_view text_engine_runtime = R"JS(
export function textEngine({tag, vector, lineView, svg, rectangle, fontFamily, glyphIndex, constants, argumentError, typeError}) {
    const graphicCharacter = "\ufdef", maxWidth = 1000000;
    const formats = new WeakMap(), ownership = new WeakMap(), lines = new WeakMap();
    const elementChanged = Symbol(), detachLine = Symbol();
    const rotations = {auto: 0, rotate0: 0, rotate90: 90, rotate180: 180, rotate270: 270};
    const enumValue = name => {
        const values = new Set(Object.values(constants["flash.text.engine." + name]));
        return value => {
            if (!values.has(value)) throw argumentError(name + " invalide.", 2008);
            return value;
        };
    };
    const number = value => {
        if (!Number.isFinite(Number(value))) throw argumentError("Valeur de texte non finie.");
        return Number(value);
    };
    const positive = value => {
        value = number(value);
        if (value < 0) throw argumentError("Dimension de texte négative.");
        return value;
    };
    const textRotation = enumValue("TextRotation");
    const textBaseline = enumValue("TextBaseline");
    const lineValidity = enumValue("TextLineValidity");
    const tabAlignment = enumValue("TabAlignment");
    const lineJustification = enumValue("LineJustification");
    const justificationStyle = enumValue("JustificationStyle");

    function options(type, fields) {
        const descriptors = Object.fromEntries(fields.map(([key, fallback, convert]) => [key, {
            get() { return formats.get(this).values[key]; },
            set(value) {
                const state = formats.get(this);
                if (state.locked) throw new Error("Format de texte verrouillé.");
                state.values[key] = convert(value);
            },
        }]));
        Object.defineProperties(type.prototype, descriptors);
        return (instance, args) => {
            formats.set(instance, {values: Object.create(null), locked: false});
            fields.forEach(([key, fallback], index) => {
                instance[key] = args[index] === undefined ? fallback : args[index];
            });
        };
    }

    class FormatOptions {
        get locked() { return formats.get(this).locked; }
        set locked(value) {
            const state = formats.get(this);
            if (state.locked && !value) throw new Error("Format de texte verrouillé.");
            state.locked = Boolean(value);
        }
        clone() { return new this.constructor(...Object.values(formats.get(this).values)); }
    }
    class FontDescription extends FormatOptions {
        constructor(...args) {
            super();
            initFont(this, args);
            tag(this, "FontDescription");
        }
    }
    const initFont = options(FontDescription, [
        ["fontName", "_serif", value => String(value ?? "_serif")],
        ["fontWeight", "normal", enumValue("FontWeight")],
        ["fontPosture", "normal", enumValue("FontPosture")],
        ["fontLookup", "device", enumValue("FontLookup")],
        ["renderingMode", "cff", enumValue("RenderingMode")],
        ["cffHinting", "horizontalStem", enumValue("CFFHinting")],
    ]);

    class ElementFormat extends FormatOptions {
        constructor(...args) {
            super();
            initFormat(this, args);
            tag(this, "ElementFormat");
        }
        getFontMetrics() {
            const {ascent, descent} = measure(this, "M"), em = this.fontSize;
            const thickness = em / 16;
            return new FontMetrics(rectangle(0, -ascent, em, ascent + descent), -ascent * 0.35, thickness,
                descent * 0.5, thickness, descent * 0.6, 0.65, -ascent * 0.45, 0.65,
                Math.max(0, em - ascent - descent));
        }
    }
    const initFormat = options(ElementFormat, [
        ["fontDescription", null, value => {
            if (value != null && !(value instanceof FontDescription)) throw argumentError("Police invalide.");
            return value;
        }],
        ["fontSize", 12, positive], ["color", 0, value => value >>> 0],
        ["alpha", 1, value => Math.min(1, Math.max(0, number(value)))],
        ["textRotation", "auto", textRotation],
        ["dominantBaseline", "roman", textBaseline], ["alignmentBaseline", "useDominantBaseline", textBaseline],
        ["baselineShift", 0, number], ["kerning", "on", enumValue("Kerning")],
        ["trackingRight", 0, number], ["trackingLeft", 0, number],
        ["locale", "en", value => String(value ?? "en")],
        ["breakOpportunity", "auto", enumValue("BreakOpportunity")],
        ["digitCase", "default", enumValue("DigitCase")],
        ["digitWidth", "default", enumValue("DigitWidth")],
        ["ligatureLevel", "common", enumValue("LigatureLevel")],
        ["typographicCase", "default", enumValue("TypographicCase")],
    ]);
    class FontMetrics {
        constructor(emBox = rectangle(), strikethroughOffset = 0, strikethroughThickness = 0,
            underlineOffset = 0, underlineThickness = 0, subscriptOffset = 0, subscriptScale = 1,
            superscriptOffset = 0, superscriptScale = 1, lineGap = 0) {
            Object.assign(this, {emBox, strikethroughOffset, strikethroughThickness, underlineOffset, underlineThickness,
                subscriptOffset, subscriptScale, superscriptOffset, superscriptScale, lineGap});
            tag(this, "FontMetrics");
        }
    }

    function replaceRange(length, start, end) {
        if (!Number.isInteger(start) || !Number.isInteger(end) || start < 0 || end < start || end > length)
            throw new RangeError("Indices de texte hors limites.");
    }
    function changed(element) { element.textBlock?.[elementChanged](); }
    class ContentElement {
        #format = null;
        #rotation = "rotate0";
        #mirror = null;
        userData = null;
        constructor(format = null, mirror = null, rotation = "rotate0") {
            if (new.target === ContentElement) throw argumentError("ContentElement est abstrait.");
            ownership.set(this, {group: null, block: null});
            this.elementFormat = format;
            this.eventMirror = mirror;
            this.textRotation = rotation;
            tag(this, new.target.name);
        }
        get elementFormat() { return this.#format; }
        set elementFormat(value) {
            if (value != null && !(value instanceof ElementFormat)) throw argumentError("Format de texte invalide.");
            if (value != null) {
                value.locked = true;
                if (value.fontDescription) value.fontDescription.locked = true;
            }
            this.#format = value;
            changed(this);
        }
        get textRotation() { return this.#rotation; }
        set textRotation(value) { this.#rotation = textRotation(value); changed(this); }
        get eventMirror() { return this.#mirror; }
        set eventMirror(value) { this.#mirror = value ?? null; changed(this); }
        get groupElement() { return ownership.get(this).group; }
        get textBlock() {
            const state = ownership.get(this);
            return state.group?.textBlock ?? state.block;
        }
        get textBlockBeginIndex() {
            let element = this, offset = 0;
            for (let group = element.groupElement; group; group = element.groupElement) {
                offset += group[elementOffset](element);
                element = group;
            }
            return ownership.get(element).block ? offset : -1;
        }
        get rawText() { return ""; }
        get text() { return this.rawText.replaceAll(graphicCharacter, ""); }
    }
    class TextElement extends ContentElement {
        #text;
        constructor(text = null, ...format) { super(...format); this.text = text; }
        get rawText() { return this.#text; }
        get text() { return super.text; }
        set text(value) { this.#text = String(value ?? ""); changed(this); }
        replaceText(begin, end, value) {
            replaceRange(this.#text.length, begin, end);
            this.text = this.#text.slice(0, begin) + String(value ?? "") + this.#text.slice(end);
        }
    }
    class GraphicElement extends ContentElement {
        #graphic;
        #width;
        #height;
        constructor(graphic = null, width = 15, height = 15, ...format) {
            super(...format);
            this.graphic = graphic;
            this.elementWidth = width;
            this.elementHeight = height;
        }
        get rawText() { return graphicCharacter; }
        get graphic() { return this.#graphic; }
        set graphic(value) { this.#graphic = value; changed(this); }
        get elementWidth() { return this.#width; }
        set elementWidth(value) { this.#width = positive(value); changed(this); }
        get elementHeight() { return this.#height; }
        set elementHeight(value) { this.#height = positive(value); changed(this); }
    }

)JS" R"JS(
    const elementOffset = Symbol();
    class GroupElement extends ContentElement {
        #elements = [];
        constructor(elements = null, ...format) { super(...format); this.setElements(elements); }
        get rawText() { return this.#elements.map(element => element.rawText).join(""); }
        get elementCount() { return this.#elements.length; }
        getElementAt(index) {
            replaceRange(this.#elements.length, index, index + 1);
            return this.#elements[index];
        }
        getElementIndex(element) { return this.#elements.indexOf(element); }
        getElementAtCharIndex(charIndex) {
            if (!Number.isInteger(charIndex) || charIndex < 0) throw new RangeError("Indice de caractère invalide.");
            for (const element of this.#elements) {
                charIndex -= element.rawText.length;
                if (charIndex < 0) return element;
            }
            throw new RangeError("Indice de caractère hors limites.");
        }
        [elementOffset](member) {
            let offset = 0;
            for (const element of this.#elements) {
                if (element === member) break;
                offset += element.rawText.length;
            }
            return offset;
        }
        setElements(elements) { this.replaceElements(0, this.#elements.length, elements); }
        replaceElements(begin, end, elements) {
            replaceRange(this.#elements.length, begin, end);
            const removed = this.#elements.slice(begin, end), incoming = Array.from(elements ?? []);
            const outside = new Set(this.#elements.slice(0, begin).concat(this.#elements.slice(end)));
            for (const element of incoming) {
                const state = ownership.get(element);
                if (!state || outside.has(element) || state.block || (state.group && state.group !== this))
                    throw argumentError("Élément de texte déjà rattaché ou invalide.");
                for (let parent = this; parent; parent = parent.groupElement)
                    if (parent === element) throw argumentError("Cycle dans les éléments de texte.");
                outside.add(element);
            }
            this.#elements = this.#elements.slice(0, begin).concat(incoming, this.#elements.slice(end));
            for (const element of removed) ownership.get(element).group = null;
            for (const element of incoming) ownership.get(element).group = this;
            changed(this);
            return vector("flash.text.engine.ContentElement", removed);
        }
        groupElements(begin, end) {
            const elements = this.replaceElements(begin, end, null);
            const group = new GroupElement(elements);
            this.replaceElements(begin, begin, [group]);
            return group;
        }
        ungroupElements(index) {
            const group = this.getElementAt(index);
            if (!(group instanceof GroupElement)) throw argumentError("Cet élément n’est pas un groupe.");
            this.replaceElements(index, index + 1, group.replaceElements(0, group.elementCount, null));
        }
        mergeTextElements(begin, end) {
            replaceRange(this.#elements.length, begin, end);
            const elements = this.#elements.slice(begin, end);
            if (!elements.length || elements.some(element => !(element instanceof TextElement)))
                throw argumentError("La fusion exige des éléments de texte.");
            const first = elements[0];
            first.text = elements.map(element => element.rawText).join("");
            this.replaceElements(begin + 1, end, null);
            return first;
        }
        splitTextElement(index, charIndex) {
            const first = this.getElementAt(index);
            if (!(first instanceof TextElement)) throw argumentError("Cet élément ne contient pas de texte.");
            replaceRange(first.rawText.length, charIndex, charIndex);
            const second = new TextElement(first.rawText.slice(charIndex), first.elementFormat, first.eventMirror, first.textRotation);
            first.replaceText(charIndex, first.rawText.length, "");
            this.replaceElements(index + 1, index + 1, [second]);
            return second;
        }
    }

    let canvas, measuredStyle;
    const segments = new Map(), fontStyles = new WeakMap();
    function segmenter(locale, granularity) {
        const key = granularity + ":" + locale;
        if (!segments.has(key)) {
            let value;
            try { value = new Intl.Segmenter(locale, {granularity}); }
            catch { value = new Intl.Segmenter("en", {granularity}); }
            if (segments.size >= 24) segments.delete(segments.keys().next().value);
            segments.set(key, value);
        }
        return segments.get(key);
    }
    function styleOf(format) {
        if (format.locked && fontStyles.has(format)) return fontStyles.get(format);
        const font = format.fontDescription;
        const weight = font?.fontWeight ?? "normal", posture = font?.fontPosture ?? "normal";
        const lookup = font?.fontLookup;
        const family = fontFamily(font?.fontName ?? "_serif", lookup === "embeddedCFF",
            weight === "bold", posture === "italic", null, lookup);
        const css = posture + " " + weight + " " + format.fontSize + "px " + family;
        const value = {family, weight, posture, css, measurements: new Map()};
        if (format.locked) fontStyles.set(format, value);
        return value;
    }
    function measure(format, grapheme) {
        const style = styleOf(format), cache = style.measurements;
        if (cache.has(grapheme)) return cache.get(grapheme);
        canvas ??= document.createElement("canvas").getContext("2d");
        if (measuredStyle !== style) {
            canvas.font = style.css;
            canvas.fontKerning = format.kerning === "off" ? "none" : "normal";
            measuredStyle = style;
        }
        const size = format.fontSize;
        const metrics = size ? canvas.measureText(grapheme) : null;
        const value = {advance: metrics?.width ?? 0,
            ascent: metrics?.fontBoundingBoxAscent ?? size * 0.8, descent: metrics?.fontBoundingBoxDescent ?? size * 0.2};
        if (cache.size < 512) cache.set(grapheme, value);
        return value;
    }
    function* leaves(element, rotation = 0) {
        rotation += rotations[element.textRotation];
        if (element instanceof GroupElement) {
            for (let index = 0; index < element.elementCount; ++index)
                yield* leaves(element.getElementAt(index), rotation);
        } else yield [element, rotation];
    }
    function makeAtoms(content) {
        const atoms = [];
        let offset = 0;
        for (const [member, rotation] of leaves(content)) {
            if (member instanceof GraphicElement) {
                atoms.push({begin: offset, end: ++offset, graphic: member, element: member, rotation});
                continue;
            }
            const format = member.elementFormat, text = member.rawText;
            if (!text.length) continue;
            if (!format) throw new Error("Format requis pour créer une ligne de texte.");
            const words = segmenter(format.locale, "word").segment(text);
            for (const {index, segment} of segmenter(format.locale, "grapheme").segment(text)) {
                const end = index + segment.length;
                const mandatory = /[\r\n\u2028\u2029]/.test(segment);
                const space = !mandatory && /^[ \t]+$/.test(segment);
                const word = words.containing(index);
                const canBreak = format.breakOpportunity === "any" || format.breakOpportunity === "all" ||
                    format.breakOpportunity === "auto" && (space || word.index + word.segment.length === end &&
                        (end < text.length || atoms.length > 0) || /[\u3000-\u9fff]/u.test(segment));
                atoms.push({begin: offset + index, end: offset + end, text: segment, format, element: member,
                    rotation: rotation + rotations[format.textRotation], mandatory, space, canBreak});
            }
            offset += text.length;
        }
        return atoms;
    }

    function transformCase(text, format) {
        switch (format.typographicCase) {
            case "uppercase": case "caps": case "smallCaps": case "capsAndSmallCaps": return text.toUpperCase();
            case "lowercase": return text.toLowerCase();
            default: return text;
        }
    }

    function measureAtom(atom) {
        if (atom.graphic) return {width: atom.graphic.elementWidth, ascent: atom.graphic.elementHeight, descent: 0};
        const format = atom.format, text = transformCase(atom.text, format);
        const {advance, ascent, descent} = measure(format, text);
        const width = atom.mandatory ? 0 : Math.max(0, advance + format.trackingLeft + format.trackingRight);
        return {text, width, ascent: Math.max(0, ascent + format.baselineShift),
            descent: Math.max(0, descent - format.baselineShift)};
    }

)JS" R"JS(
    class TabStop {
        #alignment;
        #position;
        #token;
        constructor(alignment = "start", position = 0, token = "") {
            this.alignment = alignment;
            this.position = position;
            this.decimalAlignmentToken = token;
            tag(this, "TabStop");
        }
        get alignment() { return this.#alignment; }
        set alignment(value) { this.#alignment = tabAlignment(value); }
        get position() { return this.#position; }
        set position(value) { this.#position = positive(value); }
        get decimalAlignmentToken() { return this.#token; }
        set decimalAlignmentToken(value) { this.#token = String(value ?? ""); }
    }

    class TextJustifier {
        #locale;
        #alignment;
        constructor(locale, alignment) {
            if (new.target === TextJustifier) throw argumentError("TextJustifier est abstrait.");
            if (typeof locale !== "string" || locale.length < 2) throw argumentError("Paramètres régionaux invalides.", 2004);
            this.#locale = locale;
            this.lineJustification = alignment;
            tag(this, new.target.name);
        }
        get locale() { return this.#locale; }
        get lineJustification() { return this.#alignment; }
        set lineJustification(value) { this.#alignment = lineJustification(value); }
        clone() { return new this.constructor(this.locale, this.lineJustification); }
        static getJustifierForLocale(locale) {
            return /^(ja|zh|ko)/.test(locale) ? new EastAsianJustifier(locale) : new SpaceJustifier(locale ?? null);
        }
    }
    class SpaceJustifier extends TextJustifier {
        #minimum = 0.5;
        #optimum = 1;
        #maximum = 1.5;
        #letterSpacing;
        constructor(locale = "en", alignment = "unjustified", letterSpacing = false) {
            super(locale, alignment);
            this.letterSpacing = letterSpacing;
        }
        get letterSpacing() { return this.#letterSpacing; }
        set letterSpacing(value) { this.#letterSpacing = Boolean(value); }
        get minimumSpacing() { return this.#minimum; }
        set minimumSpacing(value) {
            if (positive(value) > this.#optimum) throw argumentError("Espacement minimum trop grand.");
            this.#minimum = Number(value);
        }
        get optimumSpacing() { return this.#optimum; }
        set optimumSpacing(value) {
            if (number(value) < this.#minimum || value > this.#maximum) throw argumentError("Espacement optimal hors limites.");
            this.#optimum = Number(value);
        }
        get maximumSpacing() { return this.#maximum; }
        set maximumSpacing(value) {
            if (number(value) < this.#optimum) throw argumentError("Espacement maximum trop petit.");
            this.#maximum = Number(value);
        }
        clone() {
            const copy = new SpaceJustifier(this.locale, this.lineJustification, this.letterSpacing);
            copy.#minimum = this.#minimum;
            copy.#optimum = this.#optimum;
            copy.#maximum = this.#maximum;
            return copy;
        }
    }

    class EastAsianJustifier extends TextJustifier {
        #style;
        #trailing = false;
        constructor(locale = "ja", alignment = "allButLast", style = "pushInKinsoku") {
            super(locale, alignment);
            this.justificationStyle = style;
        }
        get justificationStyle() { return this.#style; }
        set justificationStyle(value) { this.#style = justificationStyle(value); }
        get composeTrailingIdeographicSpaces() { return this.#trailing; }
        set composeTrailingIdeographicSpaces(value) { this.#trailing = Boolean(value); }
        clone() {
            const copy = new EastAsianJustifier(this.locale, this.lineJustification, this.#style);
            copy.#trailing = this.#trailing;
            return copy;
        }
    }

    const eastAsian = /^[\p{Script=Han}\p{Script=Hiragana}\p{Script=Katakana}\p{Script=Hangul}\u3000\uff01-\uff60]/u;
    const startsPunctuation = /^[([{（［｛〈《「『【〔〖〘〚‘“«]/u;
    const endsPunctuation = /^[)\]}）］｝〉》」』】〕〗〙〛’”»、。，．！？：；…‥・ー々ぁぃぅぇぉっゃゅょゎァィゥェォッャュョヮヵヶ]/u;
    const compactPunctuation = /^[、。，．）］｝〉》」』】〕〗〙〛]/u;

    function asianBreak(atom, next) {
        return !startsPunctuation.test(atom.text ?? "") && next?.text !== "\u3000" &&
            !endsPunctuation.test(next?.text ?? "");
    }

    function tabAdvance(tabs, atoms, index, offset) {
        for (const stop of tabs) {
            if (stop.position <= offset) continue;
            const position = stop.position - offset;
            if (stop.alignment === "start") return position;
            const token = stop.decimalAlignmentToken || ".";
            let segmentWidth = 0;
            for (let next = index + 1; next < atoms.length; next++) {
                const atom = atoms[next];
                if (atom.mandatory || atom.text === "\t" ||
                    (stop.alignment === "decimal" && atom.text === token)) break;
                segmentWidth += measureAtom(atom).width;
            }
            const width = position - segmentWidth / (stop.alignment === "center" ? 2 : 1);
            if (width > 0) return width;
        }
        const gap = Math.max(1, atoms[index].format.fontSize * 4);
        return gap - (offset % gap + gap) % gap;
    }

    function compose(atoms, begin, width, lineOffset, force, tabs, justifier) {
        const glyphs = [];
        const asian = justifier instanceof EastAsianJustifier;
        const treatIdeographicSpaceAsTrailing = asian && !justifier.composeTrailingIdeographicSpaces;
        let advance = 0, breakAt = 0, result = "success";
        for (let index = begin; index < atoms.length; index++) {
            const atom = atoms[index], metrics = measureAtom(atom);
            const space = atom.space || (treatIdeographicSpaceAsTrailing && atom.text === "\u3000");
            if (atom.text === "\t") metrics.width = tabAdvance(tabs, atoms, index, lineOffset + advance);
            else if (!asian && space && justifier.lineJustification !== "unjustified") {
                metrics.minWidth = metrics.width * justifier.minimumSpacing;
                metrics.width *= justifier.optimumSpacing;
            }
            if (asian && advance + metrics.width > width && compactPunctuation.test(atom.text ?? "") &&
                advance + metrics.width / 2 <= width)
                metrics.width /= 2;
            if (advance + metrics.width > width && metrics.width <= width && !space) {
                const deficit = advance + metrics.width - width;
                const compressible = glyphs.reduce((sum, glyph) => sum + glyph.width - (glyph.minWidth ?? glyph.width), 0);
                if (compressible >= deficit) {
                    let shift = 0;
                    for (const glyph of glyphs) {
                        glyph.x -= shift;
                        const reduction = (glyph.width - (glyph.minWidth ?? glyph.width)) * deficit / compressible;
                        glyph.width -= reduction;
                        shift += reduction;
                    }
                    advance = width - metrics.width;
                }
            }
            if (advance + metrics.width > width && !space) {
                if (breakAt) glyphs.length = breakAt;
                else if (force) {
                    if (!glyphs.length) glyphs.push({...atom, ...metrics, x: advance});
                    result = "emergency";
                } else return {result: "insufficientWidth"};
                break;
            }
            glyphs.push({...atom, ...metrics, space, x: advance});
            advance += metrics.width;
            if (atom.mandatory) break;
            if ((atom.graphic || atom.canBreak) && (!asian || asianBreak(atom, atoms[index + 1]))) breakAt = glyphs.length;
        }
        if (!glyphs.length) return {result: "complete"};
        const nextAtom = begin + glyphs.length;
        return {glyphs, nextAtom, result, last: nextAtom === atoms.length};
    }

    function justify(glyphs, specifiedWidth, justifier, last) {
        const visible = glyphs.findLastIndex(glyph => !glyph.space && !glyph.mandatory);
        if (visible === -1) return 0;
        const width = glyphs[visible].x + glyphs[visible].width;
        const mode = justifier?.lineJustification;
        if (!mode || mode === "unjustified" || mode === "allButLast" && last ||
            mode === "allButMandatoryBreak" && (last || glyphs.at(-1).mandatory) || specifiedWidth <= width) return width;
        if (justifier instanceof EastAsianJustifier) {
            const opportunities = new Set();
            for (let i = 0; i < visible; i++) {
                const left = glyphs[i], right = glyphs[i + 1];
                if (asianBreak(left, right) && (eastAsian.test(left.text ?? "") || eastAsian.test(right.text ?? "") ||
                    left.text === " ")) opportunities.add(i);
            }
            if (opportunities.size) {
                const extra = (specifiedWidth - width) / opportunities.size;
                let shift = 0;
                glyphs.forEach((glyph, index) => {
                    glyph.x += shift;
                    if (opportunities.has(index)) { glyph.width += extra; shift += extra; }
                });
            }
            return width;
        }
        const between = glyphs.slice(0, visible);
        const spaces = between.filter(glyph => glyph.text === " ");
        const slack = specifiedWidth - width;
        const capacity = justifier.letterSpacing ?
            spaces.reduce((total, glyph) => total + glyph.width *
                (justifier.maximumSpacing / Math.max(0.01, justifier.optimumSpacing) - 1), 0) : slack;
        const spaceExtra = spaces.length ? Math.min(slack, capacity) / spaces.length : 0;
        const letterExtra = justifier.letterSpacing && visible ? (slack - spaceExtra * spaces.length) / visible : 0;
        let shift = 0;
        glyphs.forEach((glyph, index) => {
            glyph.x += shift;
            if (index >= visible) return;
            const extra = letterExtra + (glyph.text === " " ? spaceExtra : 0);
            glyph.width += extra;
            shift += extra;
        });
        return width;
    }

    function paint(node, view, settings) {
        const {glyphs, rotation, width, bidi} = settings;
        node.setAttribute("transform", "rotate(" + rotation + ")");
        node.replaceChildren();
        for (const graphic of settings.graphics) {
            if (graphic.parent === view) view.removeChild(graphic);
        }
        settings.graphics.length = 0;
        let run;
        for (const glyph of glyphs) {
            const {graphic, format} = glyph;
            const x = (bidi & 1 ? width - glyph.x - glyph.width : glyph.x) * 20;
            if (graphic) {
                run = null;
                if (!graphic.graphic) continue;
                view.addChild(graphic.graphic);
                graphic.graphic.x = x / 20;
                graphic.graphic.y = settings.baselineOffset - glyph.ascent;
                settings.graphics.push(graphic.graphic);
            } else if (glyph.text && glyph.text !== "\t" && !glyph.mandatory) {
                if (!run || run.format !== format || run.rotation !== glyph.rotation) {
                    const {family, weight, posture} = styleOf(format);
                    const text = svg("text", {y: (settings.baselineOffset - format.baselineShift) * 20, fill: "#" +
                        (format.color & 0xffffff).toString(16).padStart(6, "0"), opacity: format.alpha});
                    Object.assign(text.style, {fontFamily: family, fontWeight: weight, fontStyle: posture,
                        textRendering: settings.block?.applyNonLinearFontScaling ? "auto" : "geometricPrecision",
                        fontSize: format.fontSize * 20 + "px", whiteSpace: "pre",
                        fontKerning: format.kerning === "off" ? "none" : "normal"});
                    node.append(text);
                    run = {text, format, rotation: glyph.rotation};
                }
                const span = svg("tspan", {x: x + format.trackingLeft * 20});
                if (glyph.rotation) span.setAttribute("rotate", glyph.rotation);
                span.textContent = glyph.text;
                run.text.append(span);
            }
        }
    }

)JS" R"JS(    const glyphLeft = (line, glyph) => line.bidi & 1 ? line.width - glyph.x - glyph.width : glyph.x;
    const dumpHeader = "<?xml version='1.0' encoding='UTF-8'?>\n";
    function dumpLine(view, indent = "") {
        const line = lines.get(view), glyphs = line.glyphs;
        const number = value => Number(value).toFixed(11);
        const flag = status => status ? "y" : "n";
        const xml = value => String(value).replaceAll("&", "&amp;").replaceAll("'", "&apos;").replaceAll("<", "&lt;");
        const output = [indent + "<line ascent='" + number(line.ascent) + "' descent='" + number(line.descent) +
            "' rotation='" + line.rotation + "'>", indent + "  <elements>"];
        for (const glyph of glyphs) {
            const x = number(glyphLeft(line, glyph)), y = number(line.baselineOffset);
            if (glyph.graphic) {
                output.push(indent + "    <graphic x='" + x + "' y='" + y + "' width='" + number(glyph.width) + "'/>");
                continue;
            }
            const format = glyph.format, font = format.fontDescription, style = styleOf(format);
            const embedded = font?.fontLookup === "embeddedCFF";
            const gid = glyphIndex(style.family, glyph.text.codePointAt(0));
            const argb = ((Math.round(format.alpha * 255) << 24 | format.color & 0xffffff) >>> 0).toString(16).padStart(8, "0");
            output.push(indent + "    <glyph isEmbedded='" + flag(embedded) + "' fontName='" + xml(font?.fontName ?? style.family) +
                "' isBold='" + flag(style.weight === "bold") + "' isItalic='" + flag(style.posture === "italic") +
                "' gid='" + gid + "' pointSize='" + number(format.fontSize) + "' x='" + x + "' y='" + y +
                "' rotation='" + glyph.rotation + "' color='#" + argb.toUpperCase() + "'/>");
        }
        output.push(indent + "  </elements>", indent + "  <clusters>");
        glyphs.forEach((glyph, index) => {
            const x = glyphLeft(line, glyph);
            output.push(indent + "    <cluster xLeft='" + number(x) + "' xCenter='" + number(x + glyph.width / 2) +
                "' xRight='" + number(x + glyph.width) + "' cursorOnLeft='" + flag(index > 0) +
                "' cursorOnRight='y' wordBoundaryOnLeft='" + flag(view.getAtomWordBoundaryOnLeft(index)) +
                "' wordBoundaryOnRight='" + flag(index + 1 === glyphs.length || view.getAtomWordBoundaryOnLeft(index + 1)) + "'/>");
        });
        output.push(indent + "  </clusters>", indent + "</line>");
        return output.join("\n") + "\n";
    }
    const baselineAt = (metrics, name) => {
        switch (name) {
        case "ascent": case "ideographicTop": return -metrics.ascent;
        case "descent": case "ideographicBottom": return metrics.descent;
        case "ideographicCenter": return (metrics.descent - metrics.ascent) / 2;
        default: return 0;
        }
    };

    const regionsByInstance = new WeakMap(), regionToken = Symbol();
    class TextLineMirrorRegion {
        constructor(token, data) {
            if (token !== regionToken) throw argumentError("Les régions sont créées par TextLine.");
            regionsByInstance.set(this, data);
            tag(this, "TextLineMirrorRegion");
        }
        get element() { return regionsByInstance.get(this).element; }
        get mirror() { return regionsByInstance.get(this).mirror; }
        get textLine() { return regionsByInstance.get(this).view; }
        get bounds() {
            const {left, top, width, height} = regionsByInstance.get(this);
            return rectangle(left, top, width, height);
        }
        get nextRegion() { return linkedRegion(this, true); }
        get previousRegion() { return linkedRegion(this, false); }
    }

    function linkedRegion(region, forward) {
        const {line, element} = regionsByInstance.get(region);
        let current = line, index = line.regions.indexOf(region);
        while (current) {
            while (forward ? ++index < current.regions.length : --index >= 0)
                if (current.regions[index].element === element) return current.regions[index];
            current = lines.get(forward ? current.next : current.previous);
            if (current) index = forward ? -1 : current.regions.length;
        }
        return null;
    }

    function mirrorRegions(view, line) {
        const regions = [];
        const last = line.glyphs.findLastIndex(glyph => !glyph.space && !glyph.mandatory);
        for (let begin = 0; begin <= last;) {
            const first = line.glyphs[begin], element = first.element;
            let end = begin + 1;
            while (end <= last && line.glyphs[end].element === element) end++;
            const mirrors = [];
            for (let member = element; member; member = member.groupElement)
                if (member.eventMirror) mirrors.unshift(member);
            if (mirrors.length) {
                const firstLeft = glyphLeft(line, first), lastGlyph = line.glyphs[end - 1], lastLeft = glyphLeft(line, lastGlyph);
                const left = Math.min(firstLeft, lastLeft), right = Math.max(firstLeft + first.width, lastLeft + lastGlyph.width);
                const top = line.baselineOffset - line.baselineMetrics.ascent;
                const height = line.baselineMetrics.ascent + line.baselineMetrics.descent;
                for (const member of mirrors) regions.push(new TextLineMirrorRegion(regionToken,
                    {line, view, element: member, mirror: member.eventMirror, left, top, width: right - left, height}));
            }
            begin = end;
        }
        return regions;
    }

    function mirrorsAt(view, x, y) {
        const line = lines.get(view);
        if (line?.validity !== "valid" || !line.regions.length) return [];
        const point = view.globalToLocal({x, y});
        const angle = -line.rotation * Math.PI / 180;
        const localX = point.x * Math.cos(angle) - point.y * Math.sin(angle);
        const localY = point.x * Math.sin(angle) + point.y * Math.cos(angle);
        const dispatchers = new Set();
        for (const region of line.regions) {
            const data = regionsByInstance.get(region);
            if (localX >= data.left && localX < data.left + data.width &&
                localY >= data.top && localY < data.top + data.height) dispatchers.add(data.mirror);
        }
        return [...dispatchers];
    }

    function buildLine(data, reused) {
        const facade = reused ? lines.get(reused).facade : lineView();
        const {view, node} = facade;
        const lastInk = data.glyphs.findLast(glyph => !glyph.space && !glyph.mandatory);
        const settings = {facade, ...data, validity: "valid", graphics: lines.get(view)?.graphics ?? [],
            width: lastInk ? lastInk.x + lastInk.width : 0, ascent: 0, descent: 0,
            totalAscent: 0, totalDescent: 0, previous: null, next: null};
        for (const glyph of settings.glyphs) {
            settings.totalAscent = Math.max(settings.totalAscent, glyph.ascent);
            settings.totalDescent = Math.max(settings.totalDescent, glyph.descent);
            if (!glyph.graphic) {
                settings.ascent = Math.max(settings.ascent, glyph.ascent);
                settings.descent = Math.max(settings.descent, glyph.descent);
            }
        }
        const font = settings.block?.baselineFontDescription;
        const metrics = font ? measure(new ElementFormat(font, settings.block.baselineFontSize), "M") : settings;
        settings.baselineMetrics = {ascent: metrics.ascent, descent: metrics.descent};
        settings.baselineOffset = -baselineAt(settings.baselineMetrics, settings.block?.baselineZero ?? "roman");
        settings.regions = mirrorRegions(view, settings);
        lines.set(view, settings);
        paint(node, view, settings);
        if (reused) return view;
        const state = () => lines.get(view);
        const atom = index => {
            const line = state();
            if (line.validity === "static") throw new Error("Ligne de texte statique.");
            replaceRange(line.glyphs.length, index, index + 1);
            return line.glyphs[index];
        };
        const left = glyph => glyphLeft(state(), glyph);
        const readers = {
            ascent: () => state().ascent, descent: () => state().descent,
            textWidth: () => state().width, unjustifiedTextWidth: () => state().unjustifiedWidth ?? state().width,
            textHeight: () => state().ascent + state().descent,
            totalAscent: () => state().totalAscent, totalDescent: () => state().totalDescent,
            totalHeight: () => state().totalAscent + state().totalDescent,
            specifiedWidth: () => state().specifiedWidth,
            rawTextLength: () => state().end - state().begin,
            textBlockBeginIndex: () => state().begin,
            atomCount: () => state().glyphs.length, hasGraphicElement: () => state().glyphs.some(glyph => !!glyph.graphic),
            hasTabs: () => state().glyphs.some(glyph => glyph.text === "\t"),
            textBlock: () => state().block, previousLine: () => state().previous, nextLine: () => state().next,
            mirrorRegions: () => state().regions.length ? vector("flash.text.engine.TextLineMirrorRegion", state().regions) : null,
        };
        Object.defineProperties(view, Object.fromEntries(Object.entries(readers).map(([key, get]) => [key, {get}])));
        Object.defineProperty(view, "validity", {
            get: () => state().validity,
            set(value) {
                lineValidity(value);
                if (value === "static") state().block?.[detachLine](view);
                state().validity = value;
            },
        });
        return Object.assign(view, {
            userData: null,
            dump() { return dumpHeader + dumpLine(view); },
            getAtomBounds(index) {
                const glyph = atom(index), {baselineMetrics, baselineOffset} = state();
                return rectangle(left(glyph), baselineOffset - baselineMetrics.ascent, glyph.width,
                    baselineMetrics.ascent + baselineMetrics.descent);
            },
            getAtomCenter(index) { const glyph = atom(index); return left(glyph) + glyph.width / 2; },
            getAtomBidiLevel(index) { atom(index); return state().bidi; },
            getAtomTextBlockBeginIndex(index) { return atom(index).begin; },
            getAtomTextBlockEndIndex(index) { return atom(index).end; },
            getAtomGraphic(index) { return atom(index).graphic?.graphic ?? null; },
            getAtomTextRotation(index) { return "rotate" + (atom(index).rotation + state().rotation) % 360; },
            getAtomWordBoundaryOnLeft(index) {
                const glyph = atom(index), line = state();
                if (!line.wordStarts) {
                    const text = line.block?.content?.rawText ?? "";
                    line.wordStarts = new Set(Array.from(segmenter(glyph.format?.locale ?? "en", "word").segment(text), part => part.index));
                }
                return line.wordStarts.has(glyph.begin);
            },
            getBaselinePosition(name) {
                const line = state();
                return baselineAt(line.baselineMetrics, textBaseline(name)) + line.baselineOffset;
            },
            getMirrorRegion(mirror) {
                const {regions} = state();
                if (!regions.length) throw typeError("Aucune région miroir.", 1009);
                return regions.find(region => region.mirror === mirror) ?? null;
            },
            flushAtomData() { state().wordStarts = undefined; },
            getAtomIndexAtCharIndex(index) { return state().glyphs.findIndex(glyph => glyph.begin <= index && index < glyph.end); },
            getAtomIndexAtPoint(x, y) {
                const point = view.globalToLocal({x, y}), line = state();
                if (point.y < line.baselineOffset - line.baselineMetrics.ascent ||
                    point.y > line.baselineOffset + line.baselineMetrics.descent) return -1;
                return line.glyphs.findIndex(glyph => left(glyph) <= point.x && point.x < left(glyph) + glyph.width);
            },
        });
    }

)JS" R"JS(    class TextBlock {
        #content = null;
        #atoms = null;
        #first = null;
        #last = null;
        #result = null;
        #rotation = "rotate0";
        #bidi = 0;
        #tabs = null;
        #justifier;
        #baselineZero = "roman";
        #baselineFontDescription = null;
        #baselineFontSize = 12;
        userData = null;
        constructor(content = null, tabs = null, justifier = null, rotation = "rotate0", baseline = "roman", bidi = 0,
            nonLinearScaling = true, baselineFont = null, baselineSize = 12) {
            this.applyNonLinearFontScaling = nonLinearScaling;
            this.content = content;
            this.tabStops = tabs;
            this.textJustifier = justifier ?? new SpaceJustifier();
            this.lineRotation = rotation;
            this.bidiLevel = bidi;
            this.baselineZero = baseline;
            this.baselineFontDescription = baselineFont;
            this.baselineFontSize = baselineSize;
            tag(this, "TextBlock");
        }
        #nonLinear = true;
        get applyNonLinearFontScaling() { return this.#nonLinear; }
        set applyNonLinearFontScaling(value) {
            if (this.#nonLinear === Boolean(value)) return;
            this.#nonLinear = Boolean(value);
            this[elementChanged]();
        }
        dump() {
            let xml = dumpHeader + "<block>\n";
            for (let view = this.#first; view; view = view.nextLine) xml += dumpLine(view, "  ");
            return xml + "</block>\n";
        }
        get content() { return this.#content; }
        set content(value) {
            if (value === this.#content) return;
            if (value != null) {
                const state = ownership.get(value);
                if (!state || state.group || state.block) throw argumentError("Contenu déjà rattaché ou invalide.");
            }
            if (this.#content) ownership.get(this.#content).block = null;
            this.#content = value;
            if (value) ownership.get(value).block = this;
            this[elementChanged]();
        }
        get lineRotation() { return this.#rotation; }
        set lineRotation(value) {
            this.#rotation = textRotation(value);
            if (value === "auto") this.#rotation = "rotate0";
            this[elementChanged]();
        }
        get bidiLevel() { return this.#bidi; }
        set bidiLevel(value) {
            if (!Number.isInteger(value) || value < 0 || value > 61) throw argumentError("Niveau bidirectionnel invalide.");
            this.#bidi = value;
            this[elementChanged]();
        }
        get baselineZero() { return this.#baselineZero; }
        set baselineZero(value) { this.#baselineZero = textBaseline(value); this[elementChanged](); }
        get baselineFontDescription() { return this.#baselineFontDescription; }
        set baselineFontDescription(value) {
            if (value != null && !(value instanceof FontDescription)) throw argumentError("Police de référence invalide.");
            this.#baselineFontDescription = value ?? null;
            this[elementChanged]();
        }
        get baselineFontSize() { return this.#baselineFontSize; }
        set baselineFontSize(value) { this.#baselineFontSize = positive(value); this[elementChanged](); }
        get firstLine() { return this.#first; }
        get lastLine() { return this.#last; }
        get tabStops() {
            if (!this.#tabs) return null;
            return vector("flash.text.engine.TabStop", this.#tabs.map(item =>
                new TabStop(item.alignment, item.position, item.decimalAlignmentToken)));
        }
        set tabStops(value) {
            const tabs = Array.from(value ?? []);
            if (tabs.some((item, index) => !(item instanceof TabStop) || index && tabs[index - 1].position >= item.position))
                throw argumentError("Tabulations non triées ou invalides.");
            this.#tabs = value == null ? null : tabs.map(item =>
                new TabStop(item.alignment, item.position, item.decimalAlignmentToken));
            this[elementChanged]();
        }
        get textJustifier() { return this.#justifier.clone(); }
        set textJustifier(value) {
            if (!(value instanceof TextJustifier)) throw argumentError("Justification de texte invalide.");
            this.#justifier = value.clone();
            this[elementChanged]();
        }
        get textLineCreationResult() { return this.#result; }
        get firstInvalidLine() {
            for (let line = this.#first; line; line = line.nextLine)
                if (line.validity !== "valid") return line;
            return null;
        }
        [elementChanged]() {
            this.#atoms = null;
            this.#result = null;
            for (let line = this.#first; line; line = line.nextLine) line.validity = "possiblyInvalid";
        }
        [detachLine](view) {
            const line = lines.get(view);
            if (line.previous) lines.get(line.previous).next = line.next;
            else this.#first = line.next;
            if (line.next) lines.get(line.next).previous = line.previous;
            else this.#last = line.previous;
            line.block = line.previous = line.next = null;
        }
        #create(reused, previous = null, width = maxWidth, lineOffset = 0, force = false) {
            width = number(width);
            if (width > maxWidth || width < 0 && !force) throw argumentError("Largeur de ligne invalide.");
            const earlier = previous && lines.get(previous);
            if (previous && (earlier?.block !== this || earlier.validity !== "valid"))
                throw argumentError("Ligne précédente invalide.");
            const atoms = this.#atoms ??= this.#content ? makeAtoms(this.#content) : [];
            const start = earlier?.nextAtom ?? 0;
            const composed = compose(atoms, start, width, number(lineOffset), force, this.#tabs ?? [], this.#justifier);
            this.#result = composed.result;
            if (!composed.glyphs) return null;
            const {glyphs, nextAtom} = composed, data = {glyphs, nextAtom, block: this, specifiedWidth: width,
                begin: glyphs[0].begin, end: glyphs.at(-1).end, rotation: rotations[this.#rotation], bidi: this.#bidi};
            data.unjustifiedWidth = justify(glyphs, width, this.#justifier, composed.last);
            const replaced = earlier ? earlier.next : this.#first;
            if (reused && (reused === previous || !lines.has(reused))) throw argumentError("Ligne à réutiliser invalide.");
            if (reused && reused !== replaced) lines.get(reused).block?.[detachLine](reused);
            const next = replaced?.nextLine ?? null;
            if (replaced) this[detachLine](replaced);
            const view = buildLine(data, reused), line = lines.get(view);
            line.previous = previous;
            line.next = next;
            if (earlier) earlier.next = view;
            else this.#first = view;
            if (next) lines.get(next).previous = view;
            else this.#last = view;
            return view;
        }
        createTextLine(...args) { return this.#create(null, ...args); }
        recreateTextLine(line, ...args) { return this.#create(line, ...args); }
        releaseLineCreationData() { this.#atoms = null; }
        releaseLines(first, last) {
            if (first?.textBlock !== this || last?.textBlock !== this) throw argumentError("Lignes d’un autre bloc.");
            let end = first;
            while (end && end !== last) end = end.nextLine;
            if (!end) throw argumentError("Ordre de lignes invalide.");
            const after = last.nextLine;
            for (let line = first; line !== after;) {
                const next = line.nextLine;
                this[detachLine](line);
                line.validity = "invalid";
                line = next;
            }
        }
        getTextLineAtCharIndex(index) {
            for (let line = this.#first; line; line = line.nextLine)
                if (line.getAtomIndexAtCharIndex(index) !== -1) return line;
            return null;
        }
        #boundary(index, mode, next) {
            const text = this.#content?.rawText ?? "";
            replaceRange(text.length, index, index);
            if (!text.length || (next ? index === text.length : index === 0)) return index;
            const block = segmenter("en", mode).segment(text).containing(next ? index : index - 1);
            return next ? block.index + block.segment.length : block.index;
        }
        findNextAtomBoundary(index) { return this.#boundary(index, "grapheme", true); }
        findPreviousAtomBoundary(index) { return this.#boundary(index, "grapheme", false); }
        findNextWordBoundary(index) { return this.#boundary(index, "word", true); }
        findPreviousWordBoundary(index) { return this.#boundary(index, "word", false); }
    }

    const classes = {ContentElement, TextElement, GroupElement, GraphicElement, FontDescription, ElementFormat,
        FontMetrics, TextBlock, TabStop, TextJustifier, SpaceJustifier, EastAsianJustifier, TextLineMirrorRegion};
    return {
        classes, mirrorsAt,
        contentSample() {
            const sample = new TextElement("");
            return Object.setPrototypeOf(sample, ContentElement.prototype);
        },
        mirrorSample: () => new TextLineMirrorRegion(regionToken,
            {line: {regions: []}, view: null, element: null, mirror: null, left: 0, top: 0, width: 0, height: 0}),
        lineSample: () => buildLine({glyphs: [], specifiedWidth: 0, begin: 0, end: 0, rotation: 0, bidi: 0}),
    };
}
)JS";
}
