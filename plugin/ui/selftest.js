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
