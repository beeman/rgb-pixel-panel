// RGB Pixel Panel device <-> backend wire protocol, version 1 (panel.v1).
// Single TypeScript reference used by the backend and its tests.
// The human-readable contract is PROTOCOL.md; if the two disagree, PROTOCOL.md wins.

export const PROTOCOL_VERSION = 1;
export const SUBPROTOCOL = "panel.v1";
export const FRAME_HEADER_BYTES = 12;

export const BIN_FRAME = 0x01; // backend -> device: show this frame
export const BIN_FRAME_REPORT = 0x02; // device -> backend: what the panel shows now

export const FLAG_LOCAL = 0b0000_0001; // report only: frame comes from a device-side mode
export const FMT_RGB888 = 0;

export const CLOSE = {
  badProtocol: 4400,
  unauthorized: 4401,
  replaced: 4409,
} as const;

export const NACK_CODES = [
  "bad_grid",
  "bad_frame",
  "bad_mode",
  "bad_params",
  "killed",
  "stale_seq",
  "bad_version",
] as const;
export type NackCode = (typeof NACK_CODES)[number];

export interface Grid {
  w: number;
  h: number;
}

export interface Frame {
  type: typeof BIN_FRAME | typeof BIN_FRAME_REPORT;
  version: number;
  flags: number;
  seq: number;
  w: number;
  h: number;
  fmt: number;
  durationMs: number; // 0 = hold until the next command
  rgb: Uint8Array; // w*h*3, row-major, (0,0) = top-left, R,G,B
}

export function encodeFrame(f: Omit<Frame, "version" | "fmt"> & Partial<Pick<Frame, "version" | "fmt">>): Uint8Array {
  const { w, h } = f;
  if (f.rgb.length !== w * h * 3) throw new Error(`rgb length ${f.rgb.length} != ${w}*${h}*3`);
  const out = new Uint8Array(FRAME_HEADER_BYTES + f.rgb.length);
  const dv = new DataView(out.buffer);
  dv.setUint8(0, f.type);
  dv.setUint8(1, f.version ?? PROTOCOL_VERSION);
  dv.setUint8(2, f.flags);
  dv.setUint32(3, f.seq, true);
  dv.setUint8(7, w);
  dv.setUint8(8, h);
  dv.setUint8(9, f.fmt ?? FMT_RGB888);
  dv.setUint16(10, f.durationMs, true);
  out.set(f.rgb, FRAME_HEADER_BYTES);
  return out;
}

export type DecodeResult = { ok: true; frame: Frame } | { ok: false; code: NackCode; msg: string };

export function decodeFrame(buf: Uint8Array): DecodeResult {
  if (buf.length < FRAME_HEADER_BYTES) return { ok: false, code: "bad_frame", msg: "short header" };
  const dv = new DataView(buf.buffer, buf.byteOffset, buf.byteLength);
  const type = dv.getUint8(0);
  if (type !== BIN_FRAME && type !== BIN_FRAME_REPORT) return { ok: false, code: "bad_frame", msg: `type 0x${type.toString(16)}` };
  const version = dv.getUint8(1);
  if (version !== PROTOCOL_VERSION) return { ok: false, code: "bad_version", msg: `version ${version}` };
  const w = dv.getUint8(7);
  const h = dv.getUint8(8);
  const fmt = dv.getUint8(9);
  if (fmt !== FMT_RGB888) return { ok: false, code: "bad_frame", msg: `fmt ${fmt}` };
  if (w === 0 || h === 0) return { ok: false, code: "bad_frame", msg: "zero grid" };
  if (buf.length !== FRAME_HEADER_BYTES + w * h * 3) return { ok: false, code: "bad_frame", msg: `length ${buf.length} for ${w}x${h}` };
  return {
    ok: true,
    frame: {
      type: type as Frame["type"],
      version,
      flags: dv.getUint8(2),
      seq: dv.getUint32(3, true),
      w,
      h,
      fmt,
      durationMs: dv.getUint16(10, true),
      rgb: buf.slice(FRAME_HEADER_BYTES),
    },
  };
}

