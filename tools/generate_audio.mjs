// Synthesizes the complete Hunters and Ducks sound bank into assets/audio.
// Pure Node.js (no dependencies): every sound is generated from scratch with
// deterministic seeds, so the pack can be rebuilt at any time:
//   node tools/generate_audio.mjs
import { mkdirSync, writeFileSync } from 'node:fs';
import { fileURLToPath } from 'node:url';
import path from 'node:path';

const SR = 48000;
const TAU = Math.PI * 2;
const ROOT = path.resolve(path.dirname(fileURLToPath(import.meta.url)), '..');
const OUT = path.join(ROOT, 'assets', 'audio');
mkdirSync(OUT, { recursive: true });

// ------------------------------------------------------------ utilities
function mulberry32(seed) {
  let a = seed >>> 0;
  return () => {
    a |= 0; a = (a + 0x6D2B79F5) | 0;
    let t = Math.imul(a ^ (a >>> 15), 1 | a);
    t = (t + Math.imul(t ^ (t >>> 7), 61 | t)) ^ t;
    return ((t ^ (t >>> 14)) >>> 0) / 4294967296;
  };
}
const clamp = (v, lo, hi) => Math.max(lo, Math.min(hi, v));
const smooth = (u) => { u = clamp(u, 0, 1); return u * u * (3 - 2 * u); };
const arr = (n) => new Float64Array(n);
function white(n, rnd) { const a = new Float64Array(n); for (let i = 0; i < n; i++) a[i] = rnd() * 2 - 1; return a; }

// RBJ biquad: 'lp' | 'hp' | 'bp'.
function biquad(input, type, freq, q = 0.7071) {
  const w0 = TAU * Math.min(freq, SR * 0.45) / SR;
  const cs = Math.cos(w0), sn = Math.sin(w0), alpha = sn / (2 * q);
  let b0, b1, b2, a0, a1, a2;
  if (type === 'lp') { b0 = (1 - cs) / 2; b1 = 1 - cs; b2 = (1 - cs) / 2; a0 = 1 + alpha; a1 = -2 * cs; a2 = 1 - alpha; }
  else if (type === 'hp') { b0 = (1 + cs) / 2; b1 = -(1 + cs); b2 = (1 + cs) / 2; a0 = 1 + alpha; a1 = -2 * cs; a2 = 1 - alpha; }
  else { b0 = alpha; b1 = 0; b2 = -alpha; a0 = 1 + alpha; a1 = -2 * cs; a2 = 1 - alpha; }
  const out = new Float64Array(input.length);
  let x1 = 0, x2 = 0, y1 = 0, y2 = 0;
  for (let i = 0; i < input.length; i++) {
    const x = input[i];
    const y = (b0 * x + b1 * x1 + b2 * x2 - a1 * y1 - a2 * y2) / a0;
    x2 = x1; x1 = x; y2 = y1; y1 = y; out[i] = y;
  }
  return out;
}

function addAt(out, src, startSec, gain) {
  const start = Math.round(startSec * SR);
  for (let i = 0; i < src.length; i++) {
    const j = start + i;
    if (j >= 0 && j < out.length) out[j] += src[i] * gain;
  }
}

function fadeEdges(samples, inMs, outMs) {
  const n = samples.length;
  const fi = Math.min(n, Math.max(1, Math.round(SR * inMs / 1000)));
  const fo = Math.min(n, Math.max(1, Math.round(SR * outMs / 1000)));
  for (let i = 0; i < fi; i++) samples[i] *= i / fi;
  for (let i = 0; i < fo; i++) samples[n - 1 - i] *= i / fo;
}

function peakOf(a) { let p = 0; for (let i = 0; i < a.length; i++) { const v = Math.abs(a[i]); if (v > p) p = v; } return p; }
function rmsOf(a) { let s = 0; for (let i = 0; i < a.length; i++) s += a[i] * a[i]; return Math.sqrt(s / Math.max(1, a.length)); }

function addEcho(out, delaysMs, gains, lpHz = 1600) {
  const dry = Float64Array.from(out);
  const wet = biquad(dry, 'lp', lpHz, 0.7);
  for (let k = 0; k < delaysMs.length; k++) {
    const d = Math.round(SR * delaysMs[k] / 1000);
    const g = gains[k];
    for (let i = 0; i + d < out.length; i++) out[i + d] += wet[i] * g;
  }
}

function finishMono(samples, peak, opts = {}) {
  const { inMs = 1.5, outMs = 18 } = opts;
  fadeEdges(samples, inMs, outMs);
  const p = peakOf(samples);
  if (p > 0) { const s = peak / p; for (let i = 0; i < samples.length; i++) samples[i] *= s; }
  return samples;
}

function saturate(samples, drive) {
  const norm = Math.tanh(drive);
  for (let i = 0; i < samples.length; i++) samples[i] = Math.tanh(samples[i] * drive) / norm;
}

