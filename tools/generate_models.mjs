// Generates binary LMF1 hero meshes consumed by src/asset_loader.cpp.
// v2: smooth surface normals, per-vertex plumage/material gradients and
// layered feathers. Run: node tools/generate_models.mjs
import fs from 'node:fs';
import path from 'node:path';
import { fileURLToPath } from 'node:url';

const root = path.resolve(path.dirname(fileURLToPath(import.meta.url)), '..');
const outDir = path.join(root, 'assets', 'models');
fs.mkdirSync(outDir, { recursive: true });
const TAU = Math.PI * 2, PI = Math.PI;
const clamp = (v, a = 0, b = 1) => Math.max(a, Math.min(b, v));
const smooth = (a, b, x) => { const t = clamp((x - a) / (b - a)); return t * t * (3 - 2 * t); };
const mix = (a, b, t) => { const k = clamp(t); return [a[0] + (b[0] - a[0]) * k, a[1] + (b[1] - a[1]) * k, a[2] + (b[2] - a[2]) * k, (a[3] ?? 1) + ((b[3] ?? 1) - (a[3] ?? 1)) * k]; };
const scale = (c, s) => [c[0] * s, c[1] * s, c[2] * s, c[3] ?? 1];
const add = (a, b) => a.map((v, i) => v + b[i]);
const sub = (a, b) => a.map((v, i) => v - b[i]);
const mul = (a, s) => a.map(v => v * s);
const dot = (a, b) => a[0] * b[0] + a[1] * b[1] + a[2] * b[2];
const cross = (a, b) => [a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]];
const norm = a => { const l = Math.hypot(...a); return l > 1e-8 ? a.map(v => v / l) : [0, 1, 0]; };

