// End-to-end: starts server.ts on a free port, connects a fake panel.v1 device
// and a fake browser (/ui), and checks the whole path both ways.
//   bun test test/
import { afterAll, beforeAll, expect, test } from "bun:test";
import { BIN_FRAME, BIN_FRAME_REPORT, FLAG_LOCAL, SUBPROTOCOL, decodeFrame, encodeFrame, solidFrame } from "../protocol.ts";

const PORT = 18000 + Math.floor(Math.random() * 2000);
const TOKEN = "test-token";
let proc: ReturnType<typeof Bun.spawn>;
const sleep = (ms: number) => new Promise((r) => setTimeout(r, ms));

beforeAll(async () => {
  proc = Bun.spawn(["bun", "server.ts"], {
    cwd: import.meta.dir + "/..",
    env: { ...process.env, PORT: String(PORT), HOST: "127.0.0.1", DEVICE_TOKEN: TOKEN, BRIGHTNESS_CAP: "40", REPORT_FPS: "5" },
    stdout: "ignore", stderr: "ignore",
  });
  for (let i = 0; i < 50; i++) {
    try { if ((await fetch(`http://127.0.0.1:${PORT}/api/status`)).ok) return; } catch {}
    await sleep(100);
  }
  throw new Error("server did not start");
});
afterAll(() => proc?.kill());

type Msg = { json: any[]; bin: Uint8Array[]; closed: number | null; opened: boolean };
function device(token = TOKEN, protocols: string[] = [SUBPROTOCOL]) {
  const ws = new WebSocket(`ws://127.0.0.1:${PORT}/v1/device`, { headers: { Authorization: `Bearer ${token}` }, protocols } as any);
  ws.binaryType = "arraybuffer";
  const m: Msg = { json: [], bin: [], closed: null, opened: false };
  ws.onopen = () => { m.opened = true; };
  ws.onmessage = (e) => { if (typeof e.data === "string") m.json.push(JSON.parse(e.data)); else m.bin.push(new Uint8Array(e.data as ArrayBuffer)); };
  ws.onclose = (e) => { m.closed = e.code; };
  return { ws, m, send: (o: unknown) => ws.send(JSON.stringify(o)) };
}
function uiClient() {
  const ws = new WebSocket(`ws://127.0.0.1:${PORT}/ui`);
  const m: any[] = [];
  ws.onmessage = (e) => m.push(JSON.parse(e.data as string));
  return { ws, m, send: (o: unknown) => ws.send(JSON.stringify(o)) };
}
const until = async (pred: () => boolean, ms = 3000) => { const t = Date.now(); while (!pred()) { if (Date.now() - t > ms) return false; await sleep(20); } return true; };
const hello = (id = "rpp-test", w = 8, h = 8) => ({ t: "hello", v: 1, deviceId: id, fw: "1.3.0", grid: { w, h }, fmts: ["rgb888"], maxBrightness: 80, brightness: 20, modes: ["solid", "text", "demo", "off", "remote"], limits: { maxFrameFps: 15, maxTextLen: 32 }, boot: { reason: "poweron", uptimeS: 3 }, rssi: -50 });
const status = async () => (await fetch(`http://127.0.0.1:${PORT}/api/status`)).json();

test("rejects a wrong token (401) and a missing panel.v1 sub-protocol", async () => {
  const bad = device("nope");
  expect(await until(() => bad.m.closed !== null)).toBe(true);
  expect(bad.m.opened).toBe(false);
  const noProto = device(TOKEN, []);
  expect(await until(() => noProto.m.closed !== null)).toBe(true);
  expect(noProto.m.opened).toBe(false);
});

