// Fake RGB Pixel Panel device, for testing the BACKEND without hardware.
//   bun tools/fake-device.ts --url ws://localhost:8787/v1/device --token dev-token
// Behaves like the firmware must: Authorization header, hello, acks, heartbeats,
// stale-seq ignore, grid check, mode allowlist, kill/resume, reconnect with backoff.
// Options: --id rpp-fake  --grid 8x8  --report-fps 0  --hb-sec 15  --drop-every 0 (drop the socket every N s)
//          --quiet  --no-reconnect
import {
  BIN_FRAME, BIN_FRAME_REPORT, CLOSE, FLAG_LOCAL, PROTOCOL_VERSION, SUBPROTOCOL, asciiFrame, decodeFrame, encodeFrame,
  validateModeParams, type FromDevice, type Hello, type ToDevice,
} from "../protocol.ts";

const args = new Map<string, string>();
for (let i = 2; i < process.argv.length; i++) {
  const a = process.argv[i];
  if (a.startsWith("--")) args.set(a.slice(2), process.argv[i + 1]?.startsWith("--") || process.argv[i + 1] === undefined ? "true" : process.argv[++i]);
}
const url = args.get("url") ?? "ws://localhost:8787/v1/device";
const token = args.get("token") ?? "dev-token";
const deviceId = args.get("id") ?? "rpp-fake";
const [W, H] = (args.get("grid") ?? "8x8").split("x").map(Number);
const quiet = args.has("quiet");
const dropEvery = Number(args.get("drop-every") ?? 0);
const log = (...a: unknown[]) => { if (!quiet) console.log(`[fake-device ${deviceId}]`, ...a); };

const MODES = ["solid", "sparkle", "rain", "text", "fire", "solana", "rainbow", "plasma", "heart", "demo", "off", "remote"];
const ALLOWED_REMOTE = new Set(["solid", "sparkle", "rain", "text", "fire", "solana", "rainbow", "plasma", "heart", "demo", "off"]);
const MAX_BRIGHTNESS = 80;
const limits = { maxFrameFps: 15, maxTextLen: 32 };

export const state = {
  mode: "rainbow", killed: false, lastSeq: 0, brightnessCap: MAX_BRIGHTNESS, brightness: 20, reportFps: Number(args.get("report-fps") ?? 0),
  hbSec: Number(args.get("hb-sec") ?? 15), frames: 0, drops: 0, lastFrame: new Uint8Array(W * H * 3), connected: false,
};

let attempt = 0;
let stableTimer: ReturnType<typeof setTimeout> | undefined;

