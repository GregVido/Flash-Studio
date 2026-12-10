export { basicSetup, EditorView } from "codemirror";
export { EditorState, Compartment, Transaction, Prec } from "@codemirror/state";
export { keymap } from "@codemirror/view";
export { indentWithTab } from "@codemirror/commands";
export { StreamLanguage, HighlightStyle, syntaxHighlighting, indentService, indentUnit } from "@codemirror/language";
export { autocompletion, acceptCompletion, completionStatus, pickedCompletion } from "@codemirror/autocomplete";
export { lintGutter, setDiagnostics } from "@codemirror/lint";
export { tags } from "@lezer/highlight";
