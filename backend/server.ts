// RGB Pixel Panel backend (generic LAN control server).
//   bun server.ts            (or: bun start)   ->  http://0.0.0.0:8787
// - /v1/device  WebSocket for the board, protocol panel.v1 (PROTOCOL.md):
//               Bearer token on the upgrade, sub-protocol echo, hello -> hello_ack,
//               seq per connection, ack/nack/hb handling, hb watchdog, 4409 replace.
// - /ui         WebSocket for browser pages (preview, paint editor, commands, log).
// - /           the page (public/index.html); GET /api/status for scripts.
// One shared device token and no viewer auth: see the auth hooks below.
import {
  BIN_FRAME, BIN_FRAME_REPORT, CLOSE, PROTOCOL_VERSION, SUBPROTOCOL, decodeFrame, encodeFrame, validateModeParams,
  type FromDevice, type Hello, type ModeParams, type ToDevice,
} from "./protocol.ts";

const PORT = Number(process.env.PORT ?? 8787);
const HOST = process.env.HOST ?? "0.0.0.0";
const DEVICE_TOKEN = process.env.DEVICE_TOKEN ?? "dev-token";
const BRIGHTNESS_CAP = Number(process.env.BRIGHTNESS_CAP ?? 40);
const REPORT_FPS = Number(process.env.REPORT_FPS ?? 5);
const IDLE_MODE = process.env.IDLE_MODE ?? "demo";
const ANIM_FPS = 15;          // <= hello.limits.maxFrameFps (panel.v1 caps backend frames at 15)
const PING_MS = 15_000;       // WebSocket ping from the backend (§1)
const PUBLIC_DIR = new URL("./public/", import.meta.url).pathname;
const REMOTE_MODES = ["solid", "sparkle", "rain", "text", "fire", "solana", "rainbow", "plasma", "heart", "off", "demo"];

// ---- auth hooks --------------------------------------------------------------
// This server trusts its LAN: one shared device token, and anyone who can reach
// the page can control the panel. If you expose it beyond a trusted network,
// replace these two hooks (per-device hashed tokens, viewer sessions, Origin
// checks, rate limits).
function authorizeDevice(authHeader: string | null): boolean {
  return authHeader === `Bearer ${DEVICE_TOKEN}`; // swap for a per-device lookup + constant-time compare if needed
}
function authorizeViewer(_req: Request): { canControl: boolean } {
  return { canControl: true }; // swap for a real session check if needed
}

// ---- state --------------------------------------------------------------------
type DeviceWs = import("bun").ServerWebSocket<{ kind: "device"; id?: string }>;
type UiWs = import("bun").ServerWebSocket<{ kind: "ui"; canControl: boolean }>;
type Data = { kind: "device"; id?: string } | { kind: "ui"; canControl: boolean };

const dev = {
  ws: null as DeviceWs | null,
  hello: null as Hello | null,
  session: "",
  seq: 0,
  lastAck: 0,
  lastNack: null as null | { seq: number; code: string; msg?: string },
  killed: false,           // backend's view; sent in hello_ack (authoritative)
  brightnessCap: BRIGHTNESS_CAP,
  reportFps: REPORT_FPS,
  lastHb: null as null | Record<string, unknown>,
  lastHbAt: 0,
  hbSec: 15,
  connectedAt: 0,
  connections: 0,
  framesSent: 0,
  reports: 0,
};
const ui = new Set<UiWs>();
let W = 8, H = 8;
let canvas = new Uint8Array(W * H * 3);     // the editor's picture
let display = { rgb: new Uint8Array(W * H * 3), source: "none" as "backend" | "device" | "none", at: 0 };
let anim: { name: string; timer: ReturnType<typeof setInterval>; t: number } | null = null;
const logLines: string[] = [];

