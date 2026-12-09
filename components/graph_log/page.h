#pragma once

namespace esphome::graph_log {

// Main page: the built-in ESPHome page cannot take extra links or styles, so this loads it into
// this document (no frame, one scroll area) and then adds the link bar and the phone layout.
static const char HOME[] = R"HTML(<!DOCTYPE html>
<html lang="en">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<meta name="color-scheme" content="light dark">
<title>Zehnder ComfoAir Q</title>
</head>
<body>
<script>
"use strict";
(() => {
  const head = '<meta name="viewport" content="width=device-width, initial-scale=1">' +
    '<meta name="color-scheme" content="light dark">';
  const phone = (rules) => "@media (max-width: 600px) {" + rules + "}";
  const appCss = phone(
    "h1 { font-size: 1.4rem; }" +
    "header iconify-icon { font-size: 1.8rem; }");
  // The page's own rules are adopted sheets, which win ties: hence "div.entity-row"
  const tableCss = phone(
    "div.entity-row > :first-child { flex-basis: 32px; }" +
    "div.entity-row > :nth-child(2) { flex: 1 1 60%; min-width: 0; margin-left: 4px; white-space: normal; }" +
    "div.entity-row > :nth-child(3) { flex: 1 1 40%; min-width: 0; margin-left: 0; flex-wrap: wrap; overflow-wrap: anywhere; }" +
    "div.climate-row > label { width: 100%; }" +
    "div esp-range-slider { min-width: 120px; overflow-wrap: normal; }" +
    "select, input { max-width: 100%; }");

  function addStyle(root, css) {
    const style = document.createElement("style");
    style.textContent = css;
    root.appendChild(style);
  }

  function enhance() {
    const nav = document.createElement("nav");
    nav.style.cssText = "padding:10px 16px;text-align:right;border-bottom:1px solid #8884;font:16px system-ui,sans-serif";
    nav.innerHTML = '<a href="/graphs" style="color:#3987e5">Graphs &rarr;</a>';
    document.body.prepend(nav);
    let appDone = false, tries = 0;
    const timer = setInterval(() => {
      const app = document.querySelector("esp-app")?.shadowRoot;
      if (app && !appDone) { addStyle(app, appCss); appDone = true; }
      const table = app?.querySelector("esp-entity-table")?.shadowRoot;
      if (table) addStyle(table, tableCss);
      if (table || ++tries > 100) clearInterval(timer);
    }, 100);
  }

  fetch("/?app=1").then((r) => r.text()).then((html) => {
    document.open();
    document.write(html.replace("<head>", "<head>" + head));
    document.close();
    if (document.body) enhance(); else addEventListener("DOMContentLoaded", enhance);
  }).catch(() => location.replace("/?app=1"));
})();
</script>
</body>
</html>
)HTML";