class Builder {
  constructor() { this.v = []; this.i = []; }
  pushVertex(p, n, c) { const id = this.v.length / 10; this.v.push(p[0], p[1], p[2], n[0], n[1], n[2], c[0], c[1], c[2], c[3] ?? 1); return id; }
  triangle(a, b, c, col) {
    const n = cross(sub(b, a), sub(c, a)); const len = Math.hypot(...n); if (len <= 1e-7) return;
    const nn = mul(n, 1 / len), ca = Array.isArray(col[0]) ? col[0] : col;
    const cb = Array.isArray(col[0]) ? col[1] : col, cc = Array.isArray(col[0]) ? col[2] : col;
    const i0 = this.pushVertex(a, nn, ca), i1 = this.pushVertex(b, nn, cb), i2 = this.pushVertex(c, nn, cc);
    this.i.push(i0, i1, i2);
  }
  quad(a, b, c, d, col) { this.triangle(a, b, c, col); this.triangle(a, c, d, col); }
  smoothTriangle(p0, n0, c0, p1, n1, c1, p2, n2, c2, hint = null) {
    let g = cross(sub(p1, p0), sub(p2, p0));
    if (Math.hypot(...g) <= 1e-8) return;
    const ref = hint || add(add(n0, n1), n2);
    if (dot(g, ref) < 0) { [p1, p2] = [p2, p1]; [n1, n2] = [n2, n1]; [c1, c2] = [c2, c1]; }
    const i0 = this.pushVertex(p0, n0, c0), i1 = this.pushVertex(p1, n1, c1), i2 = this.pushVertex(p2, n2, c2);
    this.i.push(i0, i1, i2);
  }
  box(c, h, col) {
    const [x, y, z] = c, [a, b, d] = h;
    this.quad([x-a,y-b,z+d],[x+a,y-b,z+d],[x+a,y+b,z+d],[x-a,y+b,z+d],col);
    this.quad([x+a,y-b,z-d],[x-a,y-b,z-d],[x-a,y+b,z-d],[x+a,y+b,z-d],col);
    this.quad([x+a,y-b,z+d],[x+a,y-b,z-d],[x+a,y+b,z-d],[x+a,y+b,z+d],col);
    this.quad([x-a,y-b,z-d],[x-a,y-b,z+d],[x-a,y+b,z+d],[x-a,y+b,z-d],col);
    this.quad([x-a,y+b,z+d],[x+a,y+b,z+d],[x+a,y+b,z-d],[x-a,y+b,z-d],col);
    this.quad([x-a,y-b,z-d],[x+a,y-b,z-d],[x+a,y-b,z+d],[x-a,y-b,z+d],col);
  }
  bounds(x0,y0,z0,x1,y1,z1,col) { this.box([(x0+x1)/2,(y0+y1)/2,(z0+z1)/2],[(x1-x0)/2,(y1-y0)/2,(z1-z0)/2],col); }
  // Smooth closed ellipsoid with shared indices, analytic normals and vertex paint.
  ellipsoid(c, r, latSeg, lonSeg, colFn, rotY = 0) {
    const cf = typeof colFn === 'function' ? colFn : () => colFn;
    const co = Math.cos(rotY), si = Math.sin(rotY), base = this.v.length / 10;
    for (let la = 0; la <= latSeg; la++) {
      const phi = -PI / 2 + PI * la / latSeg, cp = Math.cos(phi), sp = Math.sin(phi);
      for (let lo = 0; lo <= lonSeg; lo++) {
        const th = TAU * lo / lonSeg, ct = Math.cos(th), st = Math.sin(th);
        const lx = cp * ct * r[0], ly = sp * r[1], lz = cp * st * r[2];
        const p = [c[0] + lx * co - lz * si, c[1] + ly, c[2] + lx * si + lz * co];
        let n = norm([cp * ct / r[0], sp / r[1], cp * st / r[2]]);
        n = [n[0] * co - n[2] * si, n[1], n[0] * si + n[2] * co];
        this.pushVertex(p, n, cf(p, n));
      }
    }
    const stride = lonSeg + 1;
    for (let la = 0; la < latSeg; la++) for (let lo = 0; lo < lonSeg; lo++) {
      const i0 = base + la * stride + lo, i1 = i0 + 1, i3 = i0 + stride, i2 = i3 + 1;
      this.i.push(i0, i3, i2, i0, i2, i1);
    }
  }
  // Smooth tapered tube along +Z. The radial colour callback receives (p,t).
  cylinderZ(cx, cy, z0, z1, r0, r1, seg, sideFn, capColor, frontCap = true, frontOnly = true) {
    const side = typeof sideFn === 'function' ? sideFn : () => sideFn;
    const base = this.v.length / 10, rows = frontOnly ? 2 : 6;
    for (let row = 0; row < rows; row++) {
      const t = row / (rows - 1), z = z0 + (z1 - z0) * t;
      const r = r0 + (r1 - r0) * t;
      for (let j = 0; j <= seg; j++) {
        const a = TAU * j / seg, ca = Math.cos(a), sa = Math.sin(a);
        const p = [cx + ca * r, cy + sa * r, z];
        this.pushVertex(p, [ca, sa, 0], side(p, t));
      }
    }
    const stride = seg + 1;
    for (let row = 0; row < rows - 1; row++) for (let j = 0; j < seg; j++) {
      const i0 = base + row * stride + j, i1 = i0 + 1, i2 = i0 + stride + 1, i3 = i0 + stride;
      this.i.push(i0, i1, i2, i0, i2, i3);
    }
    if (frontCap) {
      const cap = this.pushVertex([cx, cy, z1], [0, 0, 1], capColor), first = this.v.length / 10;
      for (let j = 0; j <= seg; j++) {
        const a = TAU * j / seg, p = [cx + Math.cos(a) * r1, cy + Math.sin(a) * r1, z1];
        this.pushVertex(p, [0, 0, 1], capColor);
      }
      for (let j = 0; j < seg; j++) this.i.push(cap, first + j, first + j + 1);
    }
  }
  // Cambered asymmetric feather/leaf. Shared rings give smooth rounded vanes.
  blade(root, tip, width, thick, bend, colFn, seg = 8, sides = 6) {
    const f = sub(tip, root), hl = Math.hypot(f[0], f[2]) || 1;
    const side = [f[2] / hl, 0, -f[0] / hl], up = [0, 1, 0];
    const ring = [], norms = [], cols = [];
    for (let t = 0; t <= seg; t++) {
      const u = t / seg, env = Math.pow(Math.max(0, Math.sin(PI * u)), 0.58);
      const w = width * env * (1.0 - 0.24 * u), th = thick * (0.32 + 0.68 * env);
      const center = [root[0] + f[0] * u, root[1] + f[1] * u + bend * Math.sin(PI * u), root[2] + f[2] * u];
      const rr = [], nn = [], cc = [];
      for (let j = 0; j <= sides; j++) {
        const a = TAU * j / sides, ca = Math.cos(a), sa = Math.sin(a);
        const p = [center[0] + side[0] * ca * w, center[1] + sa * th, center[2] + side[2] * ca * w];
        rr.push(p); nn.push(norm([side[0] * ca * th, sa * w, side[2] * ca * th]));
        cc.push(typeof colFn === 'function' ? colFn(p, u, ca, sa) : colFn);
      }
      ring.push(rr); norms.push(nn); cols.push(cc);
    }
    for (let t = 0; t < seg; t++) for (let j = 0; j < sides; j++) {
      const hint = norm(add(add(norms[t][j], norms[t][j+1]), add(norms[t+1][j], norms[t+1][j+1])));
      this.smoothTriangle(ring[t][j], norms[t][j], cols[t][j], ring[t+1][j], norms[t+1][j], cols[t+1][j], ring[t+1][j+1], norms[t+1][j+1], cols[t+1][j+1], hint);
      this.smoothTriangle(ring[t][j], norms[t][j], cols[t][j], ring[t+1][j+1], norms[t+1][j+1], cols[t+1][j+1], ring[t][j+1], norms[t][j+1], cols[t][j+1], hint);
    }
  }
}