function log(line: string) {
  const s = `${new Date().toISOString().slice(11, 19)} ${line}`;
  console.log(s);
  logLines.push(s);
  if (logLines.length > 200) logLines.shift();
  broadcast({ type: "log", line: s });
}
function broadcast(m: unknown) {
  const s = JSON.stringify(m);
  for (const c of ui) c.send(s);
}
function status() {
  return {
    type: "status",
    connected: !!dev.ws && !!dev.hello,
    device: dev.hello ? { id: dev.hello.deviceId, fw: dev.hello.fw, grid: dev.hello.grid, maxBrightness: dev.hello.maxBrightness, modes: dev.hello.modes, limits: dev.hello.limits, boot: dev.hello.boot } : null,
    grid: { w: W, h: H },
    killed: dev.killed, brightnessCap: dev.brightnessCap, reportFps: dev.reportFps,
    seq: dev.seq, lastAck: dev.lastAck, lastNack: dev.lastNack, hb: dev.lastHb, hbAgoS: dev.lastHbAt ? Math.round((Date.now() - dev.lastHbAt) / 1000) : null,
    framesSent: dev.framesSent, reports: dev.reports, connections: dev.connections, anim: anim?.name ?? null,
    remoteModes: REMOTE_MODES,
  };
}
let lastPush = 0, pushTimer: ReturnType<typeof setTimeout> | null = null;
function pushDisplay() {             // throttle preview updates to ~15/s per page
  const now = Date.now();
  if (now - lastPush >= 66) { lastPush = now; broadcast({ type: "frame", w: W, h: H, source: display.source, b64: Buffer.from(display.rgb).toString("base64") }); return; }
  if (!pushTimer) pushTimer = setTimeout(() => { pushTimer = null; pushDisplay(); }, 66);
}

function sendJson(m: ToDevice) {
  if (!dev.ws) return false;
  dev.ws.send(JSON.stringify(m));
  return true;
}
function sendFrame(rgb: Uint8Array, durationMs = 0) {
  if (!dev.ws || !dev.hello) return false;
  const seq = ++dev.seq;
  dev.ws.send(encodeFrame({ type: BIN_FRAME, flags: 0, seq, w: W, h: H, durationMs, rgb }));
  dev.framesSent++;
  display = { rgb: rgb.slice(), source: "backend", at: Date.now() };
  pushDisplay();
  return true;
}
function command(m: Omit<ToDevice, "seq"> & { t: "mode" | "blank" | "resume" | "config" }) {
  if (!dev.ws || !dev.hello) { log("no device connected"); return; }
  const full = { ...m, seq: ++dev.seq } as ToDevice;
  sendJson(full);
  log(`-> ${JSON.stringify(full)}`);
}
function stopAnim() {
  if (anim) { clearInterval(anim.timer); log(`animation ${anim.name} stopped`); anim = null; }
}

// Animations, generated here and streamed as FRAMEs at ANIM_FPS.
const hsv = (h: number, s = 1, v = 1): [number, number, number] => {
  const f = (n: number) => { const k = (n + h * 6) % 6; return v - v * s * Math.max(0, Math.min(k, 4 - k, 1)); };
  return [Math.round(f(5) * 255), Math.round(f(3) * 255), Math.round(f(1) * 255)];
};
const ANIMS: Record<string, (t: number) => Uint8Array> = {
  gradient: (t) => {   // scrolling diagonal rainbow
    const rgb = new Uint8Array(W * H * 3);
    for (let y = 0; y < H; y++) for (let x = 0; x < W; x++) {
      const [r, g, b] = hsv(((x + y) / (W + H) + t / 60) % 1);
      rgb.set([r, g, b], (y * W + x) * 3);
    }
    return rgb;
  },
  bounce: (t) => {     // one pixel bouncing off the walls, short fading trail
    const rgb = new Uint8Array(W * H * 3);
    const pos = (n: number, len: number) => { const p = n % (2 * (len - 1)); return p < len ? p : 2 * (len - 1) - p; };
    for (let k = 3; k >= 0; k--) {
      const s = t - k; if (s < 0) continue;
      const x = pos(s, W), y = pos(Math.floor(s * 0.7), H);
      const v = [255, 90, 35, 12][k];
      rgb.set([0, v, Math.round(v * 0.6)], (y * W + x) * 3);
    }
    return rgb;
  },
};
function startAnim(name: string) {
  stopAnim();
  const gen = ANIMS[name];
  if (!gen) return;
  anim = { name, t: 0, timer: setInterval(() => { if (anim) sendFrame(gen(anim.t++)); }, 1000 / ANIM_FPS) };
  log(`animation ${name} at ${ANIM_FPS} fps`);
}

