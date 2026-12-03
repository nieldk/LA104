"use strict";
(function(){
const $ = id => document.getElementById(id);
const COL = ["#39ff14", "#ffb020", "#b388ff", "#7fd4ff"];
const BG = "#080c14", GRID = "rgba(255,255,255,0.07)", AXIS = "#a0b4cc", DIM = "#5d6b85";
const FONT = "11px 'JetBrains Mono', monospace";
const RULER = 26, LANE = 44, DEC = 34, PAD = 6;

// model: {end, init:[4], edges:[[t..] x4]}; frames: {hdr:[], rows:[{t, c:[]}]}
let model = null, frames = null, files = [];
let vs = 0, ve = 1, curA = null, curB = null, hoverX = -1;

function showErr(m){ const e = $("err"); e.textContent = m || ""; e.classList.toggle("show", !!m); }
function lamp(s, t, sub){ $("lamp").className = "lamp " + s; $("st").textContent = t; $("stsub").textContent = sub || ""; }

function fmtT(ns, digits){
  const a = Math.abs(ns), d = digits === undefined ? 3 : digits;
  const f = (v, u) => parseFloat(v.toPrecision(d)) + " " + u;
  if(a < 1e3) return f(ns, "ns");
  if(a < 1e6) return f(ns / 1e3, "µs");
  if(a < 1e9) return f(ns / 1e6, "ms");
  return f(ns / 1e9, "s");
}
function fmtF(hz){
  if(hz >= 1e6) return parseFloat((hz / 1e6).toPrecision(4)) + " MHz";
  if(hz >= 1e3) return parseFloat((hz / 1e3).toPrecision(4)) + " kHz";
  return parseFloat(hz.toPrecision(4)) + " Hz";
}

/* ---------- parsers ---------- */
function parseVcd(txt){
  const tok = txt.split(/\s+/);
  let scale = 1, id2ch = {}, t = 0, end = 0, i = 0, inDefs = true, n = 0;
  const cur = [0, 0, 0, 0], init = [0, 0, 0, 0], edges = [[], [], [], []];
  const units = {s: 1e9, ms: 1e6, us: 1e3, ns: 1, ps: 1e-3};
  while(i < tok.length){
    const w = tok[i++];
    if(w === "$timescale"){
      let s = "";
      while(i < tok.length && tok[i] !== "$end") s += tok[i++];
      i++;
      const m = s.match(/^(\d+)([a-z]+)$/);
      if(m && units[m[2]]) scale = Number(m[1]) * units[m[2]];
    } else if(w === "$var"){
      const type = tok[i], size = tok[i + 1], id = tok[i + 2], name = tok[i + 3];
      i += 4;
      while(i < tok.length && tok[i] !== "$end") i++;
      i++;
      const m = /(\d)$/.exec(name || "");
      id2ch[id] = m ? Number(m[1]) - 1 : n;
      n++;
    } else if(w === "$enddefinitions"){
      inDefs = false;
      while(i < tok.length && tok[i] !== "$end") i++;
      i++;
    } else if(w[0] === "$"){
      continue;
    } else if(w[0] === "#"){
      t = Number(w.slice(1)) * scale;
      if(t > end) end = t;
    } else if(!inDefs && (w[0] === "0" || w[0] === "1")){
      const ch = id2ch[w.slice(1)];
      if(ch === undefined || ch > 3 || ch < 0) continue;
      const v = Number(w[0]);
      if(t === 0 && edges[ch].length === 0) init[ch] = v;
      else if(v !== cur[ch]) edges[ch].push(t);
      cur[ch] = v;
    }
  }
  return {end, init, edges};
}

function parseCsv(txt){
  const lines = txt.split(/\r?\n/);
  const cur = [0, 0, 0, 0], init = [0, 0, 0, 0], edges = [[], [], [], []];
  let first = true, end = 0;
  for(let k = 1; k < lines.length; k++){
    const p = lines[k].split(",");
    const t = Number(p[0]);
    if(p.length < 5 || !isFinite(t) || p[0].trim() === "") continue;
    for(let c = 0; c < 4; c++){
      const v = Number(p[c + 1]) ? 1 : 0;
      if(first) init[c] = v;
      else if(v !== cur[c]) edges[c].push(t);
      cur[c] = v;
    }
    first = false;
    end = t;
  }
  return {end, init, edges};
}

function parseDec(txt){
  const lines = txt.split(/\r?\n/).filter(l => l.trim() !== "");
  const hdr = lines[0].split(",").map(s => s.trim());
  const rows = [];
  for(let k = 1; k < lines.length; k++){
    const c = lines[k].split(",").map(s => s.trim());
    const t = Number(c[0]);
    if(isFinite(t)) rows.push({t, c});
  }
  return {hdr, rows};
}

function labelOf(h0, c){
  const hdr = h0.map(x => x.toLowerCase());
  const g = n => { const i = hdr.indexOf(n.toLowerCase()); return i < 0 ? "" : c[i]; };
  const has = n => hdr.includes(n.toLowerCase());
  if(has("Dlc")){
    let s = "0x" + g("Id") + " [" + g("Dlc") + "] " + g("Data");
    if(g("CrcOk") === "0" || g("Err") === "1") s += " !";
    return s.trim();
  }
  if(has("Pid")){
    return (g("Name") + " " + g("Info") + " " + (g("Len") ? g("Len") + "B " : "") + g("Data") + (g("Ok") === "0" ? " !" : "")).replace(/\s+/g, " ").trim();
  }
  if(has("Slot")){
    return g("Type") === "Break" ? "BREAK " + g("Value") + "us" : "#" + g("Slot") + " " + g("Value") + (g("FrameErr") === "1" ? " !" : "");
  }
  if(has("Port")){
    if(g("Type") === "Reset") return "RESET";
    return (g("Port") + " " + (g("Dir") === "R" ? "RD" : "WR") + " " + g("Addr") + " " + g("Ack") + " " + g("Data") + (g("ParityOk") === "0" ? " !" : "")).replace(/\s+/g, " ").trim();
  }
  if(has("Mosi")){
    return g("Mosi") + (g("Miso") ? "/" + g("Miso") : "");
  }
  if(has("Rw")){
    return (g("Start") === "1" ? g("Addr") + " " + g("Rw") + " " : "") + g("Byte") + (g("Ack") === "1" ? " ACK" : " NAK");
  }
  if(has("StopOk")){
    return g("Byte") + (g("StopOk") === "0" ? " !" : "");
  }
  return c.slice(1).join(" ");
}

/* ---------- loading ---------- */
async function loadFiles(list){
  showErr("");
  try{
    for(const f of list){
      const txt = await f.text();
      const name = f.name;
      if(/\.vcd$/i.test(name)){
        model = parseVcd(txt);
        files.push(name + " (VCD)");
      } else if(/\.csv$/i.test(name)){
        const head = txt.slice(0, 300).split(/\r?\n/)[0].split(",").map(s => s.trim());
        if(/^DATA/i.test(name) || /^CH1$/i.test(head[1] || "")){
          model = parseCsv(txt);
          files.push(name + " (capture CSV)");
        } else {
          frames = parseDec(txt);
          files.push(name + " (decoded, " + frames.rows.length + " frames)");
        }
      } else {
        throw new Error("Unsupported file: " + name);
      }
    }
  } catch(e){ showErr(String(e.message || e)); return; }
  if(!model && frames){          // frames only: build an empty model spanning them
    const last = frames.rows.length ? frames.rows[frames.rows.length - 1].t : 1000;
    model = {end: last * 1.05 + 1000, init: [0, 0, 0, 0], edges: [[], [], [], []]};
  }
  if(model && frames && frames.rows.length && frames.rows[frames.rows.length - 1].t > model.end)
    model.end = frames.rows[frames.rows.length - 1].t;
  curA = curB = null;
  fit();
  const n = model ? model.edges.reduce((a, e) => a + e.length, 0) : 0;
  lamp("on", "Capture loaded", model ? "Span " + fmtT(model.end) + ", " + n + " edges" : "");
  $("fileInfo").textContent = files.join("  |  ");
  renderFrames();
  draw();
}

/* ---------- plot ---------- */
const cv = $("cv"), ctx = cv.getContext("2d");
let W = 800, H = 300;

function fitSize(){
  const box = $("plotbox");
  W = Math.max(320, box.clientWidth);
  H = RULER + 4 * LANE + (frames ? DEC : 0) + PAD;
  const r = window.devicePixelRatio || 1;
  cv.width = Math.round(W * r);
  cv.height = Math.round(H * r);
  cv.style.width = W + "px";
  cv.style.height = H + "px";
  ctx.setTransform(r, 0, 0, r, 0, 0);
}

function fit(){
  if(!model) return;
  vs = 0;
  ve = Math.max(model.end, 100);
}

const xOf = t => (t - vs) / (ve - vs) * W;
const tOf = x => vs + x / W * (ve - vs);

function lowerBound(a, v){
  let lo = 0, hi = a.length;
  while(lo < hi){ const m = (lo + hi) >> 1; if(a[m] < v) lo = m + 1; else hi = m; }
  return lo;
}

function niceStep(span, target){
  const raw = span / target, p = Math.pow(10, Math.floor(Math.log10(raw))), m = raw / p;
  return (m < 1.5 ? 1 : m < 3.5 ? 2 : m < 7.5 ? 5 : 10) * p;
}

function draw(){
  fitSize();
  ctx.fillStyle = BG;
  ctx.fillRect(0, 0, W, H);
  ctx.font = FONT;
  if(!model){
    ctx.fillStyle = DIM;
    ctx.fillText("No capture loaded", 12, 40);
    return;
  }
  const span = ve - vs;
  // ruler and grid
  const step = niceStep(span, W / 110);
  ctx.textBaseline = "middle";
  for(let t = Math.ceil(vs / step) * step; t < ve; t += step){
    const x = Math.round(xOf(t)) + 0.5;
    ctx.strokeStyle = GRID;
    ctx.beginPath(); ctx.moveTo(x, RULER - 4); ctx.lineTo(x, H); ctx.stroke();
    ctx.fillStyle = AXIS;
    ctx.fillText(fmtT(t, 4), x + 3, RULER / 2);
  }
  // channels
  for(let c = 0; c < 4; c++){
    const y0 = RULER + c * LANE, yh = y0 + 9, yl = y0 + LANE - 9;
    ctx.fillStyle = DIM;
    ctx.fillText("CH" + (c + 1), 4, y0 + 8);
    ctx.strokeStyle = COL[c];
    ctx.lineWidth = 1.5;
    const e = model.edges[c], Y = l => l ? yh : yl;
    let i = lowerBound(e, vs), lvl = (model.init[c] + i) & 1, drawn = lvl, lastX = -10;
    const bars = [];
    ctx.beginPath();
    ctx.moveTo(0, Y(lvl));
    for(; i < e.length && e[i] <= ve; i++){
      const nx = xOf(e[i]);
      lvl ^= 1;
      if(nx - lastX < 1){ bars.push(nx); continue; }   // too dense: draw a bar
      ctx.lineTo(nx, Y(drawn));
      drawn = lvl;
      ctx.lineTo(nx, Y(drawn));
      lastX = nx;
    }
    ctx.lineTo(W, Y(drawn));
    for(const bx of bars){ ctx.moveTo(bx, yh); ctx.lineTo(bx, yl); }
    ctx.stroke();
    ctx.lineWidth = 1;
  }
  // decoded frames
  if(frames){
    const y0 = RULER + 4 * LANE;
    ctx.fillStyle = DIM;
    ctx.fillText("DEC", 4, y0 + 8);
    const R = frames.rows, showLbl = $("oLbl").checked;
    let k = Math.max(0, lowerBound(R.map(r => r.t), vs) - 1);
    for(; k < R.length && R[k].t <= ve; k++){
      const xa = Math.max(0, xOf(R[k].t));
      const nxt = k + 1 < R.length ? xOf(R[k + 1].t) : W;
      const xb = Math.min(W, nxt) - 1;
      if(xb < 0) continue;
      ctx.strokeStyle = "#39ff14";
      ctx.fillStyle = "rgba(57,255,20,0.10)";
      const w = Math.max(1, xb - xa);
      ctx.fillRect(xa, y0 + 14, w, DEC - 16);
      ctx.strokeRect(xa + 0.5, y0 + 14.5, w, DEC - 17);
      if(showLbl && w > 30){
        ctx.save();
        ctx.beginPath(); ctx.rect(xa, y0 + 14, w, DEC - 16); ctx.clip();
        ctx.fillStyle = "#dde8f5";
        ctx.fillText(labelOf(frames.hdr, R[k].c), xa + 3, y0 + 14 + (DEC - 16) / 2);
        ctx.restore();
      }
    }
  }
  // cursors
  const cur = (t, col, tag) => {
    if(t === null || t < vs || t > ve) return;
    const x = Math.round(xOf(t)) + 0.5;
    ctx.strokeStyle = col;
    ctx.lineWidth = 1.5;
    ctx.beginPath(); ctx.moveTo(x, RULER - 4); ctx.lineTo(x, H); ctx.stroke();
    ctx.lineWidth = 1;
    ctx.fillStyle = col;
    ctx.fillText(tag, x + 3, H - 8);
  };
  cur(curA, "#ff3d57", "A");
  cur(curB, "#7fd4ff", "B");
  measure();
}

/* ---------- measurements ---------- */
function measure(){
  const tb = $("meas");
  if(!model){ tb.innerHTML = ""; return; }
  let rows = "<tr><th>Ch</th><th>Edges in view</th><th>Frequency</th><th>Duty</th></tr>";
  for(let c = 0; c < 4; c++){
    const e = model.edges[c];
    const a = lowerBound(e, vs), b = lowerBound(e, ve);
    const n = b - a;
    // rising edges: level after edge i is (init + i + 1) & 1
    const rise = [];
    for(let i = a; i < b; i++) if(((model.init[c] + i + 1) & 1) === 1) rise.push(e[i]);
    let f = "-";
    if(rise.length >= 2) f = fmtF(1e9 * (rise.length - 1) / (rise[rise.length - 1] - rise[0]));
    let hi = 0, lvl = (model.init[c] + a) & 1, t = vs;
    for(let i = a; i < b; i++){ if(lvl) hi += e[i] - t; t = e[i]; lvl ^= 1; }
    if(lvl) hi += ve - t;
    rows += "<tr><td style='color:" + COL[c] + "'>CH" + (c + 1) + "</td><td>" + n + "</td><td>" + f + "</td><td>" + (100 * hi / (ve - vs)).toFixed(1) + " %</td></tr>";
  }
  if(curA !== null && curB !== null){
    const d = Math.abs(curB - curA);
    rows += "<tr><td>A to B</td><td colspan='3'>" + fmtT(d) + (d > 0 ? ", " + fmtF(1e9 / d) : "") + "</td></tr>";
  } else if(curA !== null){
    rows += "<tr><td>A</td><td colspan='3'>" + fmtT(curA) + "</td></tr>";
  }
  tb.innerHTML = rows;
}

/* ---------- interaction ---------- */
function zoom(f, cx){
  if(!model) return;
  const t = tOf(cx), span = Math.min(Math.max((ve - vs) * f, 100), Math.max(model.end, 100) * 4);
  const r = cx / W;
  vs = t - r * span;
  ve = vs + span;
  draw();
}

let drag = null, moved = false;
cv.addEventListener("wheel", e => {
  e.preventDefault();
  zoom(e.deltaY > 0 ? 1.25 : 0.8, e.offsetX);
}, {passive: false});
cv.addEventListener("pointerdown", e => {
  cv.setPointerCapture(e.pointerId);
  drag = {x: e.offsetX, vs, ve};
  moved = false;
});
cv.addEventListener("pointermove", e => {
  hoverX = e.offsetX;
  if(drag){
    const dx = e.offsetX - drag.x;
    if(Math.abs(dx) > 3) moved = true;
    const dt = dx / W * (drag.ve - drag.vs);
    vs = drag.vs - dt;
    ve = drag.ve - dt;
    draw();
  }
  readout(e.offsetX);
});
cv.addEventListener("pointerup", e => {
  if(drag && !moved && model){
    const t = tOf(e.offsetX);
    if(e.shiftKey) curB = t; else curA = t;
    draw();
  }
  drag = null;
});
cv.addEventListener("dblclick", () => { fit(); draw(); });

function readout(x){
  if(!model){ return; }
  const t = tOf(x);
  let s = "t = " + fmtT(t, 5) + "   ";
  for(let c = 0; c < 4; c++){
    const i = lowerBound(model.edges[c], t);
    s += "CH" + (c + 1) + "=" + ((model.init[c] + i) & 1) + " ";
  }
  $("readout").textContent = s;
}

/* ---------- frames table ---------- */
function renderFrames(){
  const tb = $("frTbl");
  if(!frames){ tb.innerHTML = ""; return; }
  let h = "<tr><th>#</th>" + frames.hdr.map(x => "<th>" + esc(x) + "</th>").join("") + "</tr>";
  const rows = frames.rows;
  for(let i = 0; i < rows.length; i++)
    h += "<tr data-i='" + i + "' style='cursor:pointer'><td>" + i + "</td>" + rows[i].c.map(x => "<td>" + esc(x) + "</td>").join("") + "</tr>";
  tb.innerHTML = h;
  $("frInfo").textContent = rows.length + " frames";
}
function esc(s){ return String(s).replace(/[&<>]/g, c => ({"&": "&amp;", "<": "&lt;", ">": "&gt;"}[c])); }
$("frTbl").addEventListener("click", e => {
  const tr = e.target.closest("tr[data-i]");
  if(!tr || !frames) return;
  const t = frames.rows[Number(tr.dataset.i)].t, span = ve - vs;
  vs = t - span * 0.1;
  ve = vs + span;
  curA = t;
  showTab("wave");
  draw();
});

/* ---------- tabs and buttons ---------- */
function showTab(n){
  document.querySelectorAll(".tabbtn").forEach(b => b.classList.toggle("active", b.dataset.tab === n));
  document.querySelectorAll(".tabpanel").forEach(p => p.classList.toggle("active", p.id === "tab-" + n));
  if(n === "wave") draw();
}
document.querySelectorAll(".tabbtn").forEach(b => b.addEventListener("click", () => showTab(b.dataset.tab)));
$("bFit").onclick = () => { fit(); draw(); };
$("bIn").onclick = () => zoom(0.5, W / 2);
$("bOut").onclick = () => zoom(2, W / 2);
$("oLbl").onchange = draw;
$("bPng").onclick = () => {
  cv.toBlob(b => {
    const a = document.createElement("a");
    a.href = URL.createObjectURL(b);
    a.download = "la104.png";
    document.body.appendChild(a);
    a.click();
    a.remove();
  });
};

$("btnOpen").onclick = () => $("fileIn").click();
$("fileIn").onchange = e => { files = []; model = frames = null; loadFiles([...e.target.files]); e.target.value = ""; };
if(window.showDirectoryPicker){
  $("btnDir").style.display = "";
  $("btnDir").onclick = async () => {
    try{
      const dir = await window.showDirectoryPicker();
      const list = [];
      for await (const [name, h] of dir.entries())
        if(h.kind === "file" && /\.(vcd|csv)$/i.test(name)) list.push(h);
      if(!list.length){ showErr("No VCD or CSV files in that folder."); return; }
      list.sort((a, b) => a.name.localeCompare(b.name));
      const pick = prompt("Files:\n" + list.map((h, i) => i + "  " + h.name).join("\n") + "\n\nNumbers to open, separated by commas:", String(list.length - 1));
      if(pick === null) return;
      const sel = pick.split(",").map(s => list[Number(s.trim())]).filter(Boolean);
      files = []; model = frames = null;
      loadFiles(await Promise.all(sel.map(h => h.getFile())));
    } catch(e){ if(e.name !== "AbortError") showErr("Cannot open the drive: " + e.message + ". Use Open files instead."); }
  };
}
window.addEventListener("dragover", e => e.preventDefault());
window.addEventListener("drop", e => {
  e.preventDefault();
  if(e.dataTransfer.files.length){ files = []; model = frames = null; loadFiles([...e.dataTransfer.files]); }
});
window.addEventListener("resize", draw);
lamp("", "No capture loaded", "Drop files here, or use the buttons.");
draw();
})();
