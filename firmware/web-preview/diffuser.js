// Shared RGB pixel panel preview: the printed white-PLA diffuser, or raw LED dots.
// Source of truth. backend/public/diffuser.js is a copy: run `just sync-diffuser`
// after editing (and `python3 web-preview/inline-into-page.py` for the board page).
//
//   Diffuser.draw(canvas, {w,h,hex|rgb}, {view, brightness})
//   Diffuser.hit(canvas, clientX, clientY, w, h) -> {x,y} | null
//   Diffuser.setView('diffuser'|'raw')   // also remembered in localStorage
//   Diffuser.view()
//
// Physical reference: one-piece 90.4 mm face, 10 mm pitch, 1 mm walls, 5 mm
// frame of the same off-white PLA. Unlit cells are a flat face (not buttons).
// Colors: Adafruit-style linear brightness, the firmware's 400 mA limiter,
// a mild WS2812B channel balance, then sRGB gamma so midtones match the panel.
(function (root) {
  var PITCH_MM = 10;
  var FRAME_MM = 5;
  var PANEL_EXTRA_MM = 0.4; // 90.4 mm for an 8x8 (2 x 0.2 mm of outer edge)
  var CRAD = 0.10;          // slight rounding; lit cells still read as squares
  var PRAD = 0.035;         // panel corner / panel size
  var MA_CH = 20;
  var MA_MAX = 400;
  var GAIN = 16;            // bri 20 on-pixel is punchy on the light face
  var VIEW_KEY = 'matrixPreviewView';
  var view = 'diffuser';

  // Light warm grey of the PLA face, as it should read on a dark page.
  var COL_BG = '#0b0d10';
  var COL_FACE = [0.82, 0.805, 0.79];          // ~#d1cdc9
  var COL_SEAM = [0.70, 0.685, 0.67];          // faint, slightly darker line
  var COL_EDGE = [0.62, 0.605, 0.59];          // subtle outer edge only

  try {
    var s = root.localStorage && root.localStorage.getItem(VIEW_KEY);
    if (s === 'raw' || s === 'diffuser') view = s;
  } catch (e) {}

  function clamp(v, a, b) { return v < a ? a : v > b ? b : v; }

  function parse(frame) {
    var w = frame.w | 0, h = frame.h | 0, n = w * h, rgb = new Uint8Array(n * 3);
    if (frame.rgb) {
      var src = frame.rgb;
      for (var i = 0, L = Math.min(src.length, rgb.length); i < L; i++) rgb[i] = src[i];
    } else if (frame.hex) {
      var hx = frame.hex;
      for (var p = 0, o = 0; p < n; p++, o += 6) {
        rgb[p * 3]     = parseInt(hx.substr(o, 2), 16) || 0;
        rgb[p * 3 + 1] = parseInt(hx.substr(o + 2, 2), 16) || 0;
        rgb[p * 3 + 2] = parseInt(hx.substr(o + 4, 2), 16) || 0;
      }
    }
    return { w: w, h: h, rgb: rgb };
  }

  function linear(rgb, bri) {
    var n = rgb.length, out = new Float32Array(n), s = clamp(bri, 0, 255) / 255, sum = 0;
    for (var i = 0; i < n; i++) { out[i] = rgb[i] * s; sum += out[i]; }
    var ma = sum * MA_CH / 255;
    if (ma > MA_MAX && ma > 0) {
      var k = MA_MAX / ma;
      for (var j = 0; j < n; j++) out[j] *= k;
    }
    return out;
  }

  function srgb(u) {
    u = clamp(u, 0, 1);
    return u <= 0.0031308 ? 12.92 * u : 1.055 * Math.pow(u, 1 / 2.4) - 0.055;
  }

  // WS2812B: green is a little stronger, blue a little weaker. Soft knee so
  // a bright cell gets a creamy core without the whole square washing out.
  function toScreen(r, g, b) {
    r *= 0.98; g *= 1.0; b *= 0.94;
    function tone(x) {
      var y = (x / 255) * GAIN;
      return srgb(y / (1 + y * 0.08));
    }
    var R = tone(r), G = tone(g), B = tone(b);
    // Slight sat boost so colors stay vivid on the light PLA face.
    var l = 0.2126 * R + 0.7152 * G + 0.0722 * B, sat = 1.12;
    return [
      clamp(l + (R - l) * sat, 0, 1),
      clamp(l + (G - l) * sat, 0, 1),
      clamp(l + (B - l) * sat, 0, 1)
    ];
  }

  function css(c, a) {
    var r = Math.round(clamp(c[0], 0, 1) * 255);
    var g = Math.round(clamp(c[1], 0, 1) * 255);
    var b = Math.round(clamp(c[2], 0, 1) * 255);
    return a == null ? 'rgb(' + r + ',' + g + ',' + b + ')'
                     : 'rgba(' + r + ',' + g + ',' + b + ',' + a + ')';
  }

  function mix(a, b, t) {
    return [a[0] + (b[0] - a[0]) * t, a[1] + (b[1] - a[1]) * t, a[2] + (b[2] - a[2]) * t];
  }

  function rr(ctx, x, y, w, h, r) {
    r = Math.min(r, w / 2, h / 2);
    ctx.beginPath();
    if (ctx.roundRect) { ctx.roundRect(x, y, w, h, r); return; }
    ctx.moveTo(x + r, y);
    ctx.arcTo(x + w, y, x + w, y + h, r);
    ctx.arcTo(x + w, y + h, x, y + h, r);
    ctx.arcTo(x, y + h, x, y, r);
    ctx.arcTo(x, y, x + w, y, r);
    ctx.closePath();
  }

  function resize(cv) {
    var dpr = 1;
    try { dpr = Math.max(1, root.devicePixelRatio || 1); } catch (e) {}
    var rec = cv.getBoundingClientRect();
    var cssW = rec.width || cv.clientWidth || cv.width || 280;
    var cssH = rec.height || cv.clientHeight || cv.height || 280;
    var w = Math.max(1, Math.round(cssW * dpr));
    var h = Math.max(1, Math.round(cssH * dpr));
    if (cv.width !== w || cv.height !== h) { cv.width = w; cv.height = h; }
    return dpr;
  }

  function layout(cw, ch, w, h, kind) {
    if (kind === 'raw') {
      var s = Math.min(cw / w, ch / h);
      return { x: (cw - w * s) / 2, y: (ch - h * s) / 2, pitch: s, seam: 0, px: 0, py: 0, pw: cw, ph: ch, raw: true };
    }
    // Face is (w * 10 + 2 * 5 + 0.4) mm; frame is 5 mm of that width.
    var panelMm = w * PITCH_MM + 2 * FRAME_MM + PANEL_EXTRA_MM;
    var pad = Math.min(cw, ch) * 0.02;
    var scale = Math.min((cw - 2 * pad) / panelMm, (ch - 2 * pad) / (h * PITCH_MM + 2 * FRAME_MM + PANEL_EXTRA_MM));
    var pw = panelMm * scale;
    var ph = (h * PITCH_MM + 2 * FRAME_MM + PANEL_EXTRA_MM) * scale;
    var px = (cw - pw) / 2, py = (ch - ph) / 2;
    var pitch = PITCH_MM * scale;
    var frame = FRAME_MM * scale;
    var seam = Math.max(1, pitch * 0.04);
    return { x: px + frame, y: py + frame, pitch: pitch, seam: seam, px: px, py: py, pw: pw, ph: ph, raw: false };
  }

  function colorsOf(rgb, bri, w, h) {
    var lin = linear(rgb, bri);
    var n = w * h, cell = new Array(n);
    for (var i = 0; i < n; i++) {
      var r = lin[i * 3], g = lin[i * 3 + 1], b = lin[i * 3 + 2];
      cell[i] = (r + g + b) < 0.5 ? null : toScreen(r, g, b);
    }
    return cell;
  }

  function meanLit(cols) {
    var m = [0, 0, 0], n = 0;
    for (var i = 0; i < cols.length; i++) if (cols[i]) {
      m[0] += cols[i][0]; m[1] += cols[i][1]; m[2] += cols[i][2]; n++;
    }
    if (!n) return null;
    return [m[0] / n, m[1] / n, m[2] / n, n];
  }

  function drawDiffuser(ctx, L, cols, w, h) {
    var pitch = L.pitch, seam = L.seam, inn = pitch - seam, rad = inn * CRAD;
    var stats = meanLit(cols);
    // A little of the lit color washes the whole face (the sheet is one piece).
    var wash = 0, tint = COL_FACE;
    if (stats) {
      wash = Math.min(0.10, 0.02 + 0.14 * (stats[3] / (w * h)));
      tint = mix(COL_FACE, [stats[0], stats[1], stats[2]], wash);
    }
    var seamC = mix(COL_SEAM, tint, 0.35);

    ctx.fillStyle = COL_BG;
    ctx.fillRect(0, 0, ctx.canvas.width, ctx.canvas.height);

    // One continuous rounded face; the frame is the same material.
    ctx.fillStyle = css(tint);
    rr(ctx, L.px, L.py, L.pw, L.ph, Math.min(L.pw, L.ph) * PRAD);
    ctx.fill();

    // Subtle outer edge only (no inner step / bezel).
    ctx.save();
    rr(ctx, L.px, L.py, L.pw, L.ph, Math.min(L.pw, L.ph) * PRAD);
    ctx.clip();
    ctx.strokeStyle = css(mix(tint, COL_EDGE, 0.55), 0.55);
    ctx.lineWidth = Math.max(1.5, pitch * 0.04);
    rr(ctx, L.px + 0.5, L.py + 0.5, L.pw - 1, L.ph - 1, Math.min(L.pw, L.ph) * PRAD);
    ctx.stroke();
    ctx.restore();

    function cellBox(x, y, grow) {
      var g = grow || 0;
      return {
        x: L.x + x * pitch + seam / 2 - g,
        y: L.y + y * pitch + seam / 2 - g,
        s: inn + 2 * g
      };
    }

    // Soft bloom: light bleeds over the seams onto the face and neighbors.
    for (var y = 0; y < h; y++) for (var x = 0; x < w; x++) {
      var c = cols[y * w + x];
      if (!c) continue;
      var lum = 0.2126 * c[0] + 0.7152 * c[1] + 0.0722 * c[2];
      var b1 = cellBox(x, y, pitch * 0.2);
      var b2 = cellBox(x, y, pitch * 0.48);
      ctx.fillStyle = css(c, 0.38 * lum);
      rr(ctx, b1.x, b1.y, b1.s, b1.s, b1.s * 0.2);
      ctx.fill();
      ctx.fillStyle = css(c, 0.12 * lum);
      rr(ctx, b2.x, b2.y, b2.s, b2.s, b2.s * 0.32);
      ctx.fill();
    }

    // Faint grid (hairlines), including the outer grid-to-frame lines.
    ctx.strokeStyle = css(seamC, 0.32);
    ctx.lineWidth = Math.max(1, seam * 0.28);
    ctx.beginPath();
    for (var i = 0; i <= w; i++) {
      var vx = L.x + i * pitch;
      ctx.moveTo(vx, L.y);
      ctx.lineTo(vx, L.y + h * pitch);
    }
    for (var j = 0; j <= h; j++) {
      var hy = L.y + j * pitch;
      ctx.moveTo(L.x, hy);
      ctx.lineTo(L.x + w * pitch, hy);
    }
    ctx.stroke();

    // Lit cells only: fill out to the seam, nearly uniform, slight hot core.
    for (var y2 = 0; y2 < h; y2++) for (var x2 = 0; x2 < w; x2++) {
      var c2 = cols[y2 * w + x2];
      if (!c2) continue;
      var lum2 = 0.2126 * c2[0] + 0.7152 * c2[1] + 0.0722 * c2[2];
      var box = cellBox(x2, y2, 0);
      var cx = box.x + box.s / 2, cy = box.y + box.s / 2;
      var g = ctx.createRadialGradient(cx, cy, box.s * 0.06, cx, cy, box.s * 0.55);
      var hot = [Math.min(1, c2[0] * 1.1), Math.min(1, c2[1] * 1.1), Math.min(1, c2[2] * 1.1)];
      var hi = mix(hot, [1, 1, 1], 0.04 + 0.18 * lum2);
      g.addColorStop(0, css(hi));
      g.addColorStop(0.28, css(c2));
      g.addColorStop(1, css(c2));
      ctx.save();
      rr(ctx, box.x, box.y, box.s, box.s, rad);
      ctx.clip();
      ctx.fillStyle = g;
      ctx.fillRect(box.x, box.y, box.s, box.s);
      ctx.restore();
    }
  }

  function drawRaw(ctx, L, cols, w, h) {
    ctx.fillStyle = COL_BG;
    ctx.fillRect(0, 0, ctx.canvas.width, ctx.canvas.height);
    var r = L.pitch * 0.42;
    for (var y = 0; y < h; y++) for (var x = 0; x < w; x++) {
      var c = cols[y * w + x];
      ctx.fillStyle = c ? css(c) : '#161b22';
      ctx.beginPath();
      ctx.arc(L.x + (x + 0.5) * L.pitch, L.y + (y + 0.5) * L.pitch, r, 0, 7);
      ctx.fill();
    }
  }

  function draw(cv, frame, opts) {
    opts = opts || {};
    resize(cv);
    var f = parse(frame || {});
    if (!f.w || !f.h) return;
    var bri = opts.brightness == null ? 20 : +opts.brightness;
    var kind = opts.view || view;
    var ctx = cv.getContext('2d');
    var L = layout(cv.width, cv.height, f.w, f.h, kind);
    var cols = colorsOf(f.rgb, bri, f.w, f.h);
    if (kind === 'raw') drawRaw(ctx, L, cols, f.w, f.h);
    else drawDiffuser(ctx, L, cols, f.w, f.h);
    cv._diffuser = { w: f.w, h: f.h, kind: kind };
  }

  function hit(cv, clientX, clientY, w, h) {
    w = w | 0; h = h | 0;
    if (!w || !h) return null;
    var rec = cv.getBoundingClientRect();
    if (!rec.width || !rec.height) return null;
    var kind = (cv._diffuser && cv._diffuser.kind) || view;
    var L = layout(cv.width, cv.height, w, h, kind);
    var px = (clientX - rec.left) / rec.width * cv.width;
    var py = (clientY - rec.top) / rec.height * cv.height;
    var cx = Math.floor((px - L.x) / L.pitch);
    var cy = Math.floor((py - L.y) / L.pitch);
    if (cx < 0 || cy < 0 || cx >= w || cy >= h) return null;
    return { x: cx, y: cy };
  }

  function setView(v) {
    view = v === 'raw' ? 'raw' : 'diffuser';
    try { root.localStorage && root.localStorage.setItem(VIEW_KEY, view); } catch (e) {}
    return view;
  }

  root.Diffuser = {
    draw: draw,
    hit: hit,
    resize: resize,
    setView: setView,
    view: function () { return view; },
    layout: layout
  };
})(typeof window !== 'undefined' ? window : globalThis);
