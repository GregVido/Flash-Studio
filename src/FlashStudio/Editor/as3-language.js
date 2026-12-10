import { StreamLanguage, HighlightStyle, tags, pickedCompletion, Transaction } from "./vendor/codemirror.js";
import platformMembers from "./platform-members.js";

const words = new Set(("as break case catch class const continue default delete do dynamic else extends final finally " +
    "for each function get if implements import in include instanceof interface internal is namespace native new override " +
    "package private protected public return set static super switch this throw try typeof use var while with").split(" "));
const builtins = ("Array Boolean Class Date DefinitionError Error EvalError Function int Math Namespace Number Object " +
    "QName RangeError ReferenceError RegExp SecurityError String SyntaxError TypeError uint URIError Vector VerifyError void XML XMLList").split(" ");
const literals = new Set(["true", "false", "null", "undefined", "NaN", "Infinity"]);
const name = "[A-Za-z_$][\\w$]*";
const path = `${name}(?:\\s*\\.\\s*${name})*`;
const typeName = `(?:${path}(?:\\s*\\.\\s*<[\\w$.\\s*<>]+>)?|\\*)`;
const documentInfo = new WeakMap();

const shortName = qualified => qualified.slice(qualified.lastIndexOf(".") + 1);
const packageName = qualified => qualified.slice(0, Math.max(0, qualified.lastIndexOf(".")));
const stripSpace = value => value.replace(/\s/g, "");

const asDefinition = entry => Array.isArray(entry) ? { members: entry } : entry;
const memberKey = item => `${Boolean(item.isStatic)}:${item.label}`;

export function makeCatalog(movie = {}, platform = [], sdk = {}) {
    const symbols = new Map();
    const platformNames = new Set(platform);
    const classes = new Map();
    for (const source of [platformMembers, sdk, movie]) {
        for (const [qualified, entry] of Object.entries(source)) {
            if (!entry) continue;
            const previous = classes.get(qualified);
            const definition = asDefinition(entry);
            const members = new Map((previous?.members ?? []).map(item => [memberKey(item), item]));
            for (const member of definition.members ?? []) {
                const key = memberKey(member);
                // Prefer a getter's return type over the paired setter's void return.
                if (/\bfunction set\s/.test(member.detail) && /\bfunction get\s/.test(members.get(key)?.detail ?? ""))
                    continue;
                members.set(key, member);
            }
            classes.set(qualified, { ...previous, ...definition, members: [...members.values()] });
        }
    }
    for (const qualified of [...builtins, ...platform, ...classes.keys(), ...Object.keys(movie)]) {
        const label = shortName(qualified);
        const kind = platformNames.has(qualified) && /^[a-z]/.test(label) ? "function" : "class";
        symbols.set(qualified, { qualified, label, kind });
    }
    const byShort = new Map();
    for (const symbol of symbols.values()) {
        const list = byShort.get(symbol.label) ?? [];
        list.push(symbol);
        byShort.set(symbol.label, list);
    }
    return { symbols: [...symbols.values()], byShort, classes };
}