// ---- JSON control messages -------------------------------------------------

export interface Hello {
  t: "hello";
  v: number;
  deviceId: string;
  fw: string;
  grid: Grid;
  fmts: string[]; // ["rgb888"]
  maxBrightness: number; // firmware hard cap, 0-255
  brightness: number;
  modes: string[]; // mode keys the firmware has
  limits: { maxFrameFps: number; maxTextLen: number };
  boot: { reason: string; uptimeS: number };
  rssi: number;
}
export interface HelloAck {
  t: "hello_ack";
  v: number;
  session: string;
  serverTimeMs: number;
  hbSec: number;
  killed: boolean;
  brightnessCap: number;
  reportFps: number; // 0 = device must not send FRAME_REPORT
  idle: { key: string; params?: ModeParams };
}
export interface ModeParams {
  text?: string;
  colors?: string[]; // rrggbb, max 4
  brightness?: number;
}
export interface ModeCmd { t: "mode"; seq: number; key: string; params?: ModeParams }
export interface BlankCmd { t: "blank"; seq: number; reason: string }
export interface ResumeCmd { t: "resume"; seq: number }
export interface ConfigCmd { t: "config"; seq: number; brightnessCap?: number; reportFps?: number }
export interface Ack { t: "ack"; seq: number; drops?: number }
export interface Nack { t: "nack"; seq: number; code: NackCode; msg?: string }
export interface Heartbeat {
  t: "hb";
  up: number; // seconds
  rssi: number;
  heap: number; // free bytes
  ma: number; // estimated panel current
  mode: string;
  killed: boolean;
  brightness: number;
  seq: number; // last applied command seq
}
export interface ErrorMsg { t: "error"; code: string; msg?: string }

export type ToDevice = HelloAck | ModeCmd | BlankCmd | ResumeCmd | ConfigCmd | ErrorMsg;
export type FromDevice = Hello | Ack | Nack | Heartbeat | ErrorMsg;

export const HEX6 = /^[0-9a-f]{6}$/;
export const PRINTABLE_ASCII = /^[\x20-\x7e]*$/;

/** Validates mode params against the v1 rules. Returns an error string or null. */
export function validateModeParams(p: ModeParams | undefined, limits: { maxTextLen: number }, brightnessCap: number): string | null {
  if (!p) return null;
  if (p.text !== undefined) {
    if (typeof p.text !== "string" || p.text.length > limits.maxTextLen) return "text too long";
    if (!PRINTABLE_ASCII.test(p.text)) return "text not printable ascii";
  }
  if (p.colors !== undefined) {
    if (!Array.isArray(p.colors) || p.colors.length > 4) return "too many colors";
    for (const c of p.colors) if (!HEX6.test(c)) return `bad color ${c}`;
  }
  if (p.brightness !== undefined) {
    if (!Number.isInteger(p.brightness) || p.brightness < 0 || p.brightness > brightnessCap) return "brightness over cap";
  }
  return null;
}

export function solidFrame(w: number, h: number, r: number, g: number, b: number): Uint8Array {
  const rgb = new Uint8Array(w * h * 3);
  for (let i = 0; i < w * h; i++) { rgb[i * 3] = r; rgb[i * 3 + 1] = g; rgb[i * 3 + 2] = b; }
  return rgb;
}

/** Renders a frame as ASCII (one char per pixel, brightest channel picks the glyph) for terminal output. */
export function asciiFrame(f: { w: number; h: number; rgb: Uint8Array }): string {
  const ramp = " .:-=+*#%@";
  const lines: string[] = [];
  for (let y = 0; y < f.h; y++) {
    let line = "";
    for (let x = 0; x < f.w; x++) {
      const i = (y * f.w + x) * 3;
      const v = Math.max(f.rgb[i], f.rgb[i + 1], f.rgb[i + 2]);
      line += ramp[Math.min(ramp.length - 1, Math.floor((v / 256) * ramp.length))] + " ";
    }
    lines.push(line);
  }
  return lines.join("\n");
}