// Self-contained page: no external scripts, so it works without internet.
static const char PAGE[] = R"HTML(<!DOCTYPE html>
<html lang="en">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<meta name="color-scheme" content="light dark">
<title>ComfoAir graphs</title>
<style>
  :root { color-scheme: light dark; --page: #f9f9f9; --card: #fff; --ink: #191919; --muted: #666; --line: #ccc; --edge: #e5e5e5; --grid: #eee; }
  @media (prefers-color-scheme: dark) {
    :root { --page: #111; --card: #1c1c1c; --ink: #eee; --muted: #aaa; --line: #555; --edge: #333; --grid: #303030; }
  }
  body { margin: 0; padding: 16px; background: var(--page); color: var(--ink); font: 14px system-ui, sans-serif; }
  main { max-width: 960px; margin: 0 auto; }
  header { display: flex; flex-wrap: wrap; gap: 8px; align-items: center; margin-bottom: 12px; }
  h1 { font-size: 20px; margin: 0 auto 0 0; }
  button, a.button { font: inherit; padding: 4px 10px; border: 1px solid var(--line); border-radius: 6px; background: var(--card); color: inherit; cursor: pointer; text-decoration: none; }
  button[aria-pressed="true"] { background: var(--ink); border-color: var(--ink); color: var(--card); }
  section { background: var(--card); border: 1px solid var(--edge); border-radius: 8px; padding: 12px; margin-bottom: 12px; }
  h2 { font-size: 15px; margin: 0 0 6px; }
  .legend { display: flex; flex-wrap: wrap; gap: 4px 16px; margin-bottom: 4px; color: var(--muted); }
  .legend i { display: inline-block; width: 12px; height: 3px; margin-right: 6px; vertical-align: middle; }
  .legend b { color: var(--ink); font-variant-numeric: tabular-nums; margin-left: 4px; }
  svg { display: block; width: 100%; height: 180px; touch-action: pan-y; }
  svg text { fill: var(--muted); font-size: 11px; }
  #status { color: var(--muted); }
  @media (max-width: 600px) {
    body { padding: 10px; }
    h1 { flex-basis: 100%; }
    header { gap: 6px; }
    button, a.button { flex: 1 0 auto; text-align: center; padding: 8px 6px; }
    section { padding: 10px 8px; }
  }
</style>
</head>
<body>
<main>
  <header>
    <h1>ComfoAir graphs</h1>
    <button data-hours="1">1 h</button>
    <button data-hours="6">6 h</button>
    <button data-hours="24">24 h</button>
    <button id="csv">CSV</button>
    <a class="button" href="/">Device</a>
  </header>
  <div id="panels"></div>
  <p id="status">Loading...</p>
</main>
<script>
"use strict";
let hours = 1, meta = null, data = [], loadedAt = 0, hover = null, paused = false;
const $ = (id) => document.getElementById(id);
const NS = "http://www.w3.org/2000/svg";
const dark = matchMedia("(prefers-color-scheme: dark)");
// Dark-surface steps of the configured series colours
const DARK = { "#257de0": "#3987e5", "#00b894": "#00a583", "#ec4647": "#e0484f", "#f2a600": "#b79200", "#333333": "#ddd" };
const ink = (color) => (dark.matches && DARK[color.toLowerCase()]) || color;

function el(tag, attrs, parent) {
  const node = document.createElementNS(NS, tag);
  for (const key in attrs) node.setAttribute(key, attrs[key]);
  if (parent) parent.appendChild(node);
  return node;
}

function niceStep(range) {
  const raw = range / 4, mag = Math.pow(10, Math.floor(Math.log10(raw)));
  return [1, 2, 5, 10].map((m) => m * mag).find((s) => s >= raw);
}

const clock = (t) => new Date(t).toLocaleTimeString([], { hour: "2-digit", minute: "2-digit" });
const timeOf = (i, n) => loadedAt - (meta.age + (n - 1 - i) * meta.interval) * 1000;

function render() {
  if (!meta) return;
  const box = $("panels");
  if (box.children.length !== meta.panels.length) {
    box.textContent = "";
    meta.panels.forEach((panel) => {
      const section = document.createElement("section");
      section.innerHTML = "<h2></h2><div class='legend'></div>";
      section.querySelector("h2").textContent = panel.title + " (" + panel.unit + ")";
      const svg = el("svg", {}, section);
      const point = (event) => {
        const rect = svg.getBoundingClientRect();
        hover = Math.min(1, Math.max(0, (event.clientX - rect.left - 40) / (rect.width - 48)));
        render();
      };
      svg.addEventListener("pointerdown", point);
      svg.addEventListener("pointermove", point);
      // A finger lifting also "leaves": keep the value readable until a button is tapped
      svg.addEventListener("pointerleave", (event) => { if (event.pointerType === "mouse") { hover = null; render(); } });
      box.appendChild(section);
    });
  }
  const end = loadedAt, start = end - hours * 3600000;
  const cursor = hover === null ? null : start + hover * (end - start);

  meta.panels.forEach((panel, p) => {
    const section = box.children[p], svg = section.querySelector("svg"), legend = section.querySelector(".legend");
    const width = svg.clientWidth || 900, height = 180, left = 40, right = 8, top = 8, bottom = 20;
    svg.setAttribute("viewBox", "0 0 " + width + " " + height);
    svg.textContent = "";
    legend.textContent = "";
    const lines = meta.series.map((s, i) => ({ s, values: data[i] || [] })).filter((l) => l.s.panel === p);
    let min = Infinity, max = -Infinity;
    lines.forEach((line) => {
      line.points = line.values.map((v, i) => ({ t: timeOf(i, line.values.length), v: v === null ? null : v / 10 }))
        .filter((pt) => pt.t >= start);
      line.points.forEach((pt) => { if (pt.v !== null) { min = Math.min(min, pt.v); max = Math.max(max, pt.v); } });
    });
    const empty = min === Infinity;
    if (empty) { min = 0; max = 1; }
    if (max - min < 1) { min -= 0.5; max += 0.5; }
    const step = niceStep(max - min);
    min = Math.floor(min / step) * step;
    max = Math.ceil(max / step) * step;
    const x = (t) => left + (t - start) / (end - start) * (width - left - right);
    const y = (v) => top + (max - v) / (max - min) * (height - top - bottom);

    for (let v = min; v <= max + step / 2; v += step) {
      el("line", { x1: left, x2: width - right, y1: y(v), y2: y(v), style: "stroke:var(--grid)" }, svg);
      el("text", { x: left - 6, y: y(v) + 4, "text-anchor": "end" }, svg).textContent = +v.toFixed(1);
    }
    for (let i = 0; i <= 4; i++) {
      const t = start + (end - start) * i / 4;
      el("text", { x: x(t), y: height - 5, "text-anchor": i === 0 ? "start" : i === 4 ? "end" : "middle" }, svg)
        .textContent = clock(t);
    }
    if (empty) {
      el("text", { x: width / 2, y: height / 2, "text-anchor": "middle" }, svg).textContent = "No data yet";
    }

    lines.forEach((line) => {
      let path = "", pen = false;
      line.points.forEach((pt) => {
        if (pt.v === null) { pen = false; return; }
        path += (pen ? "L" : "M") + x(pt.t).toFixed(1) + " " + y(pt.v).toFixed(1);
        if (!pen) path += "h0.1";
        pen = true;
      });
      el("path", { d: path, fill: "none", stroke: ink(line.s.color), "stroke-width": 2, "stroke-linejoin": "round", "stroke-linecap": "round" }, svg);

      let shown = null;
      if (cursor === null) {
        shown = line.points.length ? line.points[line.points.length - 1] : null;
      } else {
        line.points.forEach((pt) => { if (!shown || Math.abs(pt.t - cursor) < Math.abs(shown.t - cursor)) shown = pt; });
        if (shown && Math.abs(shown.t - cursor) > meta.interval * 1000) shown = null;
      }
      const item = document.createElement("span");
      const swatch = document.createElement("i");
      swatch.style.background = ink(line.s.color);
      const value = document.createElement("b");
      value.textContent = shown && shown.v !== null ? shown.v.toFixed(1) : "-";
      item.append(swatch, line.s.name, value);
      legend.appendChild(item);
    });
    if (cursor !== null) {
      el("line", { x1: x(cursor), x2: x(cursor), y1: top, y2: height - bottom, style: "stroke:var(--muted)" }, svg);
      const when = document.createElement("span");
      when.textContent = "at " + clock(cursor);
      legend.appendChild(when);
    }
  });

  document.querySelectorAll("button[data-hours]").forEach((b) => b.setAttribute("aria-pressed", +b.dataset.hours === hours));
  const count = data[0] ? data[0].length : 0;
  $("status").textContent = count + " samples, one every " + meta.interval + " s, kept up to " +
    Math.round(meta.capacity * meta.interval / 3600) + " h. The log is cleared when the device restarts.";
}

async function load() {
  if (paused) return;
  try {
    const next = await (await fetch("/graphs/meta")).json();
    const values = [];
    // One at a time: the device has few sockets.
    for (let i = 0; i < next.series.length; i++) values.push(await (await fetch("/graphs/data?s=" + i)).json());
    if (paused) return;
    meta = next; data = values; loadedAt = Date.now();
    render();
  } catch (error) {
    $("status").textContent = "Could not reach the device. Retrying...";
  }
}

$("csv").addEventListener("click", () => {
  if (!meta || !data[0]) return;
  const rows = [["time"].concat(meta.series.map((s) => meta.panels[s.panel].title + " " + s.name))];
  const count = data[0].length;
  for (let i = 0; i < count; i++) {
    rows.push([new Date(timeOf(i, count)).toISOString()].concat(data.map((d) => d[i] == null ? "" : d[i] / 10)));
  }
  const link = document.createElement("a");
  link.href = URL.createObjectURL(new Blob([rows.map((r) => r.join(",")).join("\n")], { type: "text/csv" }));
  link.download = "comfoair.csv";
  link.click();
});
document.querySelectorAll("button[data-hours]").forEach((b) => b.addEventListener("click", () => { hours = +b.dataset.hours; hover = null; render(); }));
dark.addEventListener("change", render);
window.addEventListener("resize", render);
load();
setInterval(load, 30000);
</script>
</body>
</html>
)HTML";

}  // namespace esphome::graph_log