// ------------------------------------------------------------ WAV output
const manifest = [];
function toPcm16(samples, ditherRnd) {
  const buf = Buffer.alloc(samples.length * 2);
  for (let i = 0; i < samples.length; i++) {
    let v = samples[i] * 32767;
    if (ditherRnd) v += ditherRnd() - ditherRnd();
    buf.writeInt16LE(clamp(Math.round(v), -32768, 32767), i * 2);
  }
  return buf;
}
function writeWavFile(fileName, channelData, meta) {
  const channels = channelData.length;
  const frames = channelData[0].length;
  const data = Buffer.alloc(frames * channels * 2);
  const dither = meta.dither ? mulberry32(0xD17E) : null;
  for (let ch = 0; ch < channels; ch++) {
    const pcm = toPcm16(channelData[ch], dither);
    for (let i = 0; i < frames; i++) pcm.copy(data, (i * channels + ch) * 2, i * 2, i * 2 + 2);
  }
  const header = Buffer.alloc(44);
  header.write('RIFF', 0); header.writeUInt32LE(36 + data.length, 4); header.write('WAVE', 8);
  header.write('fmt ', 12); header.writeUInt32LE(16, 16); header.writeUInt16LE(1, 20);
  header.writeUInt16LE(channels, 22); header.writeUInt32LE(SR, 24);
  header.writeUInt32LE(SR * channels * 2, 28); header.writeUInt16LE(channels * 2, 32);
  header.writeUInt16LE(16, 34); header.write('data', 36); header.writeUInt32LE(data.length, 40);
  writeFileSync(path.join(OUT, fileName), Buffer.concat([header, data]));
  let peak = 0, sum = 0;
  for (const ch of channelData) { peak = Math.max(peak, peakOf(ch)); for (let i = 0; i < ch.length; i++) sum += ch[i] * ch[i]; }
  const rms = Math.sqrt(sum / (frames * channels));
  manifest.push({
    file: fileName, description: meta.description, bus: meta.bus, loop: !!meta.loop,
    channels, sampleRate: SR, frames, durationSeconds: +(frames / SR).toFixed(3),
    peak: +peak.toFixed(3), rms: +rms.toFixed(4)
  });
}
function emitMono(fileName, samples, peak, meta, opts = {}) {
  finishMono(samples, peak, opts);
  writeWavFile(fileName, [samples], meta);
}
function emitStereo(fileName, left, right, meta) {
  writeWavFile(fileName, [left, right], meta);
}

// ------------------------------------------------------------ tonal helpers
// Soft mallet/bell-like note with decaying partials.
function addBell(out, startSec, freq, dur, gain, opts = {}) {
  const tau = opts.tau ?? 0.22;
  const attack = opts.attack ?? 0.004;
  const partials = opts.partials ?? [[1.0, 1.0, 1.0], [2.0, 0.30, 0.75], [3.0, 0.15, 0.55], [4.2, 0.085, 0.42], [5.4, 0.05, 0.32]];
  const n = Math.round(dur * SR);
  const start = Math.round(startSec * SR);
  for (let i = 0; i < n; i++) {
    const t = i / SR;
    let s = 0;
    for (let p = 0; p < partials.length; p++) {
      const [ratio, amp, decay] = partials[p];
      const f = freq * ratio;
      if (f > 17000) continue;
      s += amp * Math.exp(-t / (tau * decay)) * Math.sin(TAU * f * t);
    }
    s *= 1 - Math.exp(-t / attack);
    const j = start + i;
    if (j >= 0 && j < out.length) out[j] += s * gain;
  }
}

// Additive brass / horn voice with a brassy attack that mellows out.
function addBrass(out, startSec, dur, freq, gain, opts = {}) {
  const attack = opts.attack ?? 0.045;
  const release = opts.release ?? 0.16;
  const bright = opts.bright ?? 1.0;
  const vib = opts.vibrato ?? 0.0035;
  const total = dur + release;
  const n = Math.round(total * SR);
  const start = Math.round(startSec * SR);
  const harmonics = [];
  for (let k = 1; k <= 14; k++) {
    const f = freq * k;
    if (f > 15000) break;
    harmonics.push([k, (1 / Math.pow(k, 1.1)) * Math.exp(-k * 0.19 / bright)]);
  }
  let phase = 0;
  for (let i = 0; i < n; i++) {
    const t = i / SR;
    const vibEnv = smooth((t - 0.10) / 0.25);
    const f = freq * (1 - 0.02 * Math.exp(-t / (attack * 0.9)) + vib * vibEnv * Math.sin(TAU * 4.7 * t + 0.6));
    phase += TAU * f / SR;
    let env = t < attack ? smooth(t / attack) : 1;
    if (t > dur) env *= Math.pow(clamp(1 - (t - dur) / release, 0, 1), 1.4);
    const timbre = 1 + 0.55 * Math.exp(-t / 0.075);
    let s = 0;
    for (let h = 0; h < harmonics.length; h++) {
      const [k, a] = harmonics[h];
      s += a * Math.pow(timbre, k * 0.22) * Math.sin(k * phase + k * 0.21);
    }
    const j = start + i;
    if (j >= 0 && j < out.length) out[j] += s * env * gain * 0.72;
  }
}

