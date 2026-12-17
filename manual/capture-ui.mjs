// SPDX-License-Identifier: MIT
// Captures the pictures for the manual from plugin/ui (with its mock bridge) in headless Chrome.
// Usage: node manual/capture-ui.mjs [chrome binary]   -> manual/img/*.png
import { spawn } from "node:child_process";
import { mkdirSync, writeFileSync, rmSync } from "node:fs";
import { dirname, join, resolve } from "node:path";
import { fileURLToPath, pathToFileURL } from "node:url";
import { tmpdir } from "node:os";

const here = dirname(fileURLToPath(import.meta.url));
const ui = pathToFileURL(resolve(here, "../plugin/ui/index.html")).href;
const out = join(here, "img");
mkdirSync(out, { recursive: true });
const chromeBin = process.argv[2] || process.env.CHROME ||
    "/Applications/Google Chrome.app/Contents/MacOS/Google Chrome";
const profile = join(tmpdir(), "pathogen-manual-capture");
const port = 9300 + Math.floor(Math.random() * 500);
const chrome = spawn(chromeBin, ["--headless=new", `--remote-debugging-port=${port}`,
    `--user-data-dir=${profile}`, "--hide-scrollbars", "about:blank"], { stdio: "ignore" });
const sleep = ms => new Promise(r => setTimeout(r, ms));

let targets;
for (let i = 0; i < 100 && !targets?.length; i++) {
    try { targets = await (await fetch(`http://127.0.0.1:${port}/json`)).json(); } catch { await sleep(100); }
}
const ws = new WebSocket(targets.find(t => t.type === "page").webSocketDebuggerUrl);
await new Promise(r => ws.addEventListener("open", r));
let nextId = 0;
const pending = new Map();
ws.addEventListener("message", e => {
    const m = JSON.parse(e.data);
    if (m.id && pending.has(m.id)) { pending.get(m.id)(m); pending.delete(m.id); }
});
const send = (method, params = {}) => new Promise(r => {
    const id = ++nextId; pending.set(id, r); ws.send(JSON.stringify({ id, method, params }));
});
const ev = async expr => {
    const r = await send("Runtime.evaluate", { expression: expr, awaitPromise: true, returnByValue: true });
    if (r.result?.exceptionDetails) throw new Error(expr + ": " + r.result.exceptionDetails.text);
    return r.result?.result?.value;
};

async function open(width, height) {
    await send("Emulation.setDeviceMetricsOverride", { width, height, deviceScaleFactor: 2, mobile: false });
    await send("Page.navigate", { url: ui });
    await sleep(1500);
}
// Loads a factory preset by name, then applies extra values (key: value).
async function patch(preset, extra = {}) {
    await ev(`(()=>{const U=window.PathogenUI, n=bridge.byKey.preset.options;
        U.setValue("preset", n.indexOf(${JSON.stringify(preset)}));
        for (const [k,v] of Object.entries(${JSON.stringify(extra)}))
            U.setValue(k, typeof v === "string" ? bridge.byKey[k].options.indexOf(v) : v);})()`);
    await sleep(700);
}
async function shot(name, clip) {
    const params = { format: "png" };
    if (clip) params.clip = { ...clip, scale: 1 };
    const r = await send("Page.captureScreenshot", params);
    writeFileSync(join(out, name + ".png"), Buffer.from(r.result.data, "base64"));
    await ev(`document.querySelectorAll("section.sec, header.top").forEach(e => { e.style.visibility = ""; })`);
    console.log("wrote", name + ".png");
}
// The bounding box of one or more elements, with a margin.
async function box(selectors, pad = 10) {
    return ev(`(()=>{let x0=1e9,y0=1e9,x1=-1e9,y1=-1e9;
        for (const s of ${JSON.stringify(selectors)}) { const e=document.querySelector(s); if(!e) throw new Error("missing "+s);
            const r=e.getBoundingClientRect(); x0=Math.min(x0,r.left); y0=Math.min(y0,r.top); x1=Math.max(x1,r.right); y1=Math.max(y1,r.bottom); }
        return {x:Math.max(0,x0-${pad}), y:Math.max(0,y0-${pad}), width:x1-x0+${2 * pad}, height:y1-y0+${2 * pad}};})()`);
}
// The box around some panel sections, with every other section hidden (shot() shows them again).
async function sections(...ids) {
    await ev(`document.querySelectorAll("section.sec").forEach(e => {
        e.style.visibility = ${JSON.stringify(ids)}.some(id => e.classList.contains("s-" + id)) ? "" : "hidden"; })`);
    await ev(`document.querySelector("header.top").style.visibility = "hidden"`);
    return box(ids.map(id => ".s-" + id));
}

await open(1200, 720);
// The whole panel: one preset infected by another.
await patch("Neon Pluck", { infect_target: "Electric Spore", infect: 56 });
await shot("panel");
await shot("infection", await sections("infection"));
await shot("header", await box(["header"], 0));

await patch("Ring Fever");
await shot("oscillators", await sections("osc1", "osc2", "mixer"));
await patch("Split Persona");
await shot("filter1", await sections("filter1"));
await shot("filter2", await sections("filter2"));
await patch("Hollow Pluck");
await shot("envelopes", await sections("fenv", "aenv"));
await patch("Beat Wobble", { lfo2_sync: "Beat", lfo2_div: "1Bar" });
await shot("lfos", await sections("lfo1", "lfo2"));
await patch("Pressure Pad");
await shot("matrix", await sections("matrix"));
await patch("Contagion Arp");
await shot("arp-fx", await sections("arp", "fx"));
await patch("Swarm Lead");
await shot("global", await sections("global"));

// Menus: a few presets of your own, then the preset menu and the strain menu.
await patch("Init");
for (const [name, cutoff] of [["Fat Brass", 70], ["Night Bass", 40], ["My Lead", 100]]) {
    await ev(`bridge.set("cutoff", ${cutoff})`);
    await ev(`bridge.presets.save(${JSON.stringify(name)}, false)`);
}
await ev(`document.querySelector("#p-name").click()`); await sleep(400);
await shot("preset-menu", await box([".menu"], 0));
await ev(`document.dispatchEvent(new PointerEvent("pointerdown",{bubbles:true}))`); await sleep(200);
await ev(`document.querySelector(".strain .sel-b").click()`); await sleep(400);
await shot("strain-menu", await box([".menu"], 0));
await ev(`document.dispatchEvent(new PointerEvent("pointerdown",{bubbles:true}))`); await sleep(200);

// The stacked layout of the Move's remote UI, on a phone-sized screen.
await open(390, 844);
await patch("Neon Pluck");
await shot("remote-ui");

ws.close();
chrome.kill();
await sleep(300);
rmSync(profile, { recursive: true, force: true });
