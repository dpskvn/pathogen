// SPDX-License-Identifier: MIT
// Prints manual/manual.html to a PDF with headless Chrome.
// Usage: node manual/build-pdf.mjs <out.pdf> [version]   (CHROME=<path> to pick the browser)
// Two passes: the first finds the page each contents entry links to, the second prints with those numbers.
import { spawn } from "node:child_process";
import { readFileSync, writeFileSync, rmSync } from "node:fs";
import { dirname, join, resolve } from "node:path";
import { fileURLToPath, pathToFileURL } from "node:url";
import { tmpdir } from "node:os";
import { inflateSync } from "node:zlib";

const here = dirname(fileURLToPath(import.meta.url));
const outPath = resolve(process.argv[2] || "Pathogen-Manual.pdf");
const version = process.argv[3] || readFileSync(join(here, "../VERSION"), "utf8").trim();
const chromeBin = process.env.CHROME || "/Applications/Google Chrome.app/Contents/MacOS/Google Chrome";
const profile = join(tmpdir(), "pathogen-manual-pdf-" + process.pid);
const port = 9800 + Math.floor(Math.random() * 400);
const chrome = spawn(chromeBin, ["--headless=new", `--remote-debugging-port=${port}`, `--user-data-dir=${profile}`,
    "--allow-file-access-from-files", "about:blank"], { stdio: "ignore" });
const sleep = ms => new Promise(r => setTimeout(r, ms));

let targets;
for (let i = 0; i < 150 && !targets?.length; i++) {
    try { targets = await (await fetch(`http://127.0.0.1:${port}/json`)).json(); } catch { await sleep(100); }
}
if (!targets?.length) throw new Error("Chrome did not start: " + chromeBin);
const ws = new WebSocket(targets.find(t => t.type === "page").webSocketDebuggerUrl);
await new Promise(r => ws.addEventListener("open", r));
let nextId = 0;
const pending = new Map();
const logs = [];
ws.addEventListener("message", e => {
    const m = JSON.parse(e.data);
    if (m.id && pending.has(m.id)) { pending.get(m.id)(m); pending.delete(m.id); }
    if (m.method === "Runtime.consoleAPICalled") logs.push(m.params.type + ": " + m.params.args.map(a => a.value).join(" "));
    if (m.method === "Runtime.exceptionThrown") logs.push("exception: " + m.params.exceptionDetails.exception?.description);
});
const send = (method, params = {}) => new Promise((ok, fail) => {
    const id = ++nextId;
    pending.set(id, m => (m.error ? fail(new Error(method + ": " + m.error.message)) : ok(m.result)));
    ws.send(JSON.stringify({ id, method, params }));
});
const ev = async expr => (await send("Runtime.evaluate", { expression: expr, awaitPromise: true, returnByValue: true })).result?.value;

await send("Runtime.enable");
await send("Page.enable");
await send("Page.navigate", { url: pathToFileURL(join(here, "manual.html")).href });
for (let i = 0; i < 100 && (await ev(`document.documentElement.dataset.ready`)) !== "1"; i++) await sleep(100);
// The version goes into the text and the title; the footer gets it as a CSS string.
await ev(`(()=>{const V=${JSON.stringify(version)};
    const w=document.createTreeWalker(document.body,NodeFilter.SHOW_TEXT);
    for(let n;(n=w.nextNode());) if(n.nodeValue.includes("{{VERSION}}")) n.nodeValue=n.nodeValue.replaceAll("{{VERSION}}",V);
    document.title=document.title.replaceAll("{{VERSION}}",V);
    const s=document.createElement("style");
    s.textContent='@page{@bottom-left{content:"Pathogen '+V+' · Owner’s manual"}} @page cover{@bottom-left{content:none}} @page back{@bottom-left{content:none}}';
    document.head.appendChild(s);})()`);
await ev(`document.fonts.ready.then(()=>Promise.all([...document.images].map(i=>i.decode().catch(()=>{}))))`);
await sleep(300);

async function print() {
    const r = await send("Page.printToPDF", {
        printBackground: true, preferCSSPageSize: true, generateTaggedPDF: true, generateDocumentOutline: true,
        marginTop: 0, marginBottom: 0, marginLeft: 0, marginRight: 0,
    });
    return Buffer.from(r.data, "base64");
}

// Finds, for every internal link to #name, the 1-based page it points to. Chrome writes each
// destination as /Dests << /name [page-ref /XYZ ...] >> (possibly inside a compressed stream).
function linkPages(pdf) {
    const objects = new Map();
    const text = pdf.toString("latin1");
    const re = /(\d+) 0 obj\s*([\s\S]*?)endobj/g;
    for (let m; (m = re.exec(text));) {
        let body = m[2];
        const s = body.indexOf("stream");
        if (s >= 0 && /\/FlateDecode/.test(body.slice(0, s))) {
            let start = s + 6;
            if (text[start] === "\r") start++;
            if (text[start] === "\n") start++;
            const end = text.indexOf("endstream", start);
            try { body = body.slice(0, s) + inflateSync(Buffer.from(text.slice(start, end), "latin1")).toString("latin1"); } catch {}
        }
        objects.set(+m[1], body);
    }
    // Page order: walk the page tree from the catalog's /Pages.
    const catalog = [...objects.values()].find(b => /\/Type\s*\/Catalog/.test(b));
    const pages = [];
    const walk = id => {
        const b = objects.get(id) || "";
        if (/\/Type\s*\/Pages/.test(b)) {
            const kids = /\/Kids\s*\[([^\]]*)\]/.exec(b)[1];
            for (const k of kids.matchAll(/(\d+) 0 R/g)) walk(+k[1]);
        } else pages.push(id);
    };
    walk(+/\/Pages\s+(\d+) 0 R/.exec(catalog)[1]);
    const found = {};
    for (const b of objects.values())
        for (const d of b.matchAll(/\/([A-Za-z][\w-]*)\s*\[\s*(\d+) 0 R\s*\/XYZ/g)) {
            const page = pages.indexOf(+d[2]);
            if (page >= 0) found[d[1]] = page + 1;
        }
    return { found, count: pages.length };
}

let pdf = await print();
const { found, count } = linkPages(pdf);
const wanted = await ev(`[...document.querySelectorAll("[data-page]")].map(e=>e.dataset.page)`);
const lost = wanted.filter(k => !found[k]);
if (lost.length) throw new Error("no page found for: " + lost.join(", "));
await ev(`(()=>{const f=${JSON.stringify(found)}; document.querySelectorAll("[data-page]").forEach(e=>{e.textContent=f[e.dataset.page];});})()`);
pdf = await print();
const again = linkPages(pdf).found;
const moved = wanted.filter(k => again[k] !== found[k]);
if (moved.length) throw new Error("pages moved in the second pass: " + moved.join(", "));
writeFileSync(outPath, pdf);
const errors = logs.filter(l => !l.startsWith("log"));
ws.close();
chrome.kill();
await sleep(200);
rmSync(profile, { recursive: true, force: true });
if (errors.length) { console.error(errors.join("\n")); process.exit(1); }
console.log(`${outPath}: ${count} pages, ${(pdf.length / 1048576).toFixed(1)} MB (version ${version})`);