test("hello -> hello_ack, paint/anim/mode/kill flow, reports, replace, reconnect", async () => {
  const d = device();
  expect(await until(() => d.m.opened)).toBe(true);
  expect(d.ws.protocol).toBe(SUBPROTOCOL);
  d.send(hello());
  expect(await until(() => d.m.json.some((x) => x.t === "hello_ack"))).toBe(true);
  const ack = d.m.json.find((x) => x.t === "hello_ack");
  expect(ack).toMatchObject({ v: 1, hbSec: 15, killed: false, brightnessCap: 40, reportFps: 5, idle: { key: "demo" } });
  expect(typeof ack.session).toBe("string");

  const u = uiClient();
  expect(await until(() => u.m.some((x) => x.type === "status" && x.connected))).toBe(true);

  // Paint: a full canvas arrives as one FRAME (seq 1), pixels intact.
  const rgb = solidFrame(8, 8, 0, 0, 0); rgb.set([255, 0, 0], 0); rgb.set([0, 0, 255], 63 * 3);
  u.send({ type: "paint", b64: Buffer.from(rgb).toString("base64") });
  expect(await until(() => d.m.bin.length === 1)).toBe(true);
  const f = decodeFrame(d.m.bin[0]);
  expect(f.ok).toBe(true);
  if (f.ok) { expect(f.frame).toMatchObject({ type: BIN_FRAME, seq: 1, w: 8, h: 8, durationMs: 0 }); expect([...f.frame.rgb]).toEqual([...rgb]); }
  d.send({ t: "ack", seq: 1 });
  expect(await until(() => u.m.some((x) => x.type === "status" && x.lastAck === 1))).toBe(true);

  // Animation: ~15 fps, strictly increasing seq, stops.
  d.m.bin.length = 0;
  u.send({ type: "anim", name: "gradient" });
  await sleep(1000);
  u.send({ type: "anim", name: "stop" });
  await sleep(150);
  const n = d.m.bin.length;
  expect(n).toBeGreaterThanOrEqual(11);
  expect(n).toBeLessThanOrEqual(17);
  const seqs = d.m.bin.map((b) => { const r = decodeFrame(b); return r.ok ? r.frame.seq : -1; });
  for (let i = 1; i < seqs.length; i++) expect(seqs[i]).toBeGreaterThan(seqs[i - 1]);
  await sleep(300);
  expect(d.m.bin.length).toBe(n);

  // Mode commands with params; allowlist enforced on the backend too.
  u.send({ type: "mode", key: "text", params: { text: "HOLA BEE", colors: ["14f195"] } });
  expect(await until(() => d.m.json.some((x) => x.t === "mode" && x.key === "text"))).toBe(true);
  const mode = d.m.json.find((x) => x.t === "mode");
  expect(mode).toMatchObject({ t: "mode", key: "text", params: { text: "HOLA BEE", colors: ["14f195"] } });
  expect(mode.seq).toBe(seqs[seqs.length - 1] + 1);
  const before = d.m.json.length;
  u.send({ type: "mode", key: "calibrate" });
  u.send({ type: "mode", key: "text", params: { text: "x".repeat(40) } });
  await sleep(300);
  expect(d.m.json.length).toBe(before);
  d.send({ t: "nack", seq: 99, code: "bad_mode" });
  expect(await until(() => u.m.some((x) => x.type === "status" && x.lastNack?.code === "bad_mode"))).toBe(true);

  // Device FRAME_REPORT reaches the preview.
  const rep = solidFrame(8, 8, 1, 2, 3);
  d.ws.send(encodeFrame({ type: BIN_FRAME_REPORT, flags: FLAG_LOCAL, seq: mode.seq, w: 8, h: 8, durationMs: 0, rgb: rep }));
  expect(await until(() => u.m.some((x) => x.type === "frame" && x.source === "device" && Buffer.from(x.b64, "base64")[2] === 3))).toBe(true);

  // hb is shown.
  d.send({ t: "hb", up: 10, rssi: -55, heap: 210000, ma: 120, mode: "text", killed: false, brightness: 20, seq: mode.seq });
  expect(await until(() => u.m.some((x) => x.type === "status" && x.hb?.heap === 210000))).toBe(true);

  // Kill / config / resume.
  u.send({ type: "blank" });
  expect(await until(() => d.m.json.some((x) => x.t === "blank"))).toBe(true);
  u.send({ type: "config", brightnessCap: 10, reportFps: 2 });
  expect(await until(() => d.m.json.some((x) => x.t === "config" && x.brightnessCap === 10 && x.reportFps === 2))).toBe(true);

  // A second device connection replaces the first (4409); hello_ack carries killed=true.
  const d2 = device();
  expect(await until(() => d.m.closed !== null)).toBe(true);
  expect(d.m.closed).toBe(4409);
  expect(await until(() => d2.m.opened)).toBe(true);
  d2.send(hello("rpp-test"));
  expect(await until(() => d2.m.json.some((x) => x.t === "hello_ack"))).toBe(true);
  expect(d2.m.json.find((x) => x.t === "hello_ack")).toMatchObject({ killed: true, brightnessCap: 10, reportFps: 2 });
  u.send({ type: "resume" });
  expect(await until(() => d2.m.json.some((x) => x.t === "resume"))).toBe(true);
  expect(d2.m.json.find((x) => x.t === "resume").seq).toBe(1);  // seq restarts per connection

  // Disconnect + reconnect: status follows.
  d2.ws.close(1000);
  expect(await until(() => u.m.some((x) => x.type === "status" && !x.connected) && true)).toBe(true);
  const d3 = device();
  expect(await until(() => d3.m.opened)).toBe(true);
  d3.send(hello("rpp-test"));
  expect(await until(() => d3.m.json.some((x) => x.t === "hello_ack"))).toBe(true);
  expect((await status()).connected).toBe(true);
  // Bigger grid from hello resizes everything (grid is config on the device).
  d3.ws.close(1000);
  await sleep(100);
  const d4 = device();
  expect(await until(() => d4.m.opened)).toBe(true);
  d4.send(hello("rpp-big", 16, 16));
  expect(await until(() => d4.m.json.some((x) => x.t === "hello_ack"))).toBe(true);
  u.send({ type: "paint", b64: Buffer.from(solidFrame(16, 16, 9, 9, 9)).toString("base64") });
  expect(await until(() => d4.m.bin.length === 1)).toBe(true);
  expect(d4.m.bin[0].length).toBe(12 + 16 * 16 * 3);
  d4.ws.close(1000);
  u.ws.close();
});

test("serves the page", async () => {
  const r = await fetch(`http://127.0.0.1:${PORT}/`);
  expect(r.status).toBe(200);
  const html = await r.text();
  expect(html).toContain("RGB Pixel Panel backend");
  expect(html).toContain("/diffuser.js");
  expect(html).toContain("Diffuser");
  const js = await fetch(`http://127.0.0.1:${PORT}/diffuser.js`);
  expect(js.status).toBe(200);
  expect(js.headers.get("content-type") || "").toContain("javascript");
  expect(await js.text()).toContain("Diffuser");
});
