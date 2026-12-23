import {
    basicSetup, EditorView, EditorState, Compartment, Prec, keymap,
    syntaxHighlighting, autocompletion, acceptCompletion, completionStatus, indentWithTab, lintGutter, setDiagnostics
} from "./vendor/codemirror.js";
import { language, colors, lightColors, makeCatalog, suggest } from "./as3-language.js";
import { pcodeLanguage, suggestPcode } from "./pcode-language.js";
import platformSymbols from "./platform-symbols.js";
import { codeLink, sourceMemberAtLine } from "./code-navigation.js";

const bridge = window.chrome.webview;
const parent = document.querySelector("#editor");
const locking = new Compartment();
const appearance = new Compartment();
let light = false;
let session;

const frenchPhrases = {
    Find: "Rechercher",
    Replace: "Remplacer",
    next: "suivant",
    previous: "précédent",
    all: "tout",
    "match case": "respecter la casse",
    "by word": "mot entier",
    regexp: "expression régulière",
    replace: "remplacer",
    "replace all": "tout remplacer",
    close: "fermer",
    "Go to line": "Aller à la ligne",
    "go": "aller"
};

const themeRules = {
    "&": { height: "100%", color: "#f0f6ff", backgroundColor: "#0c1220" },
    ".cm-scroller": { fontFamily: "Consolas, monospace", fontSize: "13px", lineHeight: "20px" },
    ".cm-content": { padding: "11px 0 20px", caretColor: "#ffba72" },
    ".cm-line": { padding: "0 14px", minHeight: "20px" },
    ".cm-content[data-navigation]": { cursor: "pointer" },
    ".cm-gutters": { backgroundColor: "#0c1220", color: "#a2b5cd", borderRight: "1px solid #323842" },
    ".cm-lineNumbers .cm-gutterElement": { padding: "0 9px 0 5px", minWidth: "30px" },
    ".cm-gutter-lint:not(:has(.cm-lint-marker))": { display: "none" },
    ".cm-scroller::-webkit-scrollbar": { width: "10px", height: "10px" },
    ".cm-scroller::-webkit-scrollbar-thumb": { backgroundColor: "#4e5967", border: "2px solid #0c1220", borderRadius: "6px" },
    ".cm-scroller::-webkit-scrollbar:horizontal": { height: "12px" },
    ".cm-scroller::-webkit-scrollbar-corner": { backgroundColor: "#0c1220" },
    ".cm-activeLine": { backgroundColor: "#7394c012" },
    ".cm-activeLineGutter": { backgroundColor: "#1d242f" },
    ".cm-cursor": { borderLeftColor: "#ffba72" },
    ".cm-selectionLayer .cm-selectionBackground": { backgroundColor: "#355278" },
    "&.cm-focused > .cm-scroller > .cm-selectionLayer .cm-selectionBackground": { backgroundColor: "#3b65a2" },
    ".cm-content ::selection": { backgroundColor: "#3b65a2" },
    ".cm-tooltip": { backgroundColor: "#20242c", color: "#f0f6ff", borderColor: "#414a58", borderRadius: "5px" },
    ".cm-tooltip-autocomplete ul": { fontFamily: "Consolas, monospace", fontSize: "13px" },
    ".cm-tooltip-autocomplete ul li[aria-selected]": { backgroundColor: "#354969", color: "#fff" },
    ".cm-completionDetail": { color: "#a2b5cd", fontStyle: "normal", marginLeft: "10px" },
    ".cm-completionIcon-class": { color: "#80dbbe" },
    ".cm-completionIcon-function, .cm-completionIcon-method": { color: "#ae9dff" },
    ".cm-diagnostic-error": { borderLeftColor: "#ff9299" }
};
const darkTheme = EditorView.theme(themeRules, { dark: true });
const lightTheme = EditorView.theme({
    ...themeRules,
    "&": { height: "100%", color: "#17232d", backgroundColor: "#f1f5f8" },
    ".cm-content": { padding: "11px 0 20px", caretColor: "#006d64" },
    ".cm-gutters": { backgroundColor: "#edf3f7", color: "#4e6072", borderRight: "1px solid #d1dce5" },
    ".cm-scroller::-webkit-scrollbar-thumb": { backgroundColor: "#879aab", border: "2px solid #f1f5f8", borderRadius: "6px" },
    ".cm-scroller::-webkit-scrollbar-corner": { backgroundColor: "#f1f5f8" },
    ".cm-activeLine": { backgroundColor: "#e4eef7" },
    ".cm-activeLineGutter": { backgroundColor: "#ddeaf4" },
    ".cm-cursor": { borderLeftColor: "#006d64" },
    ".cm-selectionLayer .cm-selectionBackground": { backgroundColor: "#c6ddf0" },
    "&.cm-focused > .cm-scroller > .cm-selectionLayer .cm-selectionBackground": { backgroundColor: "#afd3ef" },
    ".cm-content ::selection": { backgroundColor: "#afd3ef" },
    ".cm-tooltip": { backgroundColor: "#fafcfd", color: "#17232d", borderColor: "#c5d2df", borderRadius: "5px" },
    ".cm-tooltip-autocomplete ul li[aria-selected]": { backgroundColor: "#d4e8f6", color: "#17232d" },
    ".cm-completionDetail": { color: "#4e6072", fontStyle: "normal", marginLeft: "10px" },
    ".cm-completionIcon-class": { color: "#096855" },
    ".cm-completionIcon-function, .cm-completionIcon-method": { color: "#6232a2" },
    ".cm-diagnostic-error": { borderLeftColor: "#ab273d" }
});
const editorAppearance = () => light ? [lightTheme, syntaxHighlighting(lightColors)] :
    [darkTheme, syntaxHighlighting(colors)];