// ---- device side ------------------------------------------------------------------
function onDeviceMessage(ws: DeviceWs, data: string | Buffer) {
  if (typeof data !== "string") {
    const r = decodeFrame(new Uint8Array(data));
    if (r.ok && r.frame.type === BIN_FRAME_REPORT && r.frame.w === W && r.frame.h === H) {
      dev.reports++;
      // displayState: latest commanded frame, or the latest report if newer (SPEC M1)
      display = { rgb: r.frame.rgb, source: "device", at: Date.now() };
      pushDisplay();
    } else log(`bad binary from device: ${JSON.stringify(r.ok ? { type: r.frame.type } : r)}`);
    return;
  }
  let m: FromDevice;
  try { m = JSON.parse(data); } catch { return log("device sent bad JSON"); }
  switch (m.t) {
    case "hello": {
      if (m.v !== PROTOCOL_VERSION) { sendJson({ t: "error", code: "bad_version", msg: `want v${PROTOCOL_VERSION}` }); ws.close(CLOSE.badProtocol, "bad version"); return; }
      if (!m.grid || !(m.grid.w > 0 && m.grid.h > 0)) { sendJson({ t: "error", code: "bad_grid" }); ws.close(CLOSE.badProtocol, "bad grid"); return; }
      dev.hello = m; dev.seq = 0; dev.lastAck = 0; dev.lastNack = null; dev.session = crypto.randomUUID();
      ws.data.id = m.deviceId;
      if (m.grid.w !== W || m.grid.h !== H) { W = m.grid.w; H = m.grid.h; canvas = new Uint8Array(W * H * 3); display = { rgb: new Uint8Array(W * H * 3), source: "none", at: 0 }; stopAnim(); }
      const cap = Math.min(dev.brightnessCap, m.maxBrightness);
      sendJson({ t: "hello_ack", v: PROTOCOL_VERSION, session: dev.session, serverTimeMs: Date.now(), hbSec: dev.hbSec, killed: dev.killed, brightnessCap: cap, reportFps: dev.reportFps, idle: { key: IDLE_MODE } });
      log(`device hello: ${m.deviceId} fw ${m.fw} grid ${m.grid.w}x${m.grid.h} maxBrightness ${m.maxBrightness} rssi ${m.rssi} boot ${m.boot?.reason}; sent hello_ack (cap ${cap}, reportFps ${dev.reportFps}, killed ${dev.killed})`);
      break;
    }
    case "ack": dev.lastAck = Math.max(dev.lastAck, m.seq); if (!anim) log(`<- ack ${m.seq}${m.drops ? ` drops=${m.drops}` : ""}`); break;
    case "nack": dev.lastNack = { seq: m.seq, code: m.code, msg: m.msg }; log(`<- nack ${m.seq} ${m.code}${m.msg ? ` (${m.msg})` : ""}`); break;
    case "hb": dev.lastHb = m as any; dev.lastHbAt = Date.now(); if (m.killed !== dev.killed) log(`hb says killed=${m.killed}, backend says ${dev.killed}`); break;
    case "error": log(`<- device error ${m.code} ${m.msg ?? ""}`); break;
    default: log(`<- unknown ${data.slice(0, 120)}`);
  }
  broadcast(status());
}

// hb watchdog (3 x hbSec) + backend pings.
setInterval(() => {
  if (!dev.ws) return;
  dev.ws.ping();
  const since = dev.lastHbAt || dev.connectedAt;
  if (dev.hello && Date.now() - since > 3 * dev.hbSec * 1000) {
    log(`no hb for ${3 * dev.hbSec} s: closing device socket`);
    dev.ws.close(1000, "hb timeout");
  }
}, PING_MS);

// ---- UI side ------------------------------------------------------------------------
type UiMsg =
  | { type: "paint"; b64: string }                      // full canvas from the editor
  | { type: "anim"; name: "gradient" | "bounce" | "stop" }
  | { type: "mode"; key: string; params?: ModeParams }
  | { type: "blank" } | { type: "resume" }
  | { type: "config"; brightnessCap?: number; reportFps?: number };