export function language(catalog) {
    return StreamLanguage.define({
        name: "ActionScript 3",
        startState: () => ({ comment: false, type: false }),
        languageData: { commentTokens: { line: "//", block: { open: "/*", close: "*/" } } },
        token(stream, state) {
            if (state.comment) {
                if (stream.skipTo("*/")) {
                    stream.match("*/");
                    state.comment = false;
                } else {
                    stream.skipToEnd();
                }
                return "blockComment";
            }
            if (stream.eatSpace()) return null;
            if (stream.match("//")) {
                stream.skipToEnd();
                return "lineComment";
            }
            if (stream.match("/*")) {
                state.comment = true;
                return "blockComment";
            }
            if (stream.match(/^(?:"(?:[^"\\]|\\.)*(?:"|$)|'(?:[^'\\]|\\.)*(?:'|$))/)) {
                state.type = false;
                return "string";
            }
            if (stream.match(/^(?:0[xX][\da-fA-F]+|(?:\d+\.?\d*|\.\d+)(?:[eE][+-]?\d+)?)/)) {
                state.type = false;
                return "number";
            }
            if (stream.match(/^[A-Za-z_$][\w$]*/)) {
                const word = stream.current();
                const type = state.type || builtins.includes(word) || catalog.byShort.get(word)?.some(item => item.kind === "class");
                state.type = ["as", "is", "extends", "implements", "new", "class", "interface", "instanceof"].includes(word);
                if (literals.has(word)) return "atom";
                if (words.has(word)) return "keyword";
                return type ? "typeName" : "variableName";
            }
            if (stream.match(".<") || stream.match(":")) {
                state.type = true;
                return "punctuation";
            }
            if (!stream.match(".")) stream.next();
            state.type = false;
            return "punctuation";
        }
    });
}

export const colors = HighlightStyle.define([
    { tag: tags.keyword, color: "#ae9dff" },
    { tag: tags.typeName, color: "#80dbbe" },
    { tag: tags.string, color: "#9ad9a4" },
    { tag: [tags.number, tags.atom], color: "#ffbe74" },
    { tag: [tags.lineComment, tags.blockComment], color: "#9caebe" }
]);

export const lightColors = HighlightStyle.define([
    { tag: tags.keyword, color: "#6232a2" },
    { tag: tags.typeName, color: "#096855" },
    { tag: tags.string, color: "#346424" },
    { tag: [tags.number, tags.atom], color: "#943d0e" },
    { tag: [tags.lineComment, tags.blockComment], color: "#54687b" }
]);

function inspect(doc) {
    const previous = documentInfo.get(doc);
    if (previous) return previous;
    const source = doc.toString();
    // Mask comments and strings without moving offsets used by completion edits.
    const protectedRanges = [];
    const masked = source.replace(/\/\/[^\r\n]*|\/\*[\s\S]*?(?:\*\/|$)|"(?:[^"\\\r\n]|\\[^\r\n])*(?:"|$)|'(?:[^'\\\r\n]|\\[^\r\n])*(?:'|$)/gm,
        (token, start) => {
            const string = token.startsWith('"') || token.startsWith("'");
            const open = token.startsWith("//") || (token.startsWith("/*") && !token.endsWith("*/")) ||
                (string && (token.length === 1 || !/(?:^|[^\\])(?:\\\\)*["']$/.test(token)));
            protectedRanges.push({ start, end: start + token.length, open });
            return token.replace(/[^\r\n]/g, " ");
        });
    const pack = new RegExp(`\\bpackage\\s*(${path})?\\s*\\{`).exec(masked);
    const packageEnd = pack ? pack.index + pack[0].length : 0;
    const imports = [...masked.matchAll(new RegExp(`\\bimport\\s+(${path}(?:\\s*\\.\\s*\\*)?)\\s*;`, "g"))]
        .map(match => ({ name: stripSpace(match[1]), start: match.index, end: match.index + match[0].length }));
    const info = { source, masked, protectedRanges, package: stripSpace(pack?.[1] ?? ""), packageEnd, imports };
    documentInfo.set(doc, info);
    return info;
}

function localBindings(info, position) {
    const text = info.masked.slice(0, position);
    const tokens = new RegExp(
        `\\bfunction\\s*(?:(?:get|set)\\s+)?(?:${name}\\s*)?\\(|` +
        `\\b(?:var|const)\\s+(${name})(?:\\s*:\\s*(${typeName}))?|` +
        `(?<=[;{}\\r\\n])\\s*(${name})\\s*=(?!=)|[(){};]`, "g");
    const parameters = new RegExp(`^\\s*(\\.\\.\\.)?(${name})(?:\\s*:\\s*(${typeName}))?(?=\\s*(?:=|$))`);
    const scopes = [];
    let depth = 0;
    let signature;
    for (const token of text.matchAll(tokens)) {
        const value = token[0];
        if (signature?.parens) {
            if (value === "(") signature.parens++;
            if (value === ")" && --signature.parens === 0) signature.end = token.index;
            continue;
        }
        if (value.startsWith("function")) {
            signature = { start: token.index + value.length, end: text.length, parens: 1 };
        } else if (value === "{") {
            depth++;
            if (signature) {
                const bindings = new Map();
                for (const parameter of splitArguments(text.slice(signature.start, signature.end))) {
                    const match = parameters.exec(parameter);
                    if (match) bindings.set(match[2], match[1] ? "Array" : stripSpace(match[3] ?? "*"));
                }
                scopes.push({ depth, bindings, inferred: new Set() });
                signature = undefined;
            }
        } else if (value === "}") {
            if (scopes.at(-1)?.depth === depth) scopes.pop();
            depth--;
            signature = undefined;
        } else if (value === ";") {
            signature = undefined;
        } else if (token[1] && scopes.length) {
            const end = token.index + value.length;
            const assignment = /^\s*=/.exec(text.slice(end, end + 128));
            const declared = stripSpace(token[2] ?? "*");
            const inferred = declared === "*" && assignment ? initializerType(info, end + assignment[0].length, position) : "";
            const scope = scopes.at(-1);
            if (declared === "*") scope.inferred.add(token[1]);
            else scope.inferred.delete(token[1]);
            scope.bindings.set(token[1], inferred || declared);
        } else if (token[3] && scopes.length) {
            const scope = scopes.findLast(item => item.bindings.has(token[3]));
            if (scope?.inferred.has(token[3])) {
                const end = token.index + value.length;
                scope.bindings.set(token[3], scope.depth === depth ? initializerType(info, end, position) || "*" : "*");
            }
        }
    }
    return new Map(scopes.flatMap(scope => [...scope.bindings]));
}

function splitArguments(text) {
    const parts = [];
    let start = 0, depth = 0;
    for (let index = 0; index < text.length; index++) {
        const char = text[index];
        if ("([{".includes(char) || (char === "<" && /[.>]$/.test(text.slice(start, index).trimEnd()))) depth++;
        if (")]}".includes(char) || (char === ">" && depth)) depth--;
        if (char === "," && depth === 0) {
            parts.push(text.slice(start, index));
            start = index + 1;
        }
    }
    parts.push(text.slice(start));
    return parts;
}

function initializerType(info, start, end) {
    const first = /\S/.exec(info.source.slice(start, end));
    if (!first) return "";
    start += first.index;
    const value = info.masked.slice(start, Math.min(end, start + 512));
    const next = new RegExp(`^new\\s+(${typeName})(?=\\s*[(;,)}]|\\s*$)`).exec(value);
    if (next) return stripSpace(next[1]);
    const cast = new RegExp(`^(${typeName})\\s*\\(`).exec(value);
    if (cast && builtins.includes(cast[1])) return cast[1];
    if (first[0] === '"' || first[0] === "'") return "String";
    if (first[0] === "[") return "Array";
    if (first[0] === "{") return "Object";
    if (/^(?:true|false)\b/.test(value)) return "Boolean";
    if (/^[-+]?(?:\d|\.\d)/.test(value)) return "Number";
    if (/^function\b/.test(value)) return "Function";
    return "";
}

function visibleClass(label, info, catalog) {
    if (label.includes(".")) return label;
    const choices = catalog.byShort.get(label) ?? [];
    const local = choices.find(candidate => packageName(candidate.qualified) === info.package);
    if (local) return local.qualified;
    const explicit = info.imports.find(item => shortName(item.name) === label);
    if (explicit) return explicit.name;
    const wildcard = choices.filter(candidate => info.imports.some(item => item.name === `${packageName(candidate.qualified)}.*`));
    return wildcard.length === 1 ? wildcard[0].qualified : choices.length === 1 ? choices[0].qualified : undefined;
}

const typeOfMember = item => {
    const signature = item.type === "method" || /\bfunction [gs]et\b/.test(item.detail);
    const delimiter = signature ? item.detail.lastIndexOf(")") + 1 : item.detail.indexOf(":");
    const type = new RegExp(`^\\s*:\\s*(${typeName})`).exec(item.detail.slice(delimiter));
    return stripSpace(type?.[1] ?? "*");
};

function resolveType(type, info, catalog) {
    const generic = /^Vector\.<(.+)>$/.exec(type);
    if (generic) return { name: "Vector", element: generic[1] };
    const qualified = visibleClass(type, info, catalog);
    const name = qualified && catalog.classes.has(qualified) ? qualified : undefined;
    return name ? { name } : type === "*" ? { name: "Object" } : undefined;
}

function classContext(qualified, fallback) {
    return { package: packageName(qualified), imports: fallback.imports, classDefinition: fallback.classDefinition };
}

function editedClass(info, qualified, original) {
    if (info.classDefinition?.qualified === qualified) return info.classDefinition;
    const header = new RegExp(`\\b(?:class|interface)\\s+(${name})(?:\\s+extends\\s+(${path}))?[^{};]*\\{`, "g");
    const definition = [...info.masked.matchAll(header)].find(match => match[1] === shortName(qualified ?? ""));
    if (!definition) return original;
    const members = new Map((original?.members ?? []).map(item => [memberKey(item), item]));
    const declaration = new RegExp(
        `[{}]|\\b((?:(?:public|private|protected|internal|override|final|static|native)\\s+)*)(function|var|const)\\s+` +
        `(?:(get|set)\\s+)?(${name})\\s*`, "g");
    declaration.lastIndex = definition.index + definition[0].length;
    let depth = 1, match;
    while (depth && (match = declaration.exec(info.masked))) {
        if (match[0] === "{") depth++;
        if (match[0] === "}") depth--;
        if (depth !== 1 || !match[4] || match[4] === definition[1]) continue;
        const [, modifiers, kind, accessor, label] = match;
        let end = declaration.lastIndex;
        if (kind === "function" && info.masked[end] === "(") {
            let parens = 1;
            while (++end < info.masked.length && parens) {
                if (info.masked[end] === "(") parens++;
                if (info.masked[end] === ")") parens--;
                if (info.masked[end] === "{" || info.masked[end] === ";") break;
            }
            if (parens) continue;
        }
        const annotation = new RegExp(`^\\s*:\\s*${typeName}`).exec(info.masked.slice(end, end + 512))?.[0] ?? "";
        const detail = info.source.slice(match.index, end + annotation.length).trim();
        const item = { label, detail, isStatic: /\bstatic\b/.test(modifiers),
            isPublic: /\bpublic\b/.test(modifiers) || definition[0].startsWith("interface "),
            type: kind === "function" && !accessor ? "method" : "property" };
        const key = memberKey(item);
        if (accessor !== "set" || !/\bfunction get\b/.test(members.get(key)?.detail ?? ""))
            members.set(key, item);
    }
    return info.classDefinition = { ...original, qualified, base: stripSpace(definition[2] ?? original?.base ?? "Object"),
        members: [...members.values()] };
}

function accessibleMembers(reference, info, catalog, currentClass) {
    const options = new Map(), pending = [reference.name], visited = new Set();
    for (let index = 0; index < pending.length; index++) {
        const qualified = pending[index];
        if (visited.has(qualified)) continue;
        visited.add(qualified);
        const source = qualified === currentClass ? info.classDefinition ?? catalog.classes.get(qualified) : catalog.classes.get(qualified);
        if (!source) continue;
        for (const member of source.members) {
            if ((!member.isPublic && !(reference.internal && qualified === currentClass)) ||
                Boolean(member.isStatic) !== Boolean(reference.isStatic) || options.has(member.label))
                continue;
            const detail = reference.element ? member.detail.replace(/\bT\b/g, reference.element) : member.detail;
            options.set(member.label, { ...member, detail, owner: qualified });
        }
        if (reference.isStatic) continue;
        const owner = classContext(qualified, info);
        for (const parent of [source.base, ...(source.interfaces ?? [])]) {
            const resolved = parent && resolveType(parent, owner, catalog);
            if (resolved) pending.push(resolved.name);
        }
    }
    return [...options.values()];
}

function receiverParts(text, end) {
    const parts = [];
    const start = Math.max(0, end - 4096);
    const skipSpace = () => { while (end > start && /\s/.test(text[end - 1])) end--; };
    skipSpace();
    if (text[--end] !== ".") return null;
    while (end > start && parts.length < 24) {
        skipSpace();
        const operations = [];
        while (end > start && ")]".includes(text[end - 1])) {
            const close = text[--end], open = close === ")" ? "(" : "[";
            let depth = 1;
            while (end > start && depth) {
                const char = text[--end];
                if (char === open) depth--;
                if (char === close) depth++;
            }
            if (depth) return null;
            operations.unshift(close === ")" ? "call" : "index");
            skipSpace();
        }
        const token = /[A-Za-z_$][\w$]*$/.exec(text.slice(start, end));
        if (!token || /[\w$]/.test(text[start + token.index - 1] ?? "")) return null;
        parts.unshift({ name: token[0], operations });
        end = start + token.index;
        skipSpace();
        if (text[end - 1] !== ".") break;
        end--;
    }
    return parts.length ? parts : null;
}

function receiverType(parts, bindings, info, catalog, className) {
    const currentClass = info.classDefinition ?? catalog.classes.get(className);
    const first = parts[0];
    let reference, remaining = parts.slice(1);
    if (first.name === "this" || first.name === "super") {
        reference = first.name === "this" && currentClass ? { name: className, internal: true } :
            currentClass?.base && resolveType(currentClass.base, info, catalog);
    } else if (bindings.has(first.name)) {
        reference = resolveType(bindings.get(first.name), info, catalog);
    } else {
        const own = currentClass && accessibleMembers({ name: className, internal: true }, info, catalog, className)
            .find(member => member.label === first.name);
        if (own) {
            reference = resolveType(typeOfMember(own), classContext(own.owner, info), catalog);
            if (first.operations[0] === "call" && own.type === "method") first.operations.shift();
        } else {
            let end = parts.findIndex(part => part.operations.length);
            if (end < 0) end = parts.length - 1;
            for (let index = end; index >= 0; index--) {
                const qualified = parts.slice(0, index + 1).map(part => part.name).join(".");
                reference = resolveType(qualified, info, catalog);
                if (reference) {
                    reference.isStatic = true;
                    if (parts[index].operations[0] === "call") {
                        reference.isStatic = false;
                        parts[index].operations.shift();
                    }
                    first.operations = parts[index].operations;
                    remaining = parts.slice(index + 1);
                    break;
                }
            }
        }
    }
    const apply = operations => {
        for (const op of operations) {
            if (!reference) break;
            if (op === "index")
                reference = resolveType(reference.element ?? (reference.name === "XMLList" ? "XML" :
                    reference.name === "String" ? "String" : "*"), info, catalog);
            else
                reference = { name: "Object" };
        }
    };
    apply(first.operations);
    for (const segment of remaining) {
        if (!reference) return undefined;
        const member = accessibleMembers(reference, info, catalog, className).find(item => item.label === segment.name);
        if (!member) return undefined;
        const called = segment.operations[0] === "call" && member.type === "method";
        reference = member.type === "method" && !called ? { name: "Function" } :
            resolveType(typeOfMember(member), classContext(member.owner, info), catalog);
        apply(segment.operations.slice(called ? 1 : 0));
    }
    return reference;
}

function importCompletion(view, item, from, to, symbol, catalog) {
    const info = inspect(view.state.doc);
    const { qualified, label } = symbol;
    const owner = packageName(qualified);
    const imported = !owner || owner === info.package || info.imports.some(entry => entry.name === qualified);
    const conflicts = info.imports.some(entry => shortName(entry.name) === label && entry.name !== qualified) ||
        catalog.byShort.get(label)?.some(other => packageName(other.qualified) === info.package && other.qualified !== qualified);
    const wildcard = info.imports.filter(entry => entry.name.endsWith(".*"));
    const implicitlyImported = wildcard.some(entry => entry.name === `${owner}.*`) &&
        !catalog.byShort.get(label)?.some(other => other.qualified !== qualified &&
            wildcard.some(entry => entry.name === `${packageName(other.qualified)}.*`));
    let inserted = conflicts ? qualified : label;
    const changes = [];
    let caret = from + inserted.length;
    if (!imported && !conflicts && !implicitlyImported) {
        const after = info.imports.at(-1);
        const importLine = after && view.state.doc.lineAt(after.end);
        const offset = after && !info.masked.slice(after.end, importLine.to).trim() ? importLine.to :
            after?.end ?? info.packageEnd;
        if (offset < from) {
            const indent = after ? /^\s*/.exec(view.state.doc.lineAt(after.start).text)[0] : info.packageEnd ? "    " : "";
            const addition = `${offset ? "\n" : ""}${indent}import ${qualified};${after ? "" : "\n"}`;
            changes.push({ from: offset, insert: addition });
            caret += addition.length;
        } else {
            inserted = qualified;
            caret = from + inserted.length;
        }
    }
    changes.push({ from, to, insert: inserted });
    view.dispatch({ changes, selection: { anchor: caret },
        annotations: [Transaction.userEvent.of("input.complete"), pickedCompletion.of(item)] });
}

export function suggest(catalog, className) {
    return context => {
        const { state, pos, explicit } = context;
        const info = inspect(state.doc);
        if (info.protectedRanges.some(({ start, end, open }) => pos > start && (pos < end || (open && pos === end))))
            return null;
        const line = state.doc.lineAt(pos);
        const preceding = info.masked.slice(line.from, pos);
        const inImport = /^\s*import\s+([\w$.]*)$/.exec(preceding);
        if (inImport) {
            const prefix = inImport[1];
            return { from: pos - prefix.length, options: catalog.symbols.filter(item => item.qualified.includes(".") &&
                item.qualified.toLowerCase().startsWith(prefix.toLowerCase())).map(item => ({ label: item.qualified, type: item.kind })) };
        }
        const current = /[\w$]*$/.exec(preceding)[0];
        const from = pos - current.length;
        const after = state.doc.sliceString(pos, line.to).match(/^[\w$]*/)[0];
        const to = pos + after.length;
        const receiver = receiverParts(info.masked, from);
        if (!receiver && !explicit && current.length < 2) return null;
        const activeClass = editedClass(info, className, catalog.classes.get(className));
        const bindings = localBindings(info, from);
        if (receiver) {
            const reference = receiverType(receiver, bindings, info, catalog, className);
            if (!reference) return null;
            const options = accessibleMembers(reference, info, catalog, className);
            return options.length ? { from, to, options, validFor: /^[\w$]*$/ } : null;
        }
        const prefix = current.toLowerCase();
        const onPrefix = label => label.toLowerCase().startsWith(prefix);
        const options = [];
        for (const [label, detail] of bindings)
            if (onPrefix(label)) options.push({ label, detail, type: "variable", boost: 15 });
        for (const member of activeClass?.members ?? [])
            if (onPrefix(member.label) && !bindings.has(member.label)) options.push({ ...member, boost: 8 });
        for (const word of words)
            if (onPrefix(word)) options.push({ label: word, type: "keyword" });
        for (const symbol of catalog.symbols)
            if (onPrefix(symbol.label)) options.push({ label: symbol.label, detail: packageName(symbol.qualified), type: symbol.kind,
                boost: info.package === packageName(symbol.qualified) ? 4 : 0,
                apply: (view, completion, start, end) => importCompletion(view, completion, start, end, symbol, catalog) });
        return { from, to, options };
    };
}