function connect() {
  const ws = new WebSocket(url, { headers: { Authorization: `Bearer ${token}`, "X-Device-Id": deviceId }, protocols: [SUBPROTOCOL] } as any);
  ws.binaryType = "arraybuffer";
  let hb: ReturnType<typeof setInterval> | undefined;
  let rep: ReturnType<typeof setInterval> | undefined;
  let ackTimer: ReturnType<typeof setTimeout> | undefined;
  const t0 = Date.now();
  const send = (m: FromDevice) => ws.send(JSON.stringify(m));
  const flushAck = () => { ackTimer = undefined; send({ t: "ack", seq: state.lastSeq, drops: state.drops }); };

  ws.onopen = () => {
    state.connected = true;
    const hello: Hello = {
      t: "hello", v: PROTOCOL_VERSION, deviceId, fw: "fake-0.1.0", grid: { w: W, h: H }, fmts: ["rgb888"],
      maxBrightness: MAX_BRIGHTNESS, brightness: state.brightness, modes: MODES, limits,
      boot: { reason: "fake", uptimeS: 0 }, rssi: -50,
    };
    send(hello);
    stableTimer = setTimeout(() => { attempt = 0; }, 30_000);
    if (dropEvery > 0) setTimeout(() => ws.close(1000, "fake drop"), dropEvery * 1000);
  };
  ws.onmessage = (ev) => {
    if (typeof ev.data !== "string") {
      const r = decodeFrame(new Uint8Array(ev.data as ArrayBuffer));
      if (!r.ok) return send({ t: "nack", seq: state.lastSeq, code: r.code, msg: r.msg });
      const f = r.frame;
      if (f.type !== BIN_FRAME) return send({ t: "nack", seq: f.seq, code: "bad_frame", msg: "device only accepts type 0x01" });
      if (f.w !== W || f.h !== H) return send({ t: "nack", seq: f.seq, code: "bad_grid", msg: `${f.w}x${f.h} != ${W}x${H}` });
      if (state.killed) return send({ t: "nack", seq: f.seq, code: "killed" });
      if (f.seq <= state.lastSeq) { state.drops++; return; } // stale: ignore silently, count
      state.lastSeq = f.seq; state.mode = "remote"; state.lastFrame = f.rgb; state.frames++;
      if (!quiet && state.frames % 10 === 1) log(`frame seq=${f.seq}\n${asciiFrame(f)}`);
      if (!ackTimer) ackTimer = setTimeout(flushAck, 250);
      return;
    }
    let m: ToDevice;
    try { m = JSON.parse(ev.data); } catch { return send({ t: "error", code: "bad_json" }); }
    switch (m.t) {
      case "hello_ack":
        state.hbSec = m.hbSec; state.killed = m.killed; state.brightnessCap = Math.min(m.brightnessCap, MAX_BRIGHTNESS);
        state.reportFps = m.reportFps; state.lastSeq = 0; state.mode = m.idle.key;
        log("hello_ack", JSON.stringify(m));
        hb = setInterval(() => send({ t: "hb", up: Math.floor((Date.now() - t0) / 1000), rssi: -50, heap: 200000, ma: 120, mode: state.killed ? "off" : state.mode, killed: state.killed, brightness: state.brightness, seq: state.lastSeq }), state.hbSec * 1000);
        if (state.reportFps > 0) rep = setInterval(() => { if (state.mode !== "remote" && !state.killed) ws.send(encodeFrame({ type: BIN_FRAME_REPORT, flags: FLAG_LOCAL, seq: state.lastSeq, w: W, h: H, durationMs: 0, rgb: state.lastFrame })); }, 1000 / state.reportFps);
        break;
      case "mode": {
        if (m.seq <= state.lastSeq) return send({ t: "nack", seq: m.seq, code: "stale_seq" });
        if (state.killed) return send({ t: "nack", seq: m.seq, code: "killed" });
        if (!ALLOWED_REMOTE.has(m.key)) return send({ t: "nack", seq: m.seq, code: "bad_mode", msg: m.key });
        const err = validateModeParams(m.params, limits, state.brightnessCap);
        if (err) return send({ t: "nack", seq: m.seq, code: "bad_params", msg: err });
        state.lastSeq = m.seq; state.mode = m.key; if (m.params?.brightness !== undefined) state.brightness = m.params.brightness;
        log("mode", m.key, JSON.stringify(m.params ?? {}));
        return send({ t: "ack", seq: m.seq });
      }
      case "blank":
        if (m.seq <= state.lastSeq) return send({ t: "nack", seq: m.seq, code: "stale_seq" });
        state.lastSeq = m.seq; state.killed = true; state.mode = "off"; log("BLANK", m.reason);
        return send({ t: "ack", seq: m.seq });
      case "resume":
        if (m.seq <= state.lastSeq) return send({ t: "nack", seq: m.seq, code: "stale_seq" });
        state.lastSeq = m.seq; state.killed = false; state.mode = "demo"; log("resume");
        return send({ t: "ack", seq: m.seq });
      case "config":
        if (m.seq <= state.lastSeq) return send({ t: "nack", seq: m.seq, code: "stale_seq" });
        state.lastSeq = m.seq;
        if (m.brightnessCap !== undefined) state.brightnessCap = Math.min(m.brightnessCap, MAX_BRIGHTNESS);
        if (m.reportFps !== undefined) state.reportFps = m.reportFps;
        state.brightness = Math.min(state.brightness, state.brightnessCap);
        return send({ t: "ack", seq: m.seq });
      case "error": log("server error", m.code, m.msg); break;
    }
  };
  ws.onclose = (ev) => {
    state.connected = false;
    clearInterval(hb); clearInterval(rep); clearTimeout(ackTimer); clearTimeout(stableTimer);
    log(`closed code=${ev.code}`);
    if (args.has("no-reconnect") || ev.code === CLOSE.unauthorized || ev.code === CLOSE.badProtocol) return process.exit(ev.code === 1000 ? 0 : 1);
    const base = Math.min(60_000, 1000 * 2 ** attempt++);
    const delay = base * (0.8 + Math.random() * 0.4);
    log(`reconnect in ${Math.round(delay)} ms`);
    setTimeout(connect, delay);
  };
  ws.onerror = () => { /* onclose follows */ };
}
connect();