function onUiMessage(ws: UiWs, data: string | Buffer) {
  if (typeof data !== "string") return;
  let m: UiMsg;
  try { m = JSON.parse(data); } catch { return; }
  if (!ws.data.canControl) return ws.send(JSON.stringify({ type: "log", line: "view only" }));
  switch (m.type) {
    case "paint": {
      const rgb = new Uint8Array(Buffer.from(m.b64, "base64"));
      if (rgb.length !== W * H * 3) return log(`paint ignored: ${rgb.length} bytes for ${W}x${H}`);
      stopAnim();
      canvas = rgb;
      if (!sendFrame(canvas)) log("paint: no device connected (kept locally)");
      break;
    }
    case "anim": m.name === "stop" ? stopAnim() : startAnim(m.name); break;
    case "mode": {
      if (!REMOTE_MODES.includes(m.key)) return log(`mode ${m.key} not in the remote allowlist`);
      const err = validateModeParams(m.params, dev.hello?.limits ?? { maxTextLen: 32 }, Math.min(dev.brightnessCap, dev.hello?.maxBrightness ?? 255));
      if (err) return log(`mode refused here: ${err}`);
      stopAnim();
      command({ t: "mode", key: m.key, ...(m.params && Object.keys(m.params).length ? { params: m.params } : {}) } as any);
      break;
    }
    case "blank": stopAnim(); dev.killed = true; command({ t: "blank", reason: "dev page kill" } as any); break;
    case "resume": dev.killed = false; command({ t: "resume" } as any); break;
    case "config": {
      if (m.brightnessCap !== undefined) dev.brightnessCap = Math.max(0, Math.min(255, Math.round(m.brightnessCap)));
      if (m.reportFps !== undefined) dev.reportFps = Math.max(0, Math.min(10, Math.round(m.reportFps)));
      command({ t: "config", brightnessCap: dev.brightnessCap, reportFps: dev.reportFps } as any);
      break;
    }
  }
  broadcast(status());
}

// ---- server ----------------------------------------------------------------------------
export const server = Bun.serve<Data, {}>({
  port: PORT,
  hostname: HOST,
  async fetch(req, srv) {
    const url = new URL(req.url);
    if (url.pathname === "/v1/device") {
      if (!authorizeDevice(req.headers.get("authorization"))) { log("device upgrade rejected: bad/missing token (401)"); return new Response("unauthorized", { status: 401 }); }
      const protos = (req.headers.get("sec-websocket-protocol") ?? "").split(",").map((s) => s.trim());
      if (!protos.includes(SUBPROTOCOL)) { log("device upgrade rejected: no panel.v1 sub-protocol"); return new Response("panel.v1 required", { status: 400 }); }
      return srv.upgrade(req, { data: { kind: "device" }, headers: { "Sec-WebSocket-Protocol": SUBPROTOCOL } }) ? undefined : new Response("upgrade failed", { status: 400 });
    }
    if (url.pathname === "/ui") {
      return srv.upgrade(req, { data: { kind: "ui", canControl: authorizeViewer(req).canControl } }) ? undefined : new Response("upgrade failed", { status: 400 });
    }
    if (url.pathname === "/api/status") return Response.json(status());
    if (url.pathname === "/" || url.pathname === "/index.html") return new Response(Bun.file(PUBLIC_DIR + "index.html"), { headers: { "Content-Type": "text/html; charset=utf-8", "Cache-Control": "no-store" } });
    if (url.pathname === "/diffuser.js") return new Response(Bun.file(PUBLIC_DIR + "diffuser.js"), { headers: { "Content-Type": "text/javascript; charset=utf-8", "Cache-Control": "no-store" } });
    return new Response("not found", { status: 404 });
  },
  websocket: {
    open(ws) {
      if (ws.data.kind === "ui") {
        ui.add(ws as UiWs);
        ws.send(JSON.stringify(status()));
        ws.send(JSON.stringify({ type: "frame", w: W, h: H, source: display.source, b64: Buffer.from(display.rgb).toString("base64") }));
        ws.send(JSON.stringify({ type: "canvas", w: W, h: H, b64: Buffer.from(canvas).toString("base64") }));
        for (const l of logLines.slice(-30)) ws.send(JSON.stringify({ type: "log", line: l }));
        return;
      }
      if (dev.ws) { log("second device connection: replacing the old one (4409)"); dev.ws.close(CLOSE.replaced, "replaced"); }
      dev.ws = ws as DeviceWs; dev.hello = null; dev.connectedAt = Date.now(); dev.lastHbAt = 0; dev.connections++;
      log(`device socket open (#${dev.connections}), waiting for hello`);
      broadcast(status());
    },
    message(ws, data) {
      if (ws.data.kind === "ui") onUiMessage(ws as UiWs, data);
      else if (ws === dev.ws) onDeviceMessage(ws as DeviceWs, data);
    },
    close(ws, code) {
      if (ws.data.kind === "ui") { ui.delete(ws as UiWs); return; }
      if (ws === dev.ws) { dev.ws = null; dev.hello = null; stopAnim(); log(`device disconnected (code ${code})`); broadcast(status()); }
    },
  },
});

log(`RGB Pixel Panel backend on http://${HOST}:${server.port}  (device: ws://<this-ip>:${server.port}/v1/device, token ${DEVICE_TOKEN === "dev-token" ? "dev-token (default)" : "from DEVICE_TOKEN"})`);