function send(action, data = {}) {
    if (session) bridge.postMessage({ action, id: session.id, ...data });
}

function save() {
    if (session?.dirty && !session.locked) send("save", { source: session.view.state.doc.toString() });
    return true;
}

const workspaceKeys = [
    ["Mod-o", "open"], ["Mod-Shift-o", "folder"], ["Mod-Shift-e", "workspace"],
    ["Mod-w", "close"], ["Ctrl-Tab", "next"], ["Ctrl-Shift-Tab", "previous"],
    ["Mod-1", "resources"], ["Mod-2", "stage"], ["Mod-3", "scripts"], ["Mod-4", "tags"],
    ["Mod-s", "save"], ["Mod-Shift-s", "saveAs"], ["F1", "about"]
].map(([key, name]) => ({ key, run() { send("shortcut", { name }); return true; } }));

function jump(view, line) {
    const start = view.state.doc.line(Math.min(Math.max(line, 1), view.state.doc.lines)).from;
    view.dispatch({ selection: { anchor: start }, effects: EditorView.scrollIntoView(start, { y: "start" }) });
}

function openPreview(message) {
    session?.view.destroy();
    const french = message.locale === "fr";
    document.documentElement.lang = french ? "fr" : "en";
    document.title = message.instructions ? "P-code" : french ? "Code ActionScript" : "ActionScript code";
    const catalog = makeCatalog(message.classes, platformSymbols);
    const symbolAt = (editor, position) => {
        const line = editor.state.doc.lineAt(position);
        const symbol = [...line.text.matchAll(/[\p{L}_$][\p{L}\p{N}_$]*/gu)].find(
            m => m.index <= position - line.from && position - line.from <= m.index + m[0].length);
        if (symbol) return { token: symbol[0], line: line.number, column: symbol.index + 1 };
    };
    const symbolAction = (editor, position, rename = false) => {
        const symbol = symbolAt(editor, position);
        if (rename && !message.canRename) return false;
        if (!message.semantic) {
            if (!rename) send("references", { token: symbol?.token ?? "" });
            return !rename;
        }
        if (!symbol) return false;
        send(rename ? "renameSymbol" : "symbolReferences", symbol);
        return true;
    };
    const navigate = (editor, position, control) => {
        const line = editor.state.doc.lineAt(position);
        const link = codeLink(line.text, position - line.from, control, message.instructions);
        if (!link) return false;
        const { action, ...data } = link;
        send(action, data);
        return true;
    };
    const view = new EditorView({
        parent,
        doc: message.source,
        extensions: [
            appearance.of(editorAppearance()), basicSetup, message.instructions ? pcodeLanguage : language(catalog),
            EditorState.readOnly.of(true),
            EditorState.phrases.of(french ? frenchPhrases : {}),
            EditorView.contentAttributes.of({ tabindex: "0", "aria-label": document.title }),
            Prec.highest(keymap.of([
                ...workspaceKeys,
                { key: "Mod-Shift-f", run(editor) {
                    const {from, to} = editor.state.selection.main;
                    const token = to - from <= 256 ? editor.state.sliceDoc(from, to) : "";
                    send("findInScripts", { token: /[\r\n]/.test(token) ? "" : token });
                    return true;
                }},
                { key: "Shift-F12", run: editor => symbolAction(editor, editor.state.selection.main.from) },
                { key: "F2", run: editor => symbolAction(editor, editor.state.selection.main.from, true) },
                { key: "Mod-Enter", run: editor => navigate(editor, editor.state.selection.main.from, true) }
            ])),
            EditorView.domEventHandlers({
                contextmenu(event, editor) {
                    if (!message.semantic || !editor.state.selection.main.empty || !HTMLElement.prototype.showPopover) return false;
                    const position = editor.posAtCoords({ x: event.clientX, y: event.clientY }, false);
                    if (position === null || !symbolAt(editor, position)) return false;
                    event.preventDefault();
                    const menu = document.createElement("div");
                    menu.className = light ? "symbol-menu light" : "symbol-menu";
                    menu.popover = "auto";
                    const command = (name, shortcut, rename) => {
                        const button = document.createElement("button");
                        const keys = document.createElement("kbd");
                        keys.textContent = shortcut;
                        button.append(name, keys);
                        button.onclick = () => {
                            menu.hidePopover();
                            if (session?.view === editor) symbolAction(editor, position, rename);
                        };
                        menu.append(button);
                    };
                    command(french ? "Rechercher les références" : "Find references", french ? "Maj+F12" : "Shift+F12", false);
                    if (message.canRename) command(french ? "Renommer" : "Rename", "F2", true);
                    menu.ontoggle = () => { if (!menu.matches(":popover-open")) menu.remove(); };
                    editor.dom.append(menu);
                    menu.showPopover();
                    menu.style.left = Math.max(0, Math.min(event.clientX, innerWidth - menu.offsetWidth)) + "px";
                    menu.style.top = Math.max(0, Math.min(event.clientY, innerHeight - menu.offsetHeight)) + "px";
                    return true;
                },
                click(event, editor) {
                    if (event.button !== 0 || !editor.state.selection.main.empty) return false;
                    const position = editor.posAtCoords({ x: event.clientX, y: event.clientY });
                    if (position === null) return false;
                    if (!event.ctrlKey && message.methodRanges && event.target.closest(".cm-line")) {
                        const line = editor.state.doc.lineAt(position).number;
                        const member = sourceMemberAtLine(message.methodRanges, line);
                        if (member !== undefined) {
                            send("member", { index: member });
                            return false;
                        }
                    }
                    return navigate(editor, position, event.ctrlKey) && event.ctrlKey;
                },
                mousemove(event, editor) {
                    editor.contentDOM.toggleAttribute("data-navigation", event.ctrlKey);
                    return false;
                },
                mouseleave(_, editor) {
                    editor.contentDOM.removeAttribute("data-navigation");
                    return false;
                }
            })
        ]
    });
    session = { id: message.id, view, preview: true };
    let visible = message.line;
    let scheduled = false;
    view.scrollDOM.addEventListener("scroll", () => {
        if (scheduled) return;
        scheduled = true;
        requestAnimationFrame(() => {
            scheduled = false;
            if (session?.view !== view) return;
            const top = Math.max(0, view.scrollDOM.scrollTop - view.documentPadding.top);
            const line = view.state.doc.lineAt(view.lineBlockAtHeight(top).from).number;
            if (line === visible) return;
            visible = line;
            send("scroll", { line });
        });
    }, { passive: true });
    jump(view, message.line);
}

