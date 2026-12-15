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
  b.trigger("mutate");
  await wait(800);
  await log(`after Mutate: ${changed} values pushed to the UI, patch ${JSON.stringify(b.values) === before ? "UNCHANGED" : "changed"}`);

  changed = 0;
  b.set("preset", 6);
  await wait(800);
  await log(`after preset 6: ${changed} values pushed, ui preset=${b.get("preset")} osc2_fm=${b.get("osc2_fm")} (Glass Bell has 30)`);
  b.set("infect_target", 2);
  b.set("infect", 90);
  await wait(500);
  const rings = document.querySelectorAll(".ctl.infected").length;
  await log(`after Infect 90 toward strain 2: infect=${b.get("infect")} strain=${b.get("infect_target")}, ${rings} heard markers drawn`);
  b.set("infect", 0);
  await log("selftest done");
})();
