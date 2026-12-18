#pragma once

#include <algorithm>
#include <string_view>

namespace flash::web
{
inline bool flash_event_type(std::string_view spelling)
{
    constexpr std::string_view package = "flash.events.";
    if (spelling.starts_with(package))
        spelling.remove_prefix(package.size());
    constexpr std::string_view events[]{
#define FLASH_EVENT(name, layout) #name,
#include "WebEvents.inc"
#undef FLASH_EVENT
    };
    return std::ranges::binary_search(events, spelling);
}

inline constexpr std::string_view event_runtime = "const eventLayouts = {\n"
#define FLASH_EVENT(name, layout) "\"" #name "\":" layout ",\n"
#include "WebEvents.inc"
#undef FLASH_EVENT
    "};\n" R"JS(
export const flashEventNames = Object.keys(eventLayouts);
export const eventParent = name => eventLayouts[name]?.parent ?? "Event";

const aliases = {id: "errorID", errorCode: "errorID", errorDetail: "text", detail: "text",
    hAccuracy: "horizontalAccuracy", vAccuracy: "verticalAccuracy"};
const availableFields = new Set(["eventPhase", "target", "currentTarget", "stageX", "stageY", "tapStageX", "tapStageY",
    "movementX", "movementY", "isRelatedObjectInaccessible", "isMouseTargetInaccessible", "responseHeaders", "responseURL"]);
const baseFields = ["type", "bubbles", "cancelable", "eventPhase"];
const primitive = {
    String: value => value == null ? null : String(value), Boolean: Boolean, Number: Number,
    int: value => value | 0, uint: value => value >>> 0,
};
const defaults = {String: null, Boolean: false, Number: 0, int: 0, uint: 0};
const special = {NaN, Infinity, "-Infinity": -Infinity, undefined};
const convert = (type, value) => Object.hasOwn(primitive, type) ? primitive[type](value) : value ?? null;
const initial = parameter => parameter.length < 3 ? (defaults[parameter[1]] ?? null) :
    parameter[2]?.special ? special[parameter[2].special] : parameter[2];

export function formatEvent(className, ...fields) {
    return "[" + className + fields.map(key => {
        const value = this[key];
        return " " + key + "=" + (typeof value === "string" ? JSON.stringify(value) : String(value));
    }).join("") + "]";
}

function slotFor(fields, parameter) {
    if (Object.hasOwn(fields, parameter)) return parameter;
    const name = parameter.replace(/^(?:init_|in|the)/, "").replace(/(?:Value|Val|_in)$/, "");
    const lowered = name.toLowerCase();
    return Object.keys(fields).find(field => field.toLowerCase() === lowered) ??
        (Object.hasOwn(fields, aliases[name]) ? aliases[name] : null);
}

function classLayout(name) {
    const ancestors = [];
    let cloneType = name;
    while (eventLayouts[cloneType] && !eventLayouts[cloneType].clone)
        cloneType = eventLayouts[cloneType].parent;
    for (let layout = eventLayouts[name]; layout; layout = eventLayouts[layout.parent])
        ancestors.unshift(layout);
    const fields = Object.assign(Object.create(null), ...ancestors.map(layout => layout.fields));
    const bindings = eventLayouts[name].params.map(param => slotFor(fields, param[0]));
    const shared = Object.create(null);
    if (Object.hasOwn(fields, "data") && fields.data[0] === "String" && Object.hasOwn(fields, "text"))
        shared.data = "text";
    if (Object.hasOwn(fields, "fullScreen") && Object.hasOwn(fields, "activating")) shared.activating = "fullScreen";
    const declared = Object.keys(fields).filter(key => availableFields.has(key) || bindings.includes(key) ||
        Object.hasOwn(shared, key) || Object.values(shared).includes(key) ||
        (key === "errorID" || key === "text") && Object.hasOwn(fields, "error"));
    return {fields, bindings, shared, declared, params: eventLayouts[name].params,
        cloneType: Object.hasOwn(eventLayouts, cloneType) ? cloneType : "Event",
        update: ancestors.some(layout => layout.update)};
}

export function flashEventObjects({associate, current, viewOf, toStage, update}) {
    const states = new WeakMap(), prototypes = new Map(), layouts = new Map();
    const coordinates = {"stageX": ["localX", "localY", "x"], "stageY": ["localX", "localY", "y"],
        "tapStageX": ["tapLocalX", "tapLocalY", "x"], "tapStageY": ["tapLocalX", "tapLocalY", "y"]};

    function targetOf(view, state) {
        const event = current(view);
        return viewOf(event?.target) ?? state.target;
    }

    function property(view, key, type) {
        const state = states.get(view), event = current(view);
        if (key === "target") return targetOf(view, state);
        if (key === "currentTarget") return viewOf(event?.currentTarget);
        if (key === "eventPhase") return event?.eventPhase || 2;
        if (Object.hasOwn(coordinates, key)) {
            const [x, y, axis] = coordinates[key];
            const point = state.positions?.[x];
            return point ? point[axis] : view[axis === "x" ? x : y];
        }
        const field = state.layout.shared[key] ?? key;
        if (Object.hasOwn(state.values, field)) return state.values[field];
        if (key === "errorID") return Number(state.values.error?.errorID) | 0;
        if (key === "text" && state.values.error) return String(state.values.error.message ?? state.values.error);
        return defaults[type] ?? null;
    }

    function updatePositions(view, state) {
        if (state.target == null || !state.positions) return;
        if (Object.hasOwn(state.positions, "localX")) state.positions.localX = toStage(state.target, view.localX, view.localY);
        if (Object.hasOwn(state.positions, "tapLocalX")) state.positions.tapLocalX = toStage(state.target, view.tapLocalX, view.tapLocalY);
    }

    const methods = {
        formatToString: formatEvent,
        toString() {
            const {kind, layout} = states.get(this);
            const fields = [...new Set(baseFields.concat(layout.bindings.slice(3).filter(Boolean)))];
            return formatEvent.call(this, kind, ...fields);
        },
        clone() {
            const {layout, values} = states.get(this), kind = layout.cloneType;
            return create(kind, layoutOf(kind), {...values});
        },
        preventDefault() { current(this)?.preventDefault(); },
        isDefaultPrevented() { return current(this)?.defaultPrevented ?? false; },
        stopPropagation() { current(this)?.stopPropagation(); },
        stopImmediatePropagation() { current(this)?.stopImmediatePropagation(); },
    };

    function prototypeOf(kind, layout) {
        if (prototypes.has(kind)) return prototypes.get(kind);
        const prototype = Object.create(methods);
        for (const key of layout.declared) {
            const [type, writable] = layout.fields[key];
            Object.defineProperty(prototype, key, {enumerable: true, get() { return property(this, key, type); },
                set: writable ? function (value) {
                    const state = states.get(this);
                    state.values[state.layout.shared[key] ?? key] = convert(type, value);
                    if (state.positions && ["localX", "localY", "tapLocalX", "tapLocalY"].includes(key))
                        updatePositions(this, state);
                } : undefined});
        }
        if (layout.update) Object.defineProperty(prototype, "updateAfterEvent", {value: update});
        prototypes.set(kind, prototype);
        return prototype;
    }

    function create(kind, layout, values, event = null) {
        const view = Object.create(prototypeOf(kind, layout));
        let positions;
        if (layout.declared.includes("stageX")) positions = {localX: null};
        if (layout.declared.includes("tapStageX")) (positions ??= {}).tapLocalX = null;
        states.set(view, {kind, values, layout, target: null, positions});
        associate(view, kind, event);
        return view;
    }

    function layoutOf(kind) {
        let layout = layouts.get(kind);
        if (!layout) { layout = classLayout(kind); layouts.set(kind, layout); }
        return layout;
    }

    function make(kind, args, data = undefined, event = null) {
        if (!Object.hasOwn(eventLayouts, kind)) kind = "Event";
        const layout = layoutOf(kind);
        const values = Object.create(null);
        layout.bindings.forEach((key, index) => {
            if (key) values[layout.shared[key] ?? key] = convert(layout.params[index][1],
                index < args.length ? args[index] : initial(layout.params[index]));
        });
        if (data) for (const key of layout.declared)
            if (Object.hasOwn(data, key)) values[layout.shared[key] ?? key] = convert(layout.fields[key][0], data[key]);
        return create(kind, layout, values, event);
    }

    return {
        construct: (kind, args) => make(kind, args),
        fromDOM: (kind, type, data, event) => make(kind, [type, event.bubbles, event.cancelable], data, event),
        recordTarget(view, target) {
            const state = states.get(view);
            if (state && target != null && state.target == null) {
                state.target = target;
                updatePositions(view, state);
            }
        },
    };
}
)JS";
}