function replaceSession(message) {
    session?.view.destroy();
    const french = message.locale === "fr";
    const instructions = Boolean(message.instructions);
    const classes = message.newClass ? { ...message.classes, [message.qualified]: [] } : message.classes;
    const catalog = instructions ? null : makeCatalog(classes, platformSymbols,
        message.platform ? JSON.parse(message.platform) : undefined);
    const completion = instructions ? suggestPcode(message.opcodes, french) : suggest(catalog, message.qualified);
    document.documentElement.lang = french ? "fr" : "en";
    document.title = instructions ? (french ? "Éditeur de P-code" : "P-code editor") :
        french ? "Éditeur ActionScript 3" : "ActionScript 3 editor";
    parent.setAttribute("aria-label", document.title);
    const state = EditorState.create({
        doc: message.source,
        extensions: [
            appearance.of(editorAppearance()), basicSetup, locking.of([]), instructions ? pcodeLanguage : language(catalog),
            autocompletion({ override: [completion], maxRenderedOptions: 10, interactionDelay: 0 }),
            lintGutter(),
            EditorState.phrases.of(french ? frenchPhrases : {}),
            EditorView.contentAttributes.of({ "aria-label": document.title, spellcheck: "false" }),
            Prec.highest(keymap.of([
                { ...indentWithTab, run(view) {
                    if (completionStatus(view.state) !== "active") return indentWithTab.run(view);
                    acceptCompletion(view);
                    return true;
                } },
                { key: "Mod-s", run: save },
                { key: "Escape", run: view => {
                    if (completionStatus(view.state)) return false;
                    send("cancel");
                    return true;
                } }
            ])),
            EditorView.updateListener.of(update => {
                if (!update.docChanged) return;
                if (session.failed) {
                    session.failed = false;
                    send("editedAfterError");
                }
                const dirty = session.newClass || !update.state.doc.eq(session.original);
                if (dirty !== session.dirty) {
                    session.dirty = dirty;
                    send("changed", { dirty });
                }
            })
        ]
    });
    const view = new EditorView({ state, parent });
    const original = message.original === undefined ? state.doc : state.toText(message.original);
    session = { id: message.id, view, original, newClass: message.newClass, dirty: message.dirty, locked: false, failed: false };
    jump(view, message.line);
    view.focus();
}

