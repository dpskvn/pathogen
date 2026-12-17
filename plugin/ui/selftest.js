// SPDX-License-Identifier: MIT
/* Bridge self-test, loaded only with ?selftest=1 (the plugin sets it when the
   PATHOGEN_UI_SELFTEST environment variable is set). Logs through the host. */
(async function () {
  const log = window.Juce ? window.Juce.getNativeFunction("log") : (m => Promise.resolve(console.log("[selftest] " + m)));
  const wait = ms => new Promise(r => setTimeout(r, ms));
  const b = window.bridge;
  await b.ready;
  await wait(800);
  const count = document.querySelectorAll("[data-key]").length;
  await log(`ready: bridge=${b.kind} controls=${count} preset=${b.get("preset")} cutoff=${b.get("cutoff")} route=${b.get("filter_route")}`);

  b.set("cutoff", 33);
  b.set("filter_route", 2);
  await wait(500);
  await log(`after UI set cutoff=33 route=2 (Par): ui sees cutoff=${b.get("cutoff")} route=${b.get("filter_route")}`);

  const before = JSON.stringify(b.values);
  let changed = 0;
  b.onChange((k, v, origin) => { if (origin !== "ui") changed++; });
  const reported = await b.trigger("mutate");
  await wait(800);
  await log(`after Mutate: ${changed} values pushed to the UI, ${reported ? reported.length : "no"} keys reported, patch ${JSON.stringify(b.values) === before ? "UNCHANGED" : "changed"}`);

  changed = 0;
  b.set("preset", 6);
  await wait(800);
  await log(`after preset 6: ${changed} values pushed, ui preset=${b.get("preset")} osc2_fm=${b.get("osc2_fm")} (Glass Bell has 30)`);
  // Through the page's own edit path (what a click does), so the page redraws.
  window.PathogenUI.setValue("infect_target", 2);
  window.PathogenUI.setValue("infect", 90);
  await wait(500);
  const rings = document.querySelectorAll(".ctl.infected").length;
  await log(`after Infect 90 toward strain 2: infect=${b.get("infect")} strain=${b.get("infect_target")}, ${rings} heard markers drawn`);
  b.set("infect", 0);

  // User presets (a throwaway file, deleted at the end) and the captured strain.
  if (b.presets) {
    const T = "Pathogen Selftest";
    b.set("cutoff", 77);
    await wait(300);
    const saved = await b.presets.save(T, true);
    const listed = (await b.presets.list()).names.includes(T);
    b.set("preset", 3);
    await wait(600);
    const factoryCutoff = b.get("cutoff");
    const loaded = await b.presets.load(T);
    await wait(600);
    await log(`user preset: save ${JSON.stringify(saved)}, listed ${listed}, load ${loaded}, cutoff ${b.get("cutoff")} (saved 77, factory 3 has ${factoryCutoff}), current "${b.userPreset}", header "${document.querySelector("#p-name .pn").textContent}"`);
    const again = await b.presets.save(T, false);
    await log(`save again without replace: ${JSON.stringify(again)}`);
    b.set("preset", 6);
    await wait(600);
    const strain = await b.presets.asStrain(T);
    window.PathogenUI.setValue("infect", 127);
    await wait(500);
    await log(`strain from preset: name "${strain && strain.name}", cutoff in strain ${strain && strain.values.cutoff}, source ${b.get("strain_source")}, ${document.querySelectorAll(".ctl.infected").length} heard markers, strain shows "${document.querySelector(".strain .sv").textContent}"`);
    b.set("preset", 2);
    await wait(600);
    await log(`after factory preset 2: source ${b.get("strain_source")} (stays 1), strain "${b.captured && b.captured.name}"`);
    await b.trigger("capture");
    await wait(300);
    await log(`capture: strain "${b.captured && b.captured.name}", cutoff ${b.captured && b.captured.values.cutoff} (sound has ${b.get("cutoff")})`);
    b.set("infect", 0);
    b.set("strain_source", 0);
    // Interchange with the Move: a fixture in Schwung's format, if one was put in the folder.
    if ((await b.presets.list()).names.includes("Pathogen Move Fixture")) {
      const ok = await b.presets.load("Pathogen Move Fixture");
      await wait(600);
      await log(`move fixture: load ${ok}, cutoff ${b.get("cutoff")} osc2_semi ${b.get("osc2_semi")} source ${b.get("strain_source")}, strain cutoff ${b.captured && b.captured.values.cutoff}`);
      await b.presets.save("Pathogen Selftest Export", true);
    }
    const removed = await b.presets.remove(T);
    await log(`delete: ${removed}, still listed ${(await b.presets.list()).names.includes(T)}`);
  }

  // Live scope: frames arrive while silent; with a note held, a waveform and one voice.
  if (window.Juce) {
    let frames = 0, last = null;
    b.onScope(f => { frames++; last = f; });
    b.set("volume", 12);                       // about -45 dB: barely audible
    await wait(400);
    const silentFrames = frames;
    await window.Juce.getNativeFunction("testNote")(true);
    const tNote = performance.now();
    await wait(700);
    const peak = last ? Math.max(...last.w.map(Math.abs)) : 0;
    const drawn = document.querySelector(".scope .vc b").textContent;
    let rafs = 0; const t0 = performance.now();
    await new Promise(r => { const f = () => { rafs++; performance.now() - t0 < 500 ? requestAnimationFrame(f) : r(); }; requestAnimationFrame(f); setTimeout(r, 600); });
    await log(`animation frames in 0.5 s: ${rafs}, document ${document.visibilityState}`);
    await log(`scope while note held: ${((frames - silentFrames) / ((performance.now() - tNote) / 1000)).toFixed(0)} frames/s, ${last ? last.w.length : 0} points, peak ${peak.toFixed(4)}, voices ${last ? last.v + "/" + last.max : "?"}, page shows "${drawn}"`);
    await window.Juce.getNativeFunction("testNote")(false);
    await wait(2500);
    await log(`scope after release: voices ${last ? last.v : "?"}, page shows "${document.querySelector(".scope .vc b").textContent}"`);
  }
  await log("selftest done");
})();
