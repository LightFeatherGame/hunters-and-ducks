// Generates binary LMF1 hero meshes consumed by src/asset_loader.cpp.
// Run: node tools/generate_models.mjs
import fs from 'node:fs';
import path from 'node:path';
import { fileURLToPath } from 'node:url';

const root = path.resolve(path.dirname(fileURLToPath(import.meta.url)), '..');
const outDir = path.join(root, 'assets', 'models');
fs.mkdirSync(outDir, { recursive: true });
const TAU = Math.PI * 2, PI = Math.PI;
const mix = (a, b, t) => a.map((v, i) => v + (b[i] - v) * t);
const scale = (c, s) => [c[0] * s, c[1] * s, c[2] * s];
const add = (a, b) => a.map((v, i) => v + b[i]);
const sub = (a, b) => a.map((v, i) => v - b[i]);
const mul = (a, s) => a.map(v => v * s);
const dot = (a, b) => a[0]*b[0] + a[1]*b[1] + a[2]*b[2];
const cross = (a, b) => [a[1]*b[2]-a[2]*b[1], a[2]*b[0]-a[0]*b[2], a[0]*b[1]-a[1]*b[0]];
const norm = a => { const l=Math.hypot(...a); return l>1e-8 ? a.map(v=>v/l) : [0,1,0]; };

class Builder {
  constructor(){ this.v=[]; this.i=[]; }
  triangle(a,b,c,col){
    const n=cross(sub(b,a),sub(c,a)); const len=Math.hypot(...n); if(len<=1e-5) return;
    const nn=mul(n,1/len), base=this.v.length/10;
    for(const p of [a,b,c]) this.v.push(p[0],p[1],p[2],nn[0],nn[1],nn[2],col[0],col[1],col[2],col[3]??1);
    this.i.push(base,base+1,base+2);
  }
  quad(a,b,c,d,col){ this.triangle(a,b,c,col); this.triangle(a,c,d,col); }
  box(c,h,col){
    const [x,y,z]=c,[a,b,d]=h;
    this.quad([x-a,y-b,z+d],[x+a,y-b,z+d],[x+a,y+b,z+d],[x-a,y+b,z+d],col);
    this.quad([x+a,y-b,z-d],[x-a,y-b,z-d],[x-a,y+b,z-d],[x+a,y+b,z-d],col);
    this.quad([x+a,y-b,z+d],[x+a,y-b,z-d],[x+a,y+b,z-d],[x+a,y+b,z+d],col);
    this.quad([x-a,y-b,z-d],[x-a,y-b,z+d],[x-a,y+b,z+d],[x-a,y+b,z-d],col);
    this.quad([x-a,y+b,z+d],[x+a,y+b,z+d],[x+a,y+b,z-d],[x-a,y+b,z-d],col);
    this.quad([x-a,y-b,z-d],[x+a,y-b,z-d],[x+a,y-b,z+d],[x-a,y-b,z+d],col);
  }
  bounds(x0,y0,z0,x1,y1,z1,col){ this.box([(x0+x1)/2,(y0+y1)/2,(z0+z1)/2],[(x1-x0)/2,(y1-y0)/2,(z1-z0)/2],col); }
  cyl(base,rb,rt,h,seg,side,cap,topCap=true){
    for(let i=0;i<seg;i++){
      const a0=TAU*i/seg,a1=TAU*(i+1)/seg,c0=Math.cos(a0),s0=Math.sin(a0),c1=Math.cos(a1),s1=Math.sin(a1);
      const b0=[base[0]+c0*rb,base[1],base[2]+s0*rb],b1=[base[0]+c1*rb,base[1],base[2]+s1*rb];
      const t0=[base[0]+c0*rt,base[1]+h,base[2]+s0*rt],t1=[base[0]+c1*rt,base[1]+h,base[2]+s1*rt];
      this.quad(b0,t0,t1,b1,side);
      if(topCap) this.triangle([base[0],base[1]+h,base[2]],t1,t0,cap);
    }
  }
  tubeZ(cx,cy,z0,z1,r0,r1,seg,side,cap,front=true){
    for(let i=0;i<seg;i++){
      const a0=TAU*i/seg,a1=TAU*(i+1)/seg,c0=Math.cos(a0),s0=Math.sin(a0),c1=Math.cos(a1),s1=Math.sin(a1);
      const p00=[cx+c0*r0,cy+s0*r0,z0],p01=[cx+c1*r0,cy+s1*r0,z0],p10=[cx+c0*r1,cy+s0*r1,z1],p11=[cx+c1*r1,cy+s1*r1,z1];
      this.quad(p00,p01,p11,p10,side);
      if(front) this.triangle([cx,cy,z1],p10,p11,cap);
    }
  }
  ellipsoid(c,r,latSeg,lonSeg,colFn){
    const cf=typeof colFn==='function'?colFn:()=>colFn;
    const at=(phi,theta)=>[c[0]+Math.cos(phi)*Math.cos(theta)*r[0], c[1]+Math.sin(phi)*r[1], c[2]+Math.cos(phi)*Math.sin(theta)*r[2]];
    for(let la=0;la<latSeg;la++) for(let lo=0;lo<lonSeg;lo++){
      const p0=at(-PI/2+PI*la/latSeg,TAU*lo/lonSeg), p1=at(-PI/2+PI*la/latSeg,TAU*(lo+1)/lonSeg);
      const p2=at(-PI/2+PI*(la+1)/latSeg,TAU*(lo+1)/lonSeg), p3=at(-PI/2+PI*(la+1)/latSeg,TAU*lo/lonSeg);
      this.quad(p0,p3,p2,p1,cf(mul(add(add(p0,p1),add(p2,p3)),0.25)));
    }
  }
}