const types = [
  { name:'mallard', body:[.43,.295,.175,1], breast:[.68,.49,.30,1], head:[.025,.32,.145,1], sheen:[.04,.62,.32,1], beak:[.94,.65,.12,1], wing:[.34,.25,.17,1], wingLight:[.72,.58,.39,1], patch:[.07,.25,.78,1], patchEdge:[.90,.91,.83,1], tail:[.13,.105,.085,1], hi:[.94,.90,.78,1], collar:[.94,.91,.82,1], cheek:null, crest:0.0, pattern:1.0 },
  { name:'teal', body:[.29,.385,.41,1], breast:[.55,.31,.20,1], head:[.47,.105,.075,1], sheen:[.95,.36,.17,1], beak:[.065,.075,.085,1], wing:[.27,.35,.40,1], wingLight:[.62,.67,.64,1], patch:[.04,.59,.57,1], patchEdge:[.88,.87,.77,1], tail:[.095,.115,.13,1], hi:[.86,.82,.72,1], collar:null, cheek:[.92,.87,.70,1], crest:1.0, pattern:1.25 },
  { name:'golden', body:[.86,.53,.085,1], breast:[.98,.76,.24,1], head:[.99,.76,.19,1], sheen:[1,.93,.55,1], beak:[.96,.32,.055,1], wing:[.72,.36,.045,1], wingLight:[1,.82,.36,1], patch:[1,.91,.48,1], patchEdge:[1,.98,.78,1], tail:[.48,.25,.025,1], hi:[1,.94,.66,1], collar:null, cheek:[1,.92,.51,1], crest:0.48, pattern:0.8 }
];

function bodyPaint(s, p) {
  const ax = Math.abs(p[0]);
  const pattern = .5 + .5 * Math.sin(p[2] * 61 + p[1] * 118 + Math.sin(p[0] * 31) * 1.7);
  const fine = .5 + .5 * Math.sin(p[2] * 133 - p[1] * 74 + p[0] * 46);
  const top = smooth(-.04, .24, p[1]);
  let c = mix(s.body, s.hi, .08 + .13 * top * pattern * s.pattern);
  const breast = smooth(.13, .48, p[2]) * (1 - smooth(.05, .27, p[1]));
  c = mix(c, s.breast, breast * (.84 + .12 * pattern));
  const belly = smooth(-.02, -.22, p[1]);
  c = mix(c, mix(s.body, s.breast, .52), belly * .68);
  const back = top * (1 - smooth(-.28, .10, p[2]));
  const streak = smooth(.34, .9, .5 + .5 * Math.sin(p[1] * 112 + p[2] * 26 + Math.sin(p[0] * 25) * 1.9));
  c = mix(c, mix(s.body, s.tail, .50), back * (.20 + .24 * streak));
  const flank = smooth(.20, .31, ax) * smooth(-.25, -.08, p[2]) * (1 - smooth(.18, .34, p[2]));
  c = mix(c, mix(s.body, s.hi, .30 + .26 * pattern), flank * .72);
  const tailT = smooth(-.16, -.62, p[2]);
  c = mix(c, s.tail, tailT * .82);
  const weave = .5 + .5 * Math.sin(p[2] * 86 + p[0] * 34) * Math.sin(p[1] * 67);
  c = scale(c, .94 + .11 * weave + .025 * fine);
  return c;
}