function addTimpani(out, startSec, freq, gain) {
  const n = Math.round(SR * 0.7);
  const start = Math.round(startSec * SR);
  let ph = 0;
  for (let i = 0; i < n; i++) {
    const t = i / SR;
    const f = freq * (1 + 0.35 * Math.exp(-t / 0.035));
    ph += TAU * f / SR;
    const s = (Math.sin(ph) * Math.exp(-t / 0.20) + 0.28 * Math.sin(ph * 1.5) * Math.exp(-t / 0.10)) * (1 - Math.exp(-t / 0.004));
    const j = start + i;
    if (j >= 0 && j < out.length) out[j] += s * gain;
  }
}

// Mechanical "click" used by the shotgun pump, dry fire and reload.
function addMechClick(out, startSec, gain, pitch, rnd) {
  const n = Math.round(SR * 0.10);
  const start = Math.round(startSec * SR);
  const w = white(n, rnd);
  const hp = biquad(w, 'hp', 2600, 0.7);
  const resonances = [[2100, 0.50, 0.022], [3450, 0.34, 0.014], [5200, 0.22, 0.008], [7300, 0.10, 0.005]];
  for (let i = 0; i < n; i++) {
    const t = i / SR;
    let s = hp[i] * Math.exp(-t / 0.004) * 0.55;
    for (let r = 0; r < resonances.length; r++) {
      const [f, a, tau] = resonances[r];
      s += a * Math.sin(TAU * f * pitch * t) * Math.exp(-t / tau);
    }
    s += 0.42 * Math.sin(TAU * 150 * pitch * t) * Math.exp(-t / 0.03);
    s *= 1 - Math.exp(-t / 0.0004);
    const j = start + i;
    if (j >= 0 && j < out.length) out[j] += s * gain;
  }
}

// Nasal voiced burst modelled after a hen mallard: a falling harmonic buzz
// shaped by broad resonances, with breath noise for rasp.
function addQuackBurst(out, startSec, dur, baseFreq, gain, rnd, rasp = 0.12) {
  const n = Math.round(dur * SR);
  const start = Math.round(startSec * SR);
  const noise = biquad(white(n, rnd), 'bp', 2100, 0.9);
  let phase = 0;
  const formants = [[980, 240, 1.0], [2200, 330, 0.85], [3450, 430, 0.42], [4800, 600, 0.20]];
  const formantGain = (f) => {
    let g = 0;
    for (let i = 0; i < formants.length; i++) {
      const [c, bw, a] = formants[i];
      const d = (f - c) / bw;
      g += a / (1 + d * d);
    }
    return g;
  };
  for (let i = 0; i < n; i++) {
    const t = i / SR, u = t / dur;
    const contour = (1 - 0.27 * u) * (1 + 0.24 * Math.exp(-t / 0.028)) * (1 + 0.022 * Math.sin(TAU * 33 * t));
    const f = baseFreq * contour;
    phase += TAU * f / SR;
    let s = 0;
    const hmax = Math.min(26, Math.floor(7200 / f));
    for (let k = 1; k <= hmax; k++) {
      const fk = k * f;
      const a = Math.exp(-k * 0.055) * formantGain(fk) / Math.pow(k, 0.35);
      s += a * Math.sin(k * phase + k * k * 0.31);
    }
    const env = Math.pow(Math.min(1, t / 0.012), 0.7) * Math.exp(-t / (dur * 0.66)) *
      (0.84 + 0.16 * Math.sin(TAU * 78 * t + 0.5)) * smooth((dur - t) / 0.035);
    s = s * env + noise[i] * env * rasp * (0.55 + 0.45 * Math.sin(TAU * 61 * t));
    const j = start + i;
    if (j >= 0 && j < out.length) out[j] += s * gain;
  }
}

// ------------------------------------------------------------ weapons
function makeShot() {
  const n = Math.round(SR * 1.35);
  const out = arr(n);
  const rnd = mulberry32(0x51A7);
  const w = white(n, rnd);
  const hp = biquad(w, 'hp', 2600, 0.7);
  const bp = biquad(w, 'bp', 780, 0.55);
  const lp = biquad(w, 'lp', 3200, 0.7);
  const tail = biquad(biquad(w, 'lp', 1400, 0.8), 'hp', 90, 0.7);
  let ph = 0;
  for (let i = 0; i < n; i++) {
    const t = i / SR;
    let s = hp[i] * Math.exp(-t / 0.0065) * 1.35;
    s += bp[i] * Math.exp(-t / 0.050) * 1.05;
    s += lp[i] * Math.exp(-t / 0.025) * 0.50;
    const f = 42 + 120 * Math.exp(-t / 0.055);
    ph += TAU * f / SR;
    s += (Math.sin(ph) * Math.exp(-t / 0.20) + 0.30 * Math.sin(2 * ph) * Math.exp(-t / 0.08)) * 1.15;
    s += tail[i] * (1 - Math.exp(-t / 0.012)) * Math.exp(-t / 0.30) * 0.55;
    out[i] = s;
  }
  addEcho(out, [48, 86, 139, 215], [0.20, 0.12, 0.075, 0.045], 950);
  // Gentle overshoot saturation then normalise: punchy without harsh clipping.
  const p = peakOf(out);
  for (let i = 0; i < n; i++) out[i] /= p;
  saturate(out, 1.7);
  emitMono('shot.wav', out, 0.96, { description: 'Twelve-gauge shotgun blast with low boom and open-air tail', bus: 'Sfx' }, { inMs: 0.3, outMs: 90 });
}

