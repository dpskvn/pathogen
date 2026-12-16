#!/usr/bin/env node
// SPDX-License-Identifier: MIT
// Runs Schwung's own module checks against Pathogen, using a Schwung checkout:
//
//   node tools/schwung_checks.mjs <schwung dir> <move-harness out dir>
//
// 1. Help text: Schwung's tests/host/test_help_content_width.sh, pointed at
//    move/help.json. Every line must fit the 128 px screen (measured with the
//    font's real glyph widths) and use only characters the font can draw, and the
//    file needs top-level "children" or the loader drops it.
// 2. Knob pages: Schwung's validateContract (src/shared/param_pages) on the
//    chain_params and ui_hierarchy the module reports. Errors and warnings fail;
//    notes are listed.
//
// CI pins the Schwung commit (.github/workflows/build.yml). If Schwung reworks
// these files, this script stops with an error instead of passing silently.
import { execFileSync } from "node:child_process";
import fs from "node:fs";
import os from "node:os";
import path from "node:path";
import { fileURLToPath, pathToFileURL } from "node:url";

const [schwungArg, harnessArg] = process.argv.slice(2);
if (!schwungArg || !harnessArg) {
    console.error("usage: node tools/schwung_checks.mjs <schwung dir> <move-harness out dir>");
    process.exit(2);
}
const ROOT = path.dirname(path.dirname(fileURLToPath(import.meta.url)));
const SCHWUNG = path.resolve(schwungArg);
const OUT = path.resolve(harnessArg);
let failed = false;

// ---- 1. help.json, measured by Schwung's help-width test ----
{
    const testPath = path.join(SCHWUNG, "tests/host/test_help_content_width.sh");
    const sh = fs.readFileSync(testPath, "utf8");
    const m = sh.match(/node - <<'NODE'\n([\s\S]*?)\nNODE/);
    if (!m) throw new Error(`${testPath}: no embedded node script found; update tools/schwung_checks.mjs`);
    let js = m[1];
    // The host test reads the host's help ("sections"); a module's help.json has
    // top-level "children". Everything else (font, measuring) is used unchanged.
    const patches = [
        ['const HELP = "src/shared/help_content.json";', `const HELP = ${JSON.stringify(path.join(ROOT, "move/help.json"))};`],
        ['check(Array.isArray(help.sections) && help.sections.length > 0, HELP + " has no sections");',
         'check(Array.isArray(help.children) && help.children.length > 0, HELP + " has no top-level children (Schwung would ignore the file)");'],
        ['for (const section of help.sections) walk(section, "");', 'for (const section of help.children) walk(section, "");'],
        ['check(lineCount > 100, "only " + lineCount + " help lines found -- did the file shrink?");', ""],
    ];
    for (const [from, to] of patches) {
        if (js.split(from).length !== 2)
            throw new Error(`${testPath} changed (cannot find: ${from}); update tools/schwung_checks.mjs`);
        js = js.replace(from, to);
    }
    const tmp = path.join(fs.mkdtempSync(path.join(os.tmpdir(), "pathogen-help-")), "help_width.cjs");
    fs.writeFileSync(tmp, js);
    try {
        const out = execFileSync(process.execPath, [tmp], { cwd: SCHWUNG, encoding: "utf8", stdio: ["ignore", "pipe", "pipe"] });
        process.stdout.write("help.json: " + out);
    } catch (e) {
        process.stdout.write(e.stdout || "");
        process.stderr.write(e.stderr || String(e));
        console.error("help.json: FAILED Schwung's help-width test");
        failed = true;
    }
}

// ---- 2. knob pages, judged by Schwung's validator ----
{
    const modUrl = pathToFileURL(path.join(SCHWUNG, "src/shared/param_pages/validate_contract.mjs")).href;
    const { validateContract } = await import(modUrl);
    if (typeof validateContract !== "function")
        throw new Error("validate_contract.mjs no longer exports validateContract; update tools/schwung_checks.mjs");
    const read = (name) => JSON.parse(fs.readFileSync(path.join(OUT, name), "utf8"));
    const moduleJson = JSON.parse(fs.readFileSync(path.join(ROOT, "move/module.json"), "utf8"));
    const { findings } = validateContract({
        id: moduleJson.id,
        hierarchy: read("ui_hierarchy.json"),
        chainParams: read("chain_params.json"),
        capabilities: moduleJson.capabilities,
    });
    const bad = findings.filter((f) => f.level === "error" || f.level === "warn");
    const notes = findings.filter((f) => f.level !== "error" && f.level !== "warn");
    for (const f of bad) console.error(`knob pages: ${f.level.toUpperCase()} ${f.rule}: ${f.message}`);
    const byRule = {};
    for (const f of notes) byRule[f.rule] = (byRule[f.rule] || 0) + 1;
    const summary = Object.entries(byRule).map(([r, n]) => `${r} x${n}`).join(", ");
    console.log(`knob pages: ${bad.length} errors/warnings, ${notes.length} notes${summary ? ` (${summary})` : ""}`);
    if (bad.length) failed = true;
}

if (failed) process.exit(1);
console.log("Schwung checks passed");