function headPaint(s, p) {
  const sheen = smooth(-.1, .5, p[1] - .34) * (.65 + .35 * Math.cos(p[2] * 13));
  const crown = smooth(.46, .57, p[1]);
  let c = mix(s.head, s.sheen, sheen * .40 + .08 * s.pattern);
  c = mix(c, mix(s.head, s.tail, .5), crown * .42);
  const grain = .5 + .5 * Math.sin(p[2] * 174 + p[1] * 150 + p[0] * 64);
  return scale(c, .93 + .11 * grain);
}

function makeBody(s) {
  const b = new Builder();
  const eye = [.006, .009, .011, 1], iris = [.66, .40, .07, 1], glint = [1, .96, .78, 1];
  // Sculpted torso with pigment gradients: breast, belly, flank, back and tail.
  b.ellipsoid([0,0,0],[.405,.315,.710],18,28,p=>bodyPaint(s,p));
  for (const sx of [-1,1]) {
    // Folded wing with layered scapulars and a wing-light edge.
    b.ellipsoid([sx*.300,.073,-.045],[.118,.190,.500],12,22,(p,n)=>{
      const row = .5 + .5 * Math.sin(p[2] * 57 + p[1] * 66 + sx * 1.1);
      const ridge = .5 + .5 * Math.sin(p[2] * 154 + p[1] * 43);
      let c = mix(s.wing, s.wingLight, .14 + .21 * row + .08 * (p[1] + .1));
      c = scale(c, .90 + .16 * ridge);
      if (p[2] < -.36) c = mix(c, s.tail, smooth(-.36,-.52,p[2]) * .72);
      return c;
    });
    for (let k = 0; k < 6; k++) {
      const z = -.29 + k * .105, x = sx * (.224 + .010 * Math.sin(k * 1.4));
      b.ellipsoid([x,.225-.012*k,z],[.060,.042,.225],8,14,(p,t)=>{
        const streak = .5 + .5 * Math.sin(p[2] * 95 + p[0] * 44 + k);
        let c = mix(s.body, s.wingLight, .25 + .20 * streak);
        c = mix(c, s.tail, smooth(-.30,-.48,p[2]) * .45);
        return scale(c, .93 + .11 * streak);
      }, sx * .07);
    }
    // Long blue/teal/gold speculum with bright upper and lower bars.
    b.ellipsoid([sx*.404,.008,-.215],[.024,.091,.208],10,20,(p,n)=>{
      const edge = 1 - smooth(.063,.087,Math.abs(p[1] - .005));
      const band = smooth(.32,.88,.5+.5*Math.sin((p[2]+.43)*54));
      let c = mix(s.patch, s.hi, .10 + .27 * band);
      c = mix(c, s.tail, smooth(.09,.18,Math.abs(p[1])) * .65);
      c = mix(c, s.patchEdge, edge * .95);
      return scale(c, .92 + .14 * band);
    });
    b.ellipsoid([sx*.391,.101,-.122],[.026,.028,.275],8,16,(p)=>{
      const t = .5 + .5 * Math.sin(p[2] * 78 + sx);
      return mix(s.patchEdge, s.hi, .25 + .35 * t);
    });
  }
  // Layered fan tail and curled drake feather.
  b.ellipsoid([0,.075,-.602],[.247,.111,.365],12,20,(p)=>{
    const lines = .5 + .5 * Math.sin(p[0] * 98 + p[1] * 22);
    let c = mix(s.tail, s.body, .20 * (1 - smooth(-.2,-.7,p[2])));
    c = mix(c, s.hi, .10 + .12 * lines);
    return scale(c, .91 + .13 * lines);
  });
  for (let k = 0; k < 7; k++) {
    const v = (k - 3) / 3, tip = [v * .27, .075 + .015 * Math.cos(v * PI), -1.13 - .10 * (1 - Math.abs(v))];
    b.blade([v * .105, .092, -.72], tip, .058, .024, .030, (p,t)=>{
      const line = .5+.5*Math.sin((p[0]-v*.1)*88+p[2]*26);
      return mix(s.tail, s.hi, .13 + .28 * t + .11 * line);
    }, 6, 6);
  }
  b.ellipsoid([0,.225,-.815],[.070,.098,.145],10,16,p=>mix(s.tail, s.sheen, .26 * smooth(-.70,-.95,p[2])));
  b.blade([0,.265,-.73],[0,.345,-1.015],.062,.030,.055,(p,t)=>mix(s.tail,s.sheen,.22+.28*t),8,8);
  // Neck rises out of the breast into an independently painted head.
  b.ellipsoid([0,.158,.520],[.183,.280,.198],14,22,(p)=>{
    const t = smooth(.01,.25,p[1]);
    const feather = .5+.5*Math.sin((p[1]-.05)*105+p[2]*44);
    return mix(mix(s.breast,s.body,.25*feather), s.head, t*.98);
  });
  if (s.collar) {
    b.ellipsoid([0,.271,.688],[.191,.052,.073],10,24,(p)=>{
      const t = .5+.5*Math.sin(p[2]*125+p[0]*38);
      return mix(s.collar,s.tail,.06+.10*t);
    }, -.20);
  }
  b.ellipsoid([0,.351,.806],[.227,.217,.229],16,28,(p,n)=>headPaint(s,p));
  if (s.cheek) {
    for (const sx of [-1,1]) b.ellipsoid([sx*.189,.342,.909],[.042,.035,.075],8,14,(p)=>{
      const t=.5+.5*Math.sin(p[2]*160+p[1]*70); return mix(s.cheek,s.hi,.18+.25*t);
    }, sx*.15);
  }
  if (s.crest > 0.02) {
    for (let k = -1; k <= 1; k++) {
      const cr = s.crest;
      b.blade([k*.038,.493,.770],[k*.058,.475-.025*cr,.690-.235*cr],.054,.030,.032+.018*cr,(p,t)=>{
        const sheen = .5+.5*Math.sin(t*PI);
        return mix(mix(s.head,s.tail,.25),s.sheen,.22+.24*sheen+.12*t);
      },7,7);
    }
  }
  // Bill: upper/lower mandibles, nostrils and a shaded nail at the tip.
  b.ellipsoid([0,.305,1.022],[.116,.045,.235],12,22,(p,n)=>{
    const tip = smooth(1.10,1.25,p[2]), ridge = smooth(.70,.98,n[1]);
    let c = mix(s.beak, mix(s.beak,s.tail,.55), tip*.62);
    c = mix(c, mix(s.beak,s.hi,.44), ridge*.55);
    const pox = Math.sin(p[2]*36 + Math.abs(p[0])*50);
    return scale(c, .94 + .09*pox);
  });
  b.ellipsoid([0,.262,1.015],[.091,.026,.207],10,18,(p)=>mix(mix(s.beak,s.tail,.40),s.body,.12));
  b.ellipsoid([0,.330,1.216],[.038,.020,.047],8,12,p=>mix(mix(s.beak,s.tail,.48),s.hi,.16));
  for (const sx of [-1,1]) {
    b.ellipsoid([sx*.049,.333,1.106],[.013,.009,.034],6,10,[.025,.022,.018,1],sx*.22);
    // Bronze iris ring, glossy eye and a pin-point reflection.
    b.ellipsoid([sx*.185,.391,.934],[.047,.047,.044],10,16,p=>mix(iris,s.tail,.25+.3*smooth(-.1,.1,p[2]-.934)));
    b.ellipsoid([sx*.207,.395,.935],[.036,.038,.035],10,16,(p)=>{
      const g=.35+.65*smooth(.92,.99,(p[2]-.90)/.07);
      return mix(eye,[.035,.075,.105,1],g*.25);
    });
    b.ellipsoid([sx*.235,.410,.947],[.0115,.0115,.010],7,10,glint);
  }
  return b;
}