function makePump() {
  const n = Math.round(SR * 0.52);
  const out = arr(n);
  const rnd = mulberry32(0x9E11);
  // Fore-end slide friction.
  const fn = Math.round(SR * 0.16);
  const slide = biquad(white(fn, rnd), 'bp', 1250, 0.8);
  const lowSlide = biquad(white(fn, rnd), 'lp', 380, 0.7);
  for (let i = 0; i < fn; i++) {
    const u = i / fn;
    const env = Math.pow(Math.sin(Math.PI * u), 1.6) * 0.14;
    const j = Math.round(SR * 0.022) + i;
    if (j < n) out[j] += (slide[i] * 1.0 + lowSlide[i] * 0.8) * env;
  }
  addMechClick(out, 0.020, 0.78, 0.88, rnd);
  addMechClick(out, 0.185, 1.00, 1.03, rnd);
  addMechClick(out, 0.206, 0.26, 1.32, rnd);
  emitMono('pump.wav', out, 0.62, { description: 'Shotgun fore-end pump: unlock and lock clicks', bus: 'Sfx' }, { inMs: 0.4, outMs: 30 });
}

function makeDry() {
  const n = Math.round(SR * 0.14);
  const out = arr(n);
  const rnd = mulberry32(0xD001);
  addMechClick(out, 0.004, 1.0, 1.34, rnd);
  for (let i = 0; i < Math.round(SR * 0.08); i++) {
    const t = i / SR;
    out[Math.round(SR * 0.006) + i] += Math.sin(TAU * 4200 * t) * Math.exp(-t / 0.018) * 0.22;
  }
  emitMono('dry.wav', out, 0.42, { description: 'Empty chamber trigger click', bus: 'Sfx' }, { inMs: 0.3, outMs: 20 });
}

function makeReload() {
  const n = Math.round(SR * 0.48);
  const out = arr(n);
  const rnd = mulberry32(0x2E1D);
  const fn = Math.round(SR * 0.12);
  const slide = biquad(white(fn, rnd), 'bp', 1700, 0.8);
  for (let i = 0; i < fn; i++) {
    const u = i / fn;
    const j = Math.round(SR * 0.01) + i;
    if (j < n) out[j] += slide[i] * Math.sin(Math.PI * u) * 0.11;
  }
  addMechClick(out, 0.018, 0.62, 0.82, rnd);
  addMechClick(out, 0.100, 0.96, 1.05, rnd);
  addMechClick(out, 0.121, 0.28, 1.32, rnd);
  addMechClick(out, 0.245, 0.50, 1.18, rnd);
  emitMono('reload.wav', out, 0.56, { description: 'Fresh shells seated and action locked', bus: 'Sfx' }, { inMs: 0.4, outMs: 30 });
}

// ------------------------------------------------------------ impacts / water
function makeHit() {
  const n = Math.round(SR * 0.36);
  const out = arr(n);
  const rnd = mulberry32(0xB17E);
  const w = white(n, rnd);
  const low = biquad(w, 'lp', 900, 0.7);
  const mid = biquad(w, 'bp', 1900, 0.7);
  const rustle = biquad(w, 'hp', 3200, 0.7);
  let ph = 0;
  for (let i = 0; i < n; i++) {
    const t = i / SR;
    const f = 65 + 95 * Math.exp(-t / 0.035);
    ph += TAU * f / SR;
    let s = Math.sin(ph) * Math.exp(-t / 0.055) * 0.95;
    s += low[i] * Math.exp(-t / 0.035) * 0.85;
    s += mid[i] * Math.exp(-t / 0.018) * 0.55;
    s += rustle[i] * (1 - Math.exp(-t / 0.012)) * Math.exp(-t / 0.085) * 0.18 * (0.7 + 0.3 * Math.sin(TAU * 44 * t));
    out[i] = s;
  }
  emitMono('hit.wav', out, 0.86, { description: 'Feathery body impact of a hit duck', bus: 'Sfx' }, { inMs: 0.4, outMs: 30 });
}

function makeThud() {
  const n = Math.round(SR * 0.30);
  const out = arr(n);
  const rnd = mulberry32(0x7A0D);
  const w = white(n, rnd);
  const low = biquad(w, 'lp', 420, 0.7);
  const rustle = biquad(w, 'hp', 2800, 0.7);
  let ph = 0;
  for (let i = 0; i < n; i++) {
    const t = i / SR;
    const f = 45 + 60 * Math.exp(-t / 0.045);
    ph += TAU * f / SR;
    let s = Math.sin(ph) * Math.exp(-t / 0.075) * 0.9;
    s += low[i] * Math.exp(-t / 0.055) * 0.5;
    s += rustle[i] * (1 - Math.exp(-t / 0.015)) * Math.exp(-t / 0.07) * 0.12;
    out[i] = s;
  }
  emitMono('thud.wav', out, 0.62, { description: 'Muffled landing on the bank', bus: 'Sfx' }, { inMs: 0.4, outMs: 30 });
}