const types = [
  { name:'mallard', body:[.43,.30,.18,1], breast:[.66,.48,.31,1], head:[.03,.35,.17,1], beak:[.95,.68,.14,1], wing:[.34,.25,.17,1], patch:[.10,.30,.78,1], tail:[.12,.10,.085,1], hi:[.94,.91,.82,1] },
  { name:'teal', body:[.30,.39,.42,1], breast:[.55,.32,.22,1], head:[.48,.13,.10,1], beak:[.08,.10,.11,1], wing:[.28,.36,.41,1], patch:[.06,.58,.58,1], tail:[.10,.12,.14,1], hi:[.86,.82,.73,1] },
  { name:'golden', body:[.86,.56,.11,1], breast:[.98,.78,.28,1], head:[.99,.80,.25,1], beak:[.96,.36,.07,1], wing:[.72,.39,.06,1], patch:[1,.93,.55,1], tail:[.49,.28,.04,1], hi:[1,.94,.68,1] }
];

function makeBody(s){
  const b=new Builder(), eye=[.018,.020,.023,1], glint=[1,.88,.60,1];
  const flank=mix(s.body,s.hi,.34), belly=mix(s.body,s.breast,.56);
  b.ellipsoid([0,0,0],[.39,.30,.70],10,16,p=>{
    if(p[2]>.16&&p[1]<.20) return s.breast;
    if(p[1]<-.07) return belly;
    if(p[2]<-.16) return mix(s.body,s.tail,.38);
    if(p[2]>-.10&&p[2]<.22&&Math.abs(p[0])>.20) return flank;
    return s.body;
  });
  for(const sx of [-1,1]){
    b.ellipsoid([sx*.30,.075,-.055],[.115,.185,.49],7,12,mix(s.wing,s.body,.16));
    b.ellipsoid([sx*.368,.010,-.245],[.050,.090,.190],6,10,s.patch);
    b.ellipsoid([sx*.355,.066,-.345],[.040,.050,.155],5,8,s.hi);
  }
  b.ellipsoid([0,.075,-.60],[.235,.105,.36],6,10,s.tail);
  b.ellipsoid([-.085,.12,-.78],[.145,.060,.27],5,8,mix(s.tail,s.hi,.18));
  b.ellipsoid([.085,.12,-.78],[.145,.060,.27],5,8,mix(s.tail,s.hi,.18));
  b.ellipsoid([0,.215,-.83],[.075,.105,.13],5,8,s.tail);
  b.ellipsoid([0,.145,.53],[.185,.275,.195],8,12,s.head);
  b.ellipsoid([0,.255,.615],[.195,.050,.190],5,12,s.hi);
  b.ellipsoid([0,.345,.80],[.232,.218,.232],10,14,s.head);
  b.ellipsoid([0,.390,.915],[.155,.115,.115],6,10,mix(s.head,s.hi,.12));
  b.ellipsoid([0,.305,1.025],[.112,.046,.220],6,10,s.beak);
  b.ellipsoid([0,.265,1.015],[.090,.025,.195],5,8,mix(s.beak,s.head,.28));
  for(const sx of [-1,1]){
    b.ellipsoid([sx*.176,.382,.935],[.039,.039,.039],5,8,eye);
    b.ellipsoid([sx*.203,.394,.948],[.012,.012,.012],4,6,glint);
  }
  return b;
}