function makeWing(s) {
  const b = new Builder();
  const dark = mix(s.tail,s.wing,.24), rootCol = mix(s.wing,s.body,.2);
  // Broad shoulder covert with a woven feather gradient.
  b.ellipsoid([.085,.020,.035],[.260,.072,.305],12,22,(p,n)=>{
    const row=.5+.5*Math.sin(p[2]*62+p[0]*27+p[1]*95);
    const fine=.5+.5*Math.sin(p[2]*135-p[0]*34);
    let c=mix(rootCol,s.wingLight,.15+.29*row+.10*smooth(.02,.25,p[0]));
    return scale(c,.90+.16*fine);
  }, -.10);
  // Seven secondaries create the broad inner wing.
  for (let i = 0; i < 7; i++) {
    const t=i/6, rz=.19-.060*i, rz2=-.255+.078*i;
    const tip=[.820-.055*t,.006-.012*t,rz2];
    b.blade([.205+.050*t,.027-.004*t,rz],tip,.077-.006*t,.024,.040+.008*t,(p,u,ca,sa)=>{
      const bar=.5+.5*Math.sin(p[2]*76+p[0]*22+i);
      let c=mix(mix(s.wing,dark,.09+.10*i/6),s.patch,.17+.16*bar);
      c=mix(c,s.patchEdge,.15*smooth(.80,1.0,u));
      return scale(c,.90+.16*bar);
    },8,6);
  }
  // Nine long primaries fan from the hand and taper to dark, sunlit tips.
  for (let i = 0; i < 9; i++) {
    const t=i/8, root=[.345+.026*i,.025-.0015*i,.235-.069*i];
    const tip=[1.255-.255*t,.006-.035*t,.330-.650*t];
    const base=mix(s.wing,dark,.22+.18*t);
    b.blade(root,tip,.086-.010*t,.022,.045-.012*t,(p,u,ca,sa)=>{
      const barb=.5+.5*Math.sin(p[2]*114-p[0]*35+i);
      let c=mix(base,s.wingLight,.10+.20*t+.34*smooth(.58,1.0,u));
      c=mix(c,dark,.28*smooth(.84,1.0,u));
      if (sa < -.15) c=mix(c,s.wingLight,.12);
      return scale(c,.91+.14*barb);
    },10,6);
  }
  // Greater coverts overlap the bases of both flight-feather groups.
  for (let i = 0; i < 8; i++) {
    const t=i/7;
    b.blade([.105+.040*t,.040-.002*i,.185-.059*i],[.700-.085*t,.028-.004*i,-.265+.076*i],.070,.025,.035,(p,u,ca,sa)=>{
      const wave=.5+.5*Math.sin(p[2]*84+p[0]*31+i*1.8);
      let c=mix(mix(s.hi,s.wingLight,.42),s.wing,.28+.16*wave);
      c=mix(c,s.patchEdge,.22*smooth(.76,1,u));
      return scale(c,.90+.16*wave);
    },8,6);
  }
  // Characteristic speculum panel: bright border, saturated centre, two bars.
  b.ellipsoid([.485,.062,-.015],[.235,.023,.126],10,20,(p,n)=>{
    const band=.5+.5*Math.sin((p[2]+.13)*57+p[0]*8);
    const rim=smooth(.085,.121,Math.abs(p[2]+.015));
    let c=mix(s.patch,s.hi,.09+.24*band);
    c=mix(c,s.patchEdge,rim*.96);
    if (s.name==='mallard' && Math.abs(p[2]+.015)<.016) c=mix(c,[.035,.045,.10,1],.88);
    return scale(c,.93+.12*band);
  }, -.12);
  for (const zz of [-.132,.102]) b.ellipsoid([.485,.084,zz],[.220,.016,.019],8,18,(p)=>{
    const wave=.5+.5*Math.sin(p[0]*68+p[2]*20); return mix(s.patchEdge,s.hi,.18+.25*wave);
  }, -.12);
  // Small alula feathers at the wrist finish the silhouette.
  for (let i=0;i<3;i++) b.blade([.18+.035*i,.050+i*.006,.16-.04*i],[.43+.04*i,.048+i*.005,.34-.075*i],.045,.019,.027,(p,u)=>{
    const w=.5+.5*Math.sin(p[2]*100+p[0]*25); return mix(s.wing,s.wingLight,.24+.35*u+.14*w);
  },7,6);
  return b;
}