function makeSplash() {
  const n = Math.round(SR * 1.15);
  const out = arr(n);
  const rnd = mulberry32(0x5A1A);
  const w = white(n, rnd);
  const low = biquad(w, 'lp', 520, 0.7);
  const bodyNoise = arr(n);
  // Time-varying low-pass for the main splash wash (bright start, dull tail).
  let y = 0;
  for (let i = 0; i < n; i++) {
    const t = i / SR;
    const fc = 6000 * Math.exp(-t / 0.22) + 480;
    const a = 1 - Math.exp(-TAU * fc / SR);
    y += a * (w[i] - y);
    bodyNoise[i] = y;
  }
  let ph = 0;
  for (let i = 0; i < n; i++) {
    const t = i / SR;
    const f = 70 + 130 * Math.exp(-t / 0.05);
    ph += TAU * f / SR;
    let s = Math.sin(ph) * Math.exp(-t / 0.06) * 0.65;
    s += low[i] * Math.exp(-t / 0.055) * 0.55;
    s += bodyNoise[i] * (1 - Math.exp(-t / 0.007)) * Math.exp(-t / 0.19) * 0.85;
    out[i] = s;
  }
  // Rising bubbles.
  const bubbles = 13;
  for (let b = 0; b < bubbles; b++) {
    const start = 0.015 + rnd() * 0.36;
    const dur = 0.02 + rnd() * 0.045;
    const f0 = 480 + rnd() * 900;
    const amp = 0.06 + rnd() * 0.13;
    const m = Math.round(dur * SR), s0 = Math.round(start * SR);
    let bp = 0;
    for (let i = 0; i < m; i++) {
      const u = i / m;
      const f = f0 * (1 + 0.7 * u);
      bp += TAU * f / SR;
      const env = Math.sin(Math.PI * u) * (1 - 0.3 * u);
      const j = s0 + i;
      if (j < n) out[j] += Math.sin(bp) * env * amp;
    }
  }
  // Droplet patter falling back onto the pond.
  const drops = 22;
  for (let d = 0; d < drops; d++) {
    const start = 0.12 + Math.pow(rnd(), 0.8) * 0.72;
    const dur = 0.012 + rnd() * 0.02;
    const f0 = 1400 + rnd() * 900;
    const amp = (0.04 + rnd() * 0.11) * Math.exp(-start / 0.55);
    const m = Math.round(dur * SR), s0 = Math.round(start * SR);
    let bp = 0;
    for (let i = 0; i < m; i++) {
      const u = i / m;
      bp += TAU * (f0 * (1 + 0.25 * u)) / SR;
      const env = Math.exp(-u * 4.5);
      const j = s0 + i;
      if (j < n) out[j] += Math.sin(bp) * env * amp;
    }
  }
  emitMono('splash.wav', out, 0.72, { description: 'Pond splash with bubbles and falling droplets', bus: 'Sfx' }, { inMs: 1.0, outMs: 120 });
}

// ------------------------------------------------------------ ducks
function makeQuacks() {
  // Single hen call.
  {
    const out = arr(Math.round(SR * 0.34));
    const rnd = mulberry32(0x0A11);
    addQuackBurst(out, 0.008, 0.24, 378, 1.0, rnd, 0.10);
    emitMono('quack_a.wav', out, 0.52, { description: 'Mallard single quack', bus: 'Sfx' }, { inMs: 0.8, outMs: 30 });
  }
  // Double call: "quack-quack".
  {
    const out = arr(Math.round(SR * 0.56));
    const rnd = mulberry32(0x0A22);
    addQuackBurst(out, 0.008, 0.19, 415, 0.95, rnd, 0.10);
    addQuackBurst(out, 0.218, 0.235, 386, 1.0, rnd, 0.12);
    emitMono('quack_b.wav', out, 0.52, { description: 'Mallard double quack', bus: 'Sfx' }, { inMs: 0.8, outMs: 40 });
  }
  // Lower, raspier drake-like call.
  {
    const out = arr(Math.round(SR * 0.44));
    const rnd = mulberry32(0x0A33);
    addQuackBurst(out, 0.008, 0.33, 305, 1.0, rnd, 0.20);
    emitMono('quack_c.wav', out, 0.50, { description: 'Lower raspy drake call', bus: 'Sfx' }, { inMs: 0.8, outMs: 40 });
  }
}

function makeGoldenHit() {
  const out = arr(Math.round(SR * 1.30));
  const notes = [[0.000, 987.77, 0.9, 0.70, 0.20], [0.052, 1318.51, 0.9, 0.62, 0.20], [0.104, 1661.22, 0.9, 0.55, 0.21], [0.165, 1975.53, 1.05, 0.60, 0.24]];
  for (const [t, f, dur, g, tau] of notes) addBell(out, t, f, dur, g, { tau });
  addEcho(out, [95, 190], [0.18, 0.08], 5200);
  emitMono('golden_hit.wav', out, 0.56, { description: 'Bright chime sparkle for bagging a golden duck', bus: 'Sfx' }, { inMs: 1.0, outMs: 160 });
}