function setState(message) {
    const { view } = session;
    session.locked = message.locked;
    session.failed = Boolean(message.error);
    view.dispatch({ effects: locking.reconfigure(message.locked ? [EditorState.readOnly.of(true), EditorView.editable.of(false)] : []) });
    const diagnostics = [];
    const location = /(?:\bline|\bligne|\bln)\s*[:=]?\s*(\d+)(?:\s*[,;:]?\s*(?:column|colonne|col)\s*[:=]?\s*(\d+))?/i.exec(message.error);
    if (location && +location[1] >= 1 && +location[1] <= view.state.doc.lines) {
        const line = view.state.doc.line(+location[1]);
        const from = location[2] ? Math.min(line.to, line.from + Math.max(0, +location[2] - 1)) : line.from;
        diagnostics.push({ from, to: location[2] ? Math.min(line.to, from + 1) : line.to, severity: "error", message: message.error });
        view.dispatch({ selection: { anchor: from }, scrollIntoView: true });
    }
    view.dispatch(setDiagnostics(view.state, diagnostics));
    if (!message.locked) view.focus();
}

bridge.addEventListener("message", ({ data }) => {
    if (data.action === "theme") {
        light = data.value === "light";
        document.documentElement.dataset.theme = data.value;
        session?.view.dispatch({ effects: appearance.reconfigure(editorAppearance()) });
    } else if (data.action === "open") {
        replaceSession(data);
    } else if (data.action === "preview") {
        openPreview(data);
    } else if (session && session.id === data.id) {
        if (data.action === "save") save();
        if (data.action === "state") setState(data);
        if (data.action === "goto" && session.preview) jump(session.view, data.line);
        if (data.action === "close") {
            session.view.destroy();
            session = undefined;
        }
    }
});
bridge.postMessage({ action: "ready" });