function makeGun() {
  const b = new Builder();
  const wood=[.47,.225,.085,1], woodHi=[.72,.41,.16,1], woodDark=[.235,.095,.035,1], woodInk=[.14,.052,.022,1];
  const metal=[.20,.235,.265,1], metalHi=[.55,.61,.64,1], md=[.055,.064,.076,1], ink=[.022,.028,.035,1];
  const gold=[.94,.69,.25,1], goldHi=[1,.90,.55,1], brassDark=[.36,.22,.07,1], leather=[.18,.075,.045,1];
  const woodPaint=(p,base=wood,grain=1)=>{ const wave=.5+.5*Math.sin(p[2]*72+p[1]*110+Math.sin(p[0]*60)*1.6); const fine=.5+.5*Math.sin(p[2]*155-p[1]*62+p[0]*30); return scale(mix(mix(woodDark,base,.55+.3*wave),woodHi,.12*wave*grain),.88+.17*fine); };
  const steelPaint=(p,t=0)=>{ const band=.5+.5*Math.sin(p[2]*88+p[1]*24); const hi=smooth(.26,.54,p[1]); return mix(md,mix(metal,metalHi,.28+.30*hi),.42+.36*band); };
  // Leather butt pad with a stitched metal heel.
  b.ellipsoid([0,-.020,-.210],[.084,.094,.041],12,20,(p)=>{
    const rib=.5+.5*Math.sin(p[1]*190+p[2]*35);
    return scale(mix(woodDark,leather,.72+.15*rib),.87+.16*rib);
  },0);
  b.bounds(-.080,-.101,-.228,.080,.064,-.205,md);
  b.bounds(-.072,-.096,-.200,.072,.058,-.165,leather);
  // Stock and comb, with long inlaid grain lines and a cheek medallion.
  b.bounds(-.077,-.094,-.165,.077,.060,.235,wood);
  for (let side=-1;side<=1;side+=2) {
    for (let k=0;k<5;k++) b.bounds(side*.078-.003,-.078+k*.025,-.150,side*.078+.003,-.071+k*.025,.215,k%2?woodDark:woodHi);
    b.ellipsoid([side*.080,-.012,.050],[.008,.034,.061],9,18,(p)=>{
      const scroll=.5+.5*Math.sin(Math.atan2(p[1]+.012,p[2]-.05)*6+p[2]*70);
      return mix(gold,mix(woodDark,goldHi,.45*scroll),.18+.10*scroll);
    });
    b.ellipsoid([side*.079,-.018,-.125],[.006,.060,.027],10,16,(p)=>{
      const wave=.5+.5*Math.sin(p[1]*120+p[2]*95); return mix(woodDark,woodHi,.28+.34*wave);
    },side*.2);
  }
  b.ellipsoid([0,-.098,-.015],[.074,.035,.151],12,20,(p)=>woodPaint(p,wood));
  b.bounds(-.060,-.105,-.10,.060,-.085,.18,woodDark);
  for (let i=0;i<5;i++) b.bounds(-.064,-.107,-.086+i*.050,.064,-.103,-.079+i*.050,i%2?woodDark:woodInk);
  // Polished receiver with scalloped side plates and gold scroll inlay.
  b.bounds(-.060,-.044,.195,.060,.088,.505,metal);
  b.ellipsoid([0,.088,.350],[.057,.025,.148],10,20,(p)=>steelPaint(p,.3));
  b.bounds(-.022,.088,.220,.022,.105,.474,md);
  for (const sx of [-1,1]) {
    b.ellipsoid([sx*.062,.020,.350],[.009,.038,.131],12,22,(p)=>{
      const r=Math.hypot((p[1]-.02)/.037,(p[2]-.35)/.130);
      const scroll=.5+.5*Math.sin(p[2]*105+p[1]*66+Math.sin(p[1]*50)*1.4);
      let c=mix(metal,metalHi,.20+.22*scroll);
      const border=smooth(.80,.98,r), inner=smooth(.90,1.0,r);
      c=mix(c,mix(gold,brassDark,.35+.35*scroll),border*.82*(1-inner*.45));
      if (r<.72) c=mix(c,mix(gold,woodDark,.86-.46*scroll),.70*(.42+.58*scroll));
      return scale(c,.91+.14*scroll);
    });
    b.ellipsoid([sx*.076,.036,.440],[.008,.010,.030],8,14,(p)=>mix(gold,goldHi,.4+.3*Math.sin(p[2]*80)));
    for (let k=0;k<4;k++) b.bounds(sx*.061-.003,.020+.002*k,.270+k*.028,sx*.061+.006,.030+.002*k,.294+k*.028,gold);
  }
  // Trigger guard swept from small rounded links, plus the curved trigger.
  for (let i=0;i<11;i++) {
    const u=i/10, z=.245+.195*u, y=-.061-.083*Math.sin(PI*u)+.012*Math.sin(PI*u*2);
    b.ellipsoid([0,y,z],[.013,.013,.018],7,10,(p)=>{
      const w=.5+.5*Math.sin(p[2]*110+p[1]*50); return mix(md,metalHi,.18+.30*w);
    });
  }
  b.blade([0,-.064,.292],[0,-.103,.325],.013,.009,-.014,(p,u)=>mix(md,metalHi,.25+.30*u),6,6);
  b.bounds(-.060,-.044,.495,.060,.086,.510,gold);
  // Perfectly round, smooth twin barrels with dark bores and brass bands.
  for (const sx of [-1,1]) {
    const bx=sx*.031, cy=.055;
    b.cylinderZ(bx,cy,.468,.955,.0315,.0295,18,(p)=>steelPaint(p,0),md,false);
    b.ellipsoid([bx,cy,.955],[.030,.030,.009],12,22,(p)=>{
      const r=Math.hypot(p[0]-bx,p[1]-cy);
      return r<.023?mix(ink,md,.20+.12*smooth(bx,cy,p[1])):mix(md,metalHi,.30+.24*smooth(.05,.08,p[1]));
    });
    b.ellipsoid([bx,cy,.9555],[.021,.021,.004],10,18,(p)=>mix(ink,[.01,.013,.018,1],.3));
    b.cylinderZ(bx,cy,.866,.890,.0385,.0380,18,(p)=>{
      const glint=smooth(.07,.09,p[1]); return mix(brassDark,mix(gold,goldHi,.28+.43*glint),.34+.25*Math.sin(p[2]*132));
    },goldHi,false);
    // Fine longitudinal fluting on the upper barrel surfaces.
    for (let k=-2;k<=2;k++) b.blade([bx+k*.007,.084,.505],[bx+k*.006,.082,.858],.0032,.0018,0,(p,u)=>{
      const w=.5+.5*Math.sin(u*PI); return mix(md,metalHi,.18+.46*w);
    },5,4);
  }
  b.bounds(-.018,.087,.500,.018,.099,.860,md);
  for (let i=0;i<10;i++) { const z=.525+i*.032; b.bounds(-.017,.099,z,.017,.105,z+.016,i%2?md:metal); }
  b.bounds(-.011,.098,.875,.011,.120,.895,gold);
  b.ellipsoid([0,.126,.891],[.018,.019,.018],10,16,(p)=>mix(gold,goldHi,.3+.5*smooth(.890,.915,p[2])));
  // Sculpted walnut fore-end with finger ribs and brass wear guard.
  b.ellipsoid([0,-.037,.690],[.075,.055,.176],14,25,(p)=>woodPaint(p,wood,1.2));
  b.bounds(-.072,-.064,.535,.072,-.012,.850,woodDark);
  for (let i=0;i<8;i++) {
    const z=.568+i*.035;
    b.bounds(-.077,-.071,z,.077,-.060,z+.015, i%2?woodDark:woodHi);
  }
  b.bounds(-.072,-.075,.850,.072,.000,.878,gold);
  b.bounds(-.055,-.080,.850,.055,-.073,.876,brassDark);
  // Cartridge elevator and loading port under the receiver.
  b.bounds(-.036,-.062,.255,.036,-.046,.420,md);
  b.ellipsoid([0,-.049,.345],[.028,.009,.071],8,16,(p)=>{
    const w=.5+.5*Math.sin(p[2]*128+p[0]*45); return mix(metal,metalHi,.20+.24*w);
  });
  return b;
}