// ------------------------------------------------------------ stingers
function makeWaveStart() {
  const out = arr(Math.round(SR * 1.85));
  addBrass(out, 0.00, 0.42, 196.00, 0.80, { bright: 0.85, attack: 0.055, release: 0.18 });
  addBrass(out, 0.00, 0.42, 98.00, 0.35, { bright: 0.6, attack: 0.065, release: 0.18 });
  addBrass(out, 0.43, 0.86, 261.63, 0.88, { bright: 1.0, attack: 0.05, release: 0.30 });
  addBrass(out, 0.43, 0.86, 130.81, 0.36, { bright: 0.65, attack: 0.06, release: 0.30 });
  addEcho(out, [130, 265, 410], [0.22, 0.11, 0.05], 1400);
  emitMono('wave_start.wav', out, 0.60, { description: 'Warm two-note hunting horn announcing a wave', bus: 'Music' }, { inMs: 2, outMs: 220 });
}

function makeWaveClear() {
  const out = arr(Math.round(SR * 1.45));
  const seq = [[0.00, 523.25, 0.8, 0.62], [0.105, 659.25, 0.8, 0.60], [0.21, 783.99, 0.85, 0.58], [0.335, 1046.50, 1.05, 0.66]];
  for (const [t, f, dur, g] of seq) addBell(out, t, f, dur, g, { tau: 0.24 });
  // Soft warm chord underneath the last note.
  addBell(out, 0.335, 523.25, 1.0, 0.20, { tau: 0.30 });
  addBell(out, 0.335, 659.25, 1.0, 0.18, { tau: 0.30 });
  addEcho(out, [150, 300], [0.20, 0.09], 4200);
  emitMono('wave_clear.wav', out, 0.56, { description: 'Rising bell arpeggio when the wave quota is met', bus: 'Music' }, { inMs: 1.5, outMs: 180 });
}

function makeVictory() {
  const out = arr(Math.round(SR * 4.9));
  const fanfare = [
    [0.00, 0.15, 293.66, 0.72, 0.80], [0.17, 0.15, 293.66, 0.78, 0.82],
    [0.34, 0.15, 293.66, 0.84, 0.85], [0.52, 0.53, 440.00, 1.00, 1.35],
    [1.10, 0.19, 369.99, 0.82, 1.20], [1.31, 0.19, 440.00, 0.88, 1.35],
    [1.52, 1.48, 587.33, 1.00, 1.60]
  ];
  for (const [t, dur, f, g, bright] of fanfare) addBrass(out, t, dur, f, g, { bright, attack: 0.028, release: 0.24 });
  // Held major chord under the final note.
  addBrass(out, 1.56, 2.28, 293.66, 0.36, { bright: 1.05, attack: 0.06, release: 0.55, vibrato: 0.004 });
  addBrass(out, 1.56, 2.28, 369.99, 0.32, { bright: 1.05, attack: 0.06, release: 0.55, vibrato: 0.004 });
  addBrass(out, 1.56, 2.28, 440.00, 0.32, { bright: 1.10, attack: 0.06, release: 0.55, vibrato: 0.004 });
  addBrass(out, 1.56, 2.28, 146.83, 0.30, { bright: 0.70, attack: 0.07, release: 0.55 });
  addTimpani(out, 0.52, 92, 0.34);
  addTimpani(out, 1.52, 98, 0.46);
  addTimpani(out, 1.58, 65.4, 0.28);
  // Victory sparkle above the chord.
  const sparkle = [[1.56, 1174.66], [1.64, 1479.98], [1.72, 1760.00], [1.80, 2349.32]];
  for (const [t, f] of sparkle) addBell(out, t, f, 0.9, 0.15, { tau: 0.28 });
  addEcho(out, [150, 310, 480], [0.20, 0.10, 0.05], 1800);
  emitMono('victory.wav', out, 0.82, { description: 'Triumphant brass fanfare for completing every wave', bus: 'Music' }, { inMs: 2, outMs: 420 });
}

function makeGameOver() {
  const out = arr(Math.round(SR * 3.7));
  const notes = [
    [0.00, 0.46, 293.66, 0.76], [0.52, 0.46, 261.63, 0.76],
    [1.04, 0.50, 233.08, 0.78], [1.60, 1.35, 220.00, 0.88]
  ];
  for (const [t, dur, f, g] of notes) addBrass(out, t, dur, f, g, { bright: 0.68, attack: 0.055, release: 0.30, vibrato: 0.004 });
  addBrass(out, 1.62, 1.35, 110.00, 0.42, { bright: 0.6, attack: 0.07, release: 0.42 });
  addTimpani(out, 1.60, 73.4, 0.32);
  addEcho(out, [170, 350, 540], [0.22, 0.11, 0.05], 1100);
  emitMono('game_over.wav', out, 0.62, { description: 'Somber descending horn phrase for a failed hunt', bus: 'Music' }, { inMs: 2, outMs: 420 });
}

