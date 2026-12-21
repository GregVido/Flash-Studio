#pragma once

#include <string_view>

namespace flash::web
{
inline constexpr std::string_view context_menu_runtime = R"JS(// The menu lives outside the SVG so stage scale and filters do not affect its text or pointer targets.
export function openPopupMenu(actions, x, y, label, onClose, report) {
    const controller = new AbortController();
    const {signal} = controller;
    const previouslyFocused = document.activeElement;
    const host = document.createElement("div");
    const style = document.createElement("style");
    style.textContent = `
.fs-menu {
    position:fixed; z-index:2147483647; box-sizing:border-box; margin:0;
    width:max-content; min-width:min(212px,98vw); max-width:calc(100vw - 4px);
    max-height:calc(100vh - 4px); overflow:auto; padding:2px; outline:none;
    color:#111; background:#f2f2f2; border:1px solid #969696;
    box-shadow:2px 3px 6px #0004; font:12px/1.2 "Segoe UI",Tahoma,sans-serif;
    user-select:none; text-align:left; color-scheme:light;
}
.fs-menu [role=separator] {height:0; border-top:1px solid #d5d5d5; margin:3px 3px 3px 26px}
.fs-menu button {
    display:grid; grid-template-columns:24px minmax(0,1fr) 18px; align-items:center;
    border:1px solid transparent; border-radius:0; padding:0; width:100%;
    font:inherit; line-height:1.25; color:inherit; background:none; box-shadow:none;
    white-space:nowrap; text-align:left; min-height:23px; cursor:default; outline:none;
}
.fs-menu button span {overflow:hidden; text-overflow:ellipsis; padding:4px 14px 4px 7px; border-left:1px solid #dedede}
.fs-menu button::before,.fs-menu button::after {text-align:center; font:13px "Segoe UI Symbol",sans-serif; content:""}
.fs-menu button[aria-checked=true]::before {content:"✓"}
.fs-menu button[role=menuitemradio][aria-checked=true]::before {content:"●";font-size:9px}
.fs-menu button[aria-haspopup]::after {content:"▶";font-size:9px}
.fs-menu button:disabled {color:#767676}
.fs-menu button:focus,.fs-menu button[aria-expanded=true] {background:#d9ecff; border-color:#9fc6ec}
.fs-menu button:focus span,.fs-menu button[aria-expanded=true] span {border-color:transparent}
@media (pointer:coarse) {.fs-menu button {min-height:36px;font-size:14px}}
@media (forced-colors:active) {.fs-menu button:focus {outline:1px solid Highlight;outline-offset:-2px}}
`;
    host.append(style);
    // In fullscreen the browser only paints descendants of the fullscreen element.
    let parent = document.fullscreenElement ?? document.body;
    if (parent instanceof SVGElement) {
        const overlay=document.createElementNS("http://www.w3.org/2000/svg","foreignObject");
        overlay.setAttribute("pointer-events","none");
        const bounds=parent.viewBox.baseVal;
        for (const key of ["x","y","width","height"]) overlay.setAttribute(key,bounds[key]);
        parent.append(overlay);
        parent=overlay;
        host.style.pointerEvents="auto";
        signal.addEventListener("abort",()=>overlay.remove());
    }
    parent.append(host);
    // Popovers are in the top layer, including when a movie is fullscreen.
    if (host.showPopover) {
        host.popover="manual";
        host.style.cssText="inset:0 auto auto 0;padding:0;border:0;margin:0;overflow:visible;background:none;pointer-events:auto";
        host.showPopover();
    }
    let child, parentButton, hover;
    const collapse = () => {
        clearTimeout(hover);
        child?.remove();
        child=null;
        parentButton?.setAttribute("aria-expanded","false");
        parentButton=null;
    };
    const close = (restore=true) => {
        if (signal.aborted) return;
        collapse();
        controller.abort();
        host.remove();
        onClose();
        if (restore && previouslyFocused?.isConnected) previouslyFocused.focus({preventScroll:true});
    };
    function panel(rows, title, left, top, anchor=null) {
        const list=document.createElement("div");
        list.className="fs-menu";
        list.setAttribute("role","menu");
        list.setAttribute("aria-label",title);
        list.tabIndex=-1;
        const buttons=[];
        for (const item of rows) {
            if (item.separator && list.childElementCount) {
                const rule=document.createElement("div");
                rule.setAttribute("role","separator");
                list.append(rule);
            }
            const button=document.createElement("button"), caption=document.createElement("span");
            caption.textContent=item.caption;
            button.append(caption);
            button.type="button";
            button.tabIndex=-1;
            button.disabled=item.enabled===false;
            button.setAttribute("role",item.radio?"menuitemradio":item.checked!=null?"menuitemcheckbox":"menuitem");
            button.setAttribute("aria-label",item.caption);
            if(item.checked!=null) button.setAttribute("aria-checked",String(!!item.checked));
            if(item.submenu) {
                button.setAttribute("aria-haspopup","menu");
                button.setAttribute("aria-expanded","false");
            }
            function expand(focus) {
                if(parentButton!==button) {
                    collapse();
                    parentButton=button;
                    button.setAttribute("aria-expanded","true");
                    const rect=button.getBoundingClientRect();
                    child=panel(item.submenu,item.caption,rect.right-2,rect.top-3,rect);
                }
                if(focus) child.querySelector("button:not(:disabled)")?.focus();
            }
            button.addEventListener("pointerenter",()=>{
                if(button.disabled)return;
                button.focus({preventScroll:true});
                if(!anchor) {
                    clearTimeout(hover);
                    if (item.submenu) hover=setTimeout(()=>expand(false),160);
                    else if (child) hover=setTimeout(collapse,180);
                }
            });
            button.addEventListener("click",()=>{
                if(item.submenu){expand(true);return;}
                close();
                try {Promise.resolve(item.run()).catch(report);} catch(error){report(error);}
            });
            button.addEventListener("keydown",event=>{
                if(event.key==="ArrowRight" && item.submenu) {event.preventDefault();expand(true);}
            });
            if(!button.disabled) buttons.push(button);
            list.append(button);
        }
        host.append(list);
        if(anchor && left+list.offsetWidth>innerWidth)left=anchor.left-list.offsetWidth+2;
        list.style.left=Math.max(2,Math.min(innerWidth-list.offsetWidth-2,left))+"px";
        list.style.top=Math.max(2,Math.min(innerHeight-list.offsetHeight-2,top))+"px";
        list.addEventListener("keydown",e=>{
            e.stopPropagation();
            if(e.key==="Escape"||e.key==="Tab"||(anchor&&e.key==="ArrowLeft")) {
                e.preventDefault();
                if(anchor && e.key!=="Tab"){parentButton.focus();collapse();}
                else close();
                return;
            }
            if(!buttons.length||!["Home","End","ArrowUp","ArrowDown"].includes(e.key))return;
            e.preventDefault();
            if(!anchor)collapse();
            const n=buttons.length,i=buttons.indexOf(document.activeElement);
            buttons[e.key==="Home"?0:e.key==="End"?n-1:e.key==="ArrowUp"?(i<=0?n-1:i-1):(i+1)%n].focus();
        });
        return list;
    }
    panel(actions,label,x,y).focus({preventScroll:true});
    host.addEventListener("contextmenu",event=>event.preventDefault());
    document.addEventListener("pointerdown",e=>{if(!host.contains(e.target))close(false);},{capture:true,signal});
    document.addEventListener("fullscreenchange",()=>close(),{signal});
    window.addEventListener("resize",()=>close(),{signal});
    window.addEventListener("blur",()=>close(false),{signal});
    return close;
}
)JS";
}