const manifest=[];
function writeMesh(name,b){
  for (const n of [b.v.length,b.i.length]) if (!Number.isFinite(n)) throw new Error('non-finite mesh '+name);
  for (let i=0;i<b.v.length;i++) if (!Number.isFinite(b.v[i])) throw new Error('non-finite vertex '+name+' @'+i);
  for (const ix of b.i) if (!Number.isInteger(ix) || ix<0 || ix>=b.v.length/10) throw new Error('bad index '+name+': '+ix);
  const header=Buffer.alloc(16);
  header.writeUInt32LE(0x314D464C,0); header.writeUInt32LE(1,4);
  header.writeUInt32LE(b.v.length/10,8); header.writeUInt32LE(b.i.length,12);
  const vb=Buffer.alloc(b.v.length*4), ib=Buffer.alloc(b.i.length*4);
  b.v.forEach((v,i)=>vb.writeFloatLE(v,i*4)); b.i.forEach((v,i)=>ib.writeUInt32LE(v,i*4));
  fs.writeFileSync(path.join(outDir,name+'.lmesh'),Buffer.concat([header,vb,ib]));
  manifest.push({ file:name+'.lmesh', vertices:b.v.length/10, triangles:b.i.length/3, bytes:16+vb.length+ib.length });
}
for(const s of types){ writeMesh(s.name+'_body',makeBody(s)); writeMesh(s.name+'_wing',makeWing(s)); }
writeMesh('shotgun',makeGun());
fs.writeFileSync(path.join(outDir,'manifest.json'),JSON.stringify({format:'LMF1',generator:'tools/generate_models.mjs',models:manifest},null,2));
console.log(JSON.stringify(manifest,null,2));