// ------------------------------------------------------------ interface
function makeUi() {
  {
    const n = Math.round(SR * 0.065);
    const out = arr(n);
    const rnd = mulberry32(0x1111);
    const tick = biquad(white(n, rnd), 'hp', 3500, 0.7);
    for (let i = 0; i < n; i++) {
      const t = i / SR;
      let s = Math.sin(TAU * 1900 * t) * Math.exp(-t / 0.012) * 0.55;
      s += Math.sin(TAU * 2850 * t) * Math.exp(-t / 0.008) * 0.26;
      s += tick[i] * Math.exp(-t / 0.003) * 0.28;
      out[i] = s * (1 - Math.exp(-t / 0.0005));
    }
    emitMono('ui_move.wav', out, 0.22, { description: 'Soft focus tick used while navigating menus', bus: 'Ui' }, { inMs: 0.3, outMs: 12 });
  }
  {
    const n = Math.round(SR * 0.15);
    const out = arr(n);
    const rnd = mulberry32(0x2222);
    const tick = biquad(white(n, rnd), 'hp', 3000, 0.7);
    let ph = 0;
    for (let i = 0; i < n; i++) {
      const t = i / SR;
      const f = 660 + 240 * (1 - Math.exp(-t / 0.035));
      ph += TAU * f / SR;
      let s = Math.sin(TAU * 1850 * t) * Math.exp(-t / 0.008) * 0.30;
      s += tick[i] * Math.exp(-t / 0.003) * 0.22;
      s += Math.sin(ph) * Math.exp(-t / 0.036) * 0.55;
      out[i] = s * (1 - Math.exp(-t / 0.0006));
    }
    emitMono('ui_change.wav', out, 0.30, { description: 'Tiny blip when toggling an option or moving a slider', bus: 'Ui' }, { inMs: 0.3, outMs: 20 });
  }
  {
    const out = arr(Math.round(SR * 0.36));
    addBell(out, 0.002, 783.99, 0.24, 0.70, { tau: 0.075, partials: [[1, 1, 1], [2, 0.25, 0.7], [3, 0.10, 0.5]] });
    addBell(out, 0.058, 1046.50, 0.28, 0.56, { tau: 0.085, partials: [[1, 1, 1], [2, 0.25, 0.7], [3, 0.10, 0.5]] });
    emitMono('ui_accept.wav', out, 0.34, { description: 'Warm two-note confirmation chime', bus: 'Ui' }, { inMs: 0.6, outMs: 60 });
  }
  {
    const out = arr(Math.round(SR * 0.34));
    addBell(out, 0.002, 440.00, 0.20, 0.62, { tau: 0.075, partials: [[1, 1, 1], [2, 0.22, 0.7], [3, 0.08, 0.5]] });
    addBell(out, 0.058, 349.23, 0.25, 0.50, { tau: 0.090, partials: [[1, 1, 1], [2, 0.22, 0.7], [3, 0.08, 0.5]] });
    const lp = biquad(out, 'lp', 2600, 0.7);
    emitMono('ui_back.wav', lp, 0.28, { description: 'Lower two-note chime for going back or cancelling', bus: 'Ui' }, { inMs: 0.6, outMs: 60 });
  }
}