function panel(b,x0,x1,zl0,zl1,zt0,zt1,yt0,yt1,yb0,yb1,c){
  const aT=[x0,yt0,zl0], bT=[x1,yt1,zl1], cT=[x1,yt1,zt1], dT=[x0,yt0,zt0];
  const aB=[x0,yb0,zl0], bB=[x1,yb1,zl1], cB=[x1,yb1,zt1], dB=[x0,yb0,zt0];
  b.quad(aT,bT,cT,dT,c); b.quad(dB,cB,bB,aB,c); b.quad(aB,bB,bT,aT,c);
  b.quad(cB,dB,dT,cT,c); b.quad(bB,cB,cT,bT,c); b.quad(aB,aT,dT,dB,c);
}
function makeWing(s){
  const b=new Builder(), covert=mix(s.wing,s.hi,.15), darkTip=mix(s.tail,s.wing,.24);
  panel(b,0,.35,.33,.39,-.34,-.47,.042,.064,-.018,-.006,s.wing);
  panel(b,.35,.68,.39,.36,-.47,-.54,.064,.050,-.006,-.014,covert);
  panel(b,.25,.63,.14,.07,-.20,-.23,.077,.066,.061,.050,s.patch);
  panel(b,.57,.83,.35,.22,-.54,-.55,.050,.038,-.014,-.018,darkTip);
  for(let f=0;f<5;f++){
    const t=f/4, x0=.80+.035*f, x1=1.10+.075*f, zl0=.23-.045*f, zl1=.13-.080*f, zt0=-.52+.045*f, zt1=-.42+.072*f;
    const feather=mix(darkTip,s.hi,.08+.11*f);
    panel(b,x0,x1,zl0,zl1,zt0,zt1,.035-.003*f,.026-.003*f,-.017,-.013-.001*f,mix(feather,s.tail,.10*(1-t)));
  }
  b.ellipsoid([.05,.025,.015],[.22,.060,.26],5,10,covert);
  return b;
}

function makeGun(){
  const b=new Builder(), wood=[.47,.245,.105,1], wd=[.32,.15,.065,1], metal=[.18,.22,.25,1], md=[.075,.085,.10,1], gold=[.98,.74,.27,1];
  b.bounds(-.080,-.100,-.22,.080,.065,-.165,wd);
  b.bounds(-.075,-.092,-.165,.075,.058,.23,wood);
  b.bounds(-.062,-.105,-.10,.062,-.085,.18,wd);
  b.bounds(-.060,-.045,.20,.060,.085,.50,metal);
  b.bounds(-.024,.085,.22,.024,.100,.47,md);
  b.bounds(-.063,.036,.435,.063,.058,.470,gold);
  for(const sx of [-1,1]) b.bounds(sx<0?-.062:.060,.000,.275,sx<0?-.060:.062,.040,.410,gold);
  b.bounds(-.036,-.066,.255,.036,-.045,.420,md);
  b.bounds(-.075,-.075,.56,.075,.010,.83,wood);
  for(let i=0;i<4;i++){ const z=.59+i*.06; b.bounds(-.078,-.078,z,.078,-.058,z+.022,wd); }
  for(const sx of [-1,1]){
    const bx=sx*.031;
    b.tubeZ(bx,.055,.47,.93,.031,.031,10,metal,md,false);
    b.tubeZ(bx,.055,.895,.96,.038,.038,10,md,md,true);
    b.tubeZ(bx,.055,.875,.895,.040,.040,10,gold,gold,false);
  }
  for(let i=0;i<7;i++){ const z=.535+i*.048; b.bounds(-.020,.087,z,.020,.099,z+.030,i%2===0?md:metal); }
  for(const sx of [-1,1]){
    const x0=sx<0?-.064:.060, x1=x0+.004;
    b.bounds(x0,.005,.285,x1,.075,.435,gold);
    b.bounds(x0,.022,.305,x1+sx*.002,.060,.415,wd);
    for(let i=0;i<4;i++){ const z=.320+i*.026; b.bounds(x0,.029,z,x1+sx*.003,.054,z+.012,gold); }
  }
  for(let i=0;i<8;i++){
    const z=-.145+i*.042;
    b.bounds(-.078,.059,z,.078,.064,z+.020,wd);
    b.bounds(.068,-.094,-.075+i*.031,.077,-.058,-.060+i*.031,wd);
    b.bounds(-.077,-.094,-.075+i*.031,-.068,-.058,-.060+i*.031,wd);
  }
  b.bounds(-.082,-.104,-.240,.082,.070,-.220,md);
  b.bounds(-.010,.088,.875,.010,.104,.900,gold);
  b.ellipsoid([0,.111,.888],[.018,.018,.018],5,8,gold);
  b.bounds(-.050,.085,.500,.050,.100,.540,md);
  return b;
}

const manifest=[];
function writeMesh(name,b){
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
