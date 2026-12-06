import { describe, expect, test } from "bun:test";
import { BIN_FRAME, BIN_FRAME_REPORT, FLAG_LOCAL, decodeFrame, encodeFrame, solidFrame, validateModeParams } from "../protocol.ts";

describe("binary frame codec", () => {
  test("8x8 frame is 12 + 192 bytes and round-trips", () => {
    const rgb = solidFrame(8, 8, 1, 2, 3);
    const bytes = encodeFrame({ type: BIN_FRAME, flags: 0, seq: 0xdeadbeef, w: 8, h: 8, durationMs: 1500, rgb });
    expect(bytes.length).toBe(204);
    const r = decodeFrame(bytes);
    expect(r.ok).toBe(true);
    if (r.ok) { expect(r.frame.seq).toBe(0xdeadbeef); expect(r.frame.durationMs).toBe(1500); expect([...r.frame.rgb.slice(0, 3)]).toEqual([1, 2, 3]); }
  });
  test("golden bytes: header layout is little-endian and fixed", () => {
    const bytes = encodeFrame({ type: BIN_FRAME_REPORT, flags: FLAG_LOCAL, seq: 0x01020304, w: 2, h: 1, durationMs: 0x0506, rgb: new Uint8Array([9, 8, 7, 6, 5, 4]) });
    expect([...bytes]).toEqual([0x02, 0x01, 0x01, 0x04, 0x03, 0x02, 0x01, 0x02, 0x01, 0x00, 0x06, 0x05, 9, 8, 7, 6, 5, 4]);
  });
  test("32x32 frame is 12 + 3072 bytes", () => {
    expect(encodeFrame({ type: BIN_FRAME, flags: 0, seq: 1, w: 32, h: 32, durationMs: 0, rgb: solidFrame(32, 32, 0, 0, 0) }).length).toBe(3084);
  });
  test("rejects truncated, wrong length, wrong version, zero grid", () => {
    expect(decodeFrame(new Uint8Array(5)).ok).toBe(false);
    const good = encodeFrame({ type: BIN_FRAME, flags: 0, seq: 1, w: 2, h: 2, durationMs: 0, rgb: solidFrame(2, 2, 0, 0, 0) });
    expect(decodeFrame(good.slice(0, good.length - 1)).ok).toBe(false);
    const v = good.slice(); v[1] = 2; expect(decodeFrame(v).ok).toBe(false);
    const z = good.slice(); z[7] = 0; expect(decodeFrame(z).ok).toBe(false);
  });
});

describe("mode param validation", () => {
  const lim = { maxTextLen: 32 };
  test("accepts valid", () => expect(validateModeParams({ text: "HI", colors: ["14f195", "9945ff"], brightness: 10 }, lim, 40)).toBeNull());
  test("rejects long text, non-ascii, bad color, high brightness, too many colors", () => {
    expect(validateModeParams({ text: "x".repeat(33) }, lim, 40)).not.toBeNull();
    expect(validateModeParams({ text: "héllo" }, lim, 40)).not.toBeNull();
    expect(validateModeParams({ colors: ["zzzzzz"] }, lim, 40)).not.toBeNull();
    expect(validateModeParams({ colors: ["000000", "000000", "000000", "000000", "000000"] }, lim, 40)).not.toBeNull();
    expect(validateModeParams({ brightness: 41 }, lim, 40)).not.toBeNull();
  });
});