// ------------------------------------------------------------ ambience loop
function makeAmbience() {
  const seconds = 24;
  const N = SR * seconds;
  const F = Math.round(SR * 2.0);
  const M = N + F;
  const L = arr(N), R = arr(N);
  const rnd = mulberry32(0xA11CE5);

  // Crossfaded noise bed: seamless by construction over the N-sample loop.
  function addNoiseBed(type, freq, q, gain, modCycles, modDepth, modPhase) {
    for (let ch = 0; ch < 2; ch++) {
      const raw = white(M, rnd);
      const filt = biquad(raw, type, freq, q);
      const dst = ch === 0 ? L : R;
      const ph = modPhase + ch * 0.9;
      for (let i = 0; i < N; i++) {
        let v = i < F ? filt[i] * (i / F) + filt[N + i] * (1 - i / F) : filt[i];
        const mod = 1 + modDepth * Math.sin(TAU * modCycles * (i / N) + ph) +
          0.35 * modDepth * Math.sin(TAU * (modCycles * 2 + 1) * (i / N) + ph * 1.7);
        dst[i] += v * gain * mod;
      }
    }
  }
  addNoiseBed('lp', 210, 0.6, 0.50, 2, 0.30, 0.4);
  addNoiseBed('bp', 620, 0.6, 0.16, 3, 0.40, 1.3);
  addNoiseBed('bp', 2300, 0.5, 0.035, 5, 0.45, 2.1);
  addNoiseBed('lp', 3400, 0.7, 0.030, 4, 0.50, 0.2);

  // Gentle water laps against the dock and shoreline.
  const laps = [
    [1.15, -0.45, 1.00], [4.65, 0.30, 0.78], [8.05, -0.12, 0.92], [11.35, 0.50, 0.68],
    [14.85, -0.35, 0.95], [18.25, 0.22, 0.80], [21.65, 0.42, 0.74]
  ];
  for (let li = 0; li < laps.length; li++) {
    const [t0, pan, amp] = laps[li];
    const dur = 2.3 + rnd() * 0.5;
    const n = Math.round(dur * SR);
    const w = white(n, rnd);
    const wash = biquad(w, 'bp', 820 + rnd() * 240, 0.55);
    const hiss = biquad(w, 'bp', 2600, 0.6);
    const swell = biquad(w, 'lp', 240, 0.7);
    const att = 0.35 + rnd() * 0.2;
    const dec = 0.75 + rnd() * 0.35;
    const ang = (pan + 1) * Math.PI * 0.25;
    const gl = Math.cos(ang), gr = Math.sin(ang);
    const start = Math.round(t0 * SR);
    for (let i = 0; i < n; i++) {
      const t = i / SR;
      let env = t < att ? Math.pow(smooth(t / att), 1.4) : Math.exp(-(t - att) / dec);
      env *= smooth((dur - t) / 0.25);
      const wobble = 0.82 + 0.18 * Math.sin(TAU * (0.9 + 0.25 * (li % 3)) * t + li);
      const s = (wash[i] * 0.55 + hiss[i] * 0.16 + swell[i] * 0.55) * env * wobble * amp;
      L[(start + i) % N] += s * gl;
      R[(start + i) % N] += s * gr;
    }
    // Tiny gurgling bubbles inside each lap.
    const bubbles = 4 + Math.floor(rnd() * 4);
    for (let b = 0; b < bubbles; b++) {
      const bt = t0 + 0.25 + rnd() * 0.9;
      const bd = 0.025 + rnd() * 0.035;
      const f0 = 260 + rnd() * 380;
      const ba = amp * (0.006 + rnd() * 0.010);
      const bn = Math.round(bd * SR), bs = Math.round(bt * SR);
      let bp = 0;
      for (let i = 0; i < bn; i++) {
        const u = i / bn;
        bp += TAU * f0 * (1 + 0.8 * u) / SR;
        const s = Math.sin(bp) * Math.sin(Math.PI * u) * ba;
        L[(bs + i) % N] += s * gl;
        R[(bs + i) % N] += s * gr;
      }
    }
  }

  // Distant songbirds: sparse, quiet phrases that wrap around the loop.
  function chirp(t0, f0, f1, dur, gain, pan) {
    const n = Math.round(dur * SR);
    const ang = (pan + 1) * Math.PI * 0.25;
    const gl = Math.cos(ang), gr = Math.sin(ang);
    let ph = 0;
    const start = Math.round(t0 * SR);
    for (let i = 0; i < n; i++) {
      const u = i / n;
      const f = (f0 + (f1 - f0) * u) * (1 + 0.02 * Math.sin(TAU * 34 * u * dur));
      ph += TAU * f / SR;
      const s = Math.sin(ph) * Math.pow(Math.sin(Math.PI * u), 1.6) * gain;
      L[(start + i) % N] += s * gl;
      R[(start + i) % N] += s * gr;
    }
  }
  function phrase(t0, pan, base, notes) {
    let t = t0;
    for (const [df, dur, gap, g] of notes) {
      chirp(t, base * df, base * df * 1.28, dur, g, pan);
      chirp(t + 0.14, base * df, base * df * 1.28, dur, g * 0.30, pan);
      t += dur + gap;
    }
  }
  phrase(3.4, -0.55, 3300, [[1.0, 0.075, 0.055, 0.042], [1.12, 0.065, 0.045, 0.035], [1.28, 0.085, 0.0, 0.038]]);
  phrase(11.1, 0.60, 3900, [[1.0, 0.060, 0.050, 0.032], [0.90, 0.080, 0.0, 0.034]]);
  phrase(19.3, 0.15, 3000, [[1.0, 0.080, 0.060, 0.040], [1.10, 0.070, 0.055, 0.034], [0.97, 0.075, 0.0, 0.036]]);

  // Normalise the bed to a gentle RMS with plenty of headroom.
  let peak = 0, sum = 0;
  for (let i = 0; i < N; i++) {
    peak = Math.max(peak, Math.abs(L[i]), Math.abs(R[i]));
    sum += L[i] * L[i] + R[i] * R[i];
  }
  const rms = Math.sqrt(sum / (2 * N));
  const targetRms = 0.070;
  const maxPeak = 0.42;
  let scale = Math.min(targetRms / rms, maxPeak / peak);
  for (let i = 0; i < N; i++) { L[i] *= scale; R[i] *= scale; }
  writeWavFile('ambience.wav', [L, R], { description: 'Seamless 24-second pond ambience: breeze, water laps and distant birds', bus: 'Music', loop: true, dither: true });
}

// ------------------------------------------------------------ build all
makeShot();
makePump();
makeDry();
makeReload();
makeHit();
makeThud();
makeSplash();
makeQuacks();
makeGoldenHit();
makeWaveStart();
makeWaveClear();
makeVictory();
makeGameOver();
makeUi();
makeAmbience();

writeFileSync(path.join(OUT, 'manifest.json'), JSON.stringify({
  generator: 'tools/generate_audio.mjs',
  sampleRate: SR,
  format: '16-bit PCM WAV',
  sounds: manifest
}, null, 2) + '\n');

console.log('Generated ' + manifest.length + ' sounds in assets/audio:');
for (const m of manifest) {
  console.log('  ' + m.file.padEnd(18) + String(m.durationSeconds).padStart(6) + 's  ch=' + m.channels +
    '  peak=' + m.peak.toFixed(2) + '  rms=' + m.rms.toFixed(3) + '  ' + m.description);
}
