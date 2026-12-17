// SPDX-License-Identifier: AGPL-3.0-or-later
// ---------- phoneme targets -> 5 ms vocal-tract frames ----------
// F1 F2 F3 | B1 B2 B3 | av (voice) ah (aspiration) af (frication) | fc bw of frication
const VT={IY:[280,2250,2950],IH:[400,1920,2560],EH:[540,1780,2500],AE:[670,1700,2430],AA:[720,1120,2500],AO:[590,880,2520],UH:[450,1080,2350],UW:[310,950,2250],AH:[620,1220,2500],AX:[500,1420,2450],ER:[470,1270,1620],
 EY:[480,1900,2520,320,2230,2760],OW:[550,1030,2400,400,820,2350],AY:[700,1180,2500,380,2020,2600],AW:[690,1250,2480,400,900,2350],OY:[540,860,2450,370,1980,2560],
 W:[290,650,2250],Y:[260,2200,3000],R:[330,1120,1450],L:[350,1020,2850],M:[260,1000,2200],N:[260,1650,2600],NG:[260,2150,2650],
 F:[320,1100,2100],V:[240,1100,2100],TH:[320,1350,2550],DH:[270,1350,2550],S:[310,1500,2600],Z:[250,1500,2600],SH:[290,1850,2600],ZH:[260,1850,2600],
 P:[300,900,2150],B:[200,900,2150],T:[320,1750,2650],D:[210,1700,2650],K:[300,1950,2450],G:[210,1950,2450],CH:[290,1850,2650],JH:[220,1850,2650],HH:[500,1500,2500],EE:[410,2080,2650],OO:[430,780,2450],UE:[280,1880,2150],OE:[410,1580,2200],AN:[680,1080,2450],RR:[420,1350,2350],RZ:[340,1750,2500],GH:[300,1350,2350],BH:[250,900,2150],X:[420,1450,2400]};
const FR={F:[3600,5000,.16],V:[3600,5000,.06],TH:[4200,4500,.13],DH:[4200,4500,.05],S:[4700,900,.62],Z:[4700,900,.32],SH:[2900,900,.62],ZH:[2900,900,.32],P:[900,1600,.35],B:[900,1600,.2],T:[4000,1500,.6],D:[4000,1500,.35],K:[1900,500,.6],G:[1900,500,.35],CH:[2900,900,.65],JH:[2900,900,.45],RZ:[3100,1300,.16],GH:[1500,700,.1],BH:[1300,2200,.04],X:[1550,750,.42]};
const NAS=new Set(["M","N","NG","AN"]),STOP=new Set(["P","T","K","B","D","G","CH","JH"]),VL=new Set(["P","T","K","CH","F","TH","S","SH","HH","X"]);
const AMP={AA:1,AE:1,AH:.95,AO:.95,AW:1,AY:1,EH:.95,ER:.85,EY:.95,IH:.85,IY:.8,OW:.9,OY:.95,UH:.85,UW:.75,W:.6,Y:.6,R:.65,L:.65,M:.6,N:.6,NG:.6,V:.4,DH:.4,Z:.32,ZH:.32,B:.12,D:.12,G:.12,JH:.1,EE:.9,OO:.9,UE:.8,OE:.9,AN:.95,RR:.7,RZ:.6,GH:.45,BH:.42};
function target(s,u,nx,pv){ // u: 0..1 inside segment
 const p=s.p==="AH"&&!s.st?"AX":s.p;const v=VT[p];if(!v)return null;let f=v.length>3?(()=>{const k=s.sing&&s.dur>260?Math.min(1,Math.max(0,(u*s.dur-(s.dur-170))/140)):Math.min(1,Math.max(0,(u-.25)/.55));const e=k*k*(3-2*k);return[v[0]+(v[3]-v[0])*e,v[1]+(v[4]-v[1])*e,v[2]+(v[5]-v[2])*e]})():v.slice(0,3);
 if(s.p==="HH"){const n=nx&&VT[nx.p];if(n)f=n.slice(0,3)}
 if(s.p==="K"||s.p==="G"){const n=(nx&&VOWELS.has(nx.p)?nx:pv&&VOWELS.has(pv.p)?pv:null);if(n){const f2=VT[n.p][1];f=[f[0],Math.max(900,Math.min(2300,f2*1.12)),Math.max(2000,Math.min(2750,f2*1.12+350))]}}
 return f}
// build track: arrays of frames each 5ms {f0,av,ah,af,fc,fb,F[4],B[4]}
function track(S,f0,c){
 const N=f0.length,T=[];const segs=S.segs;const TR=i=>(c.tract||1)*(c.at?.gen?c.at.gen(i):1),smooth=(c.smooth??1);let si=0;
 const trans=(a,b)=>{if(!a||!b||a.p==="_"||b.p==="_")return 12;const A=VOWELS.has(a.p),B=VOWELS.has(b.p);if(A&&B)return 45;if(NAS.has(a.p)||NAS.has(b.p))return 22;if(["W","Y","R","L","RR","RZ","GH"].includes(a.p)||["W","Y","R","L","RR","RZ","GH"].includes(b.p))return 40;return 28};
 const raw=[];
 for(let i=0;i<N;i++){const t=i*5;while(si<segs.length-1&&t>=segs[si].t+segs[si].dur)si++;const s=segs[si],nx=segs[si+1],pv=segs[si-1];const u=Math.min(1,(t-s.t)/s.dur);
  let av=0,ah=0,af=0,fc=3000,fb=2000,nas=NAS.has(s.p)?1:0;const ms=t-s.t,left=s.t+s.dur-t;
  if(s.p!=="_"){const fr=FR[s.p];av=VL.has(s.p)?0:AMP[s.p]||.5;if(VOWELS.has(s.p))av*=.78+.22*s.st;
   if(s.p==="RR"||s.p==="RZ"){const k=(ms%38)/38;if(ms>10&&k>.32&&k<.72)av*=s.p==="RR"?.12:.35} // the tongue taps about 26 times a second
   if(STOP.has(s.p)){const asp=VL.has(s.p);const af_=s.p==="CH"||s.p==="JH";const rel=af_?s.dur*.45:Math.max(s.dur*.5,s.dur-(asp?(nx&&nx.p!=="_"&&!(pv&&pv.p==="S")?42:30):15));
     fc=fr[0];fb=fr[1];if(s.p==="K"||s.p==="G"){const f=target(s,u,nx,pv);fc=f[1]*1.05}
     if(ms<rel){av=asp?0:AMP[s.p]}else{const r=ms-rel;if(af_){af=fr[2];av=0}else{af=fr[2]*Math.exp(-r/(asp?11:7));ah=asp?.28*Math.min(1,r/12):0;av=asp?0:r>8?.3:.1}}}
   else if(fr){af=fr[2]*Math.min(1,ms/18+.2)*Math.min(1,left/14+.25);fc=fr[0];fb=fr[1]}
   if(s.p==="HH")ah=.42}
  raw.push({si,u,av,ah,af,fc,fb,nas,f:target(s,u,nx,pv)})}
 // coarticulation: blend formants across boundaries
 for(let i=0;i<N;i++){const r=raw[i];let s=segs[r.si];let f=r.f;const t=i*5;
  if(!f){const n=segs[r.si+1],p=segs[r.si-1];const a=p&&target(p,1,s,null),b=n&&target(n,0,segs[r.si+2],s);f=!a?b||[500,1500,2500]:!b?a:r.u<.5?a:b}
  f=f.slice();const pv=segs[r.si-1],nx=segs[r.si+1];
  if(r.f){for(const[o,d,edge]of[[pv,t-s.t,0],[nx,s.t+s.dur-t,1]]){if(!o||o.p==="_")continue;const w=trans(s,o)*smooth;if(d<w&&w>0){const g=target(o,edge?0:1,edge?segs[r.si+2]:s,edge?s:segs[r.si-2]);const k=.5*(1-d/w);for(let j=0;j<3;j++)f[j]+=(g[j]-f[j])*k}}}
  r.F=f}
 const z={av:0,ah:0,af:0};
 for(let i=0;i<N;i++){const r=raw[i],tract=TR(i),dy=c.at?.dyn?c.at.dyn(i):1,wh=Math.min(1,(c.breath||0)+(c.at?.bre?c.at.bre(i):0));z.av+=(r.av-z.av)*(r.av>z.av?.55:.6);z.ah+=(r.ah-z.ah)*.6;z.af+=(r.af-z.af)*.75;
  const F=[r.F[0]*tract,r.F[1]*tract,r.F[2]*tract,3500*Math.pow(tract,.8)];const B=[60+r.F[0]*.04+(r.nas?60:0),80+r.F[1]*.02+(r.nas?120:0),120+r.F[2]*.02+(r.nas?100:0),220];
  const vv=z.av>.004?z.av:0;
  T.push({f0:f0[i],av:vv*(1-wh)*dy,ah:Math.max(z.ah,vv*wh*.55)*dy,af:(z.af>.004?z.af:0)*dy*(c.at?.con?c.at.con(i):1),fc:r.fc*Math.pow(tract,.4),fb:r.fb,F,B,nas:r.nas,si:r.si})}
 return T}
// power response of a 2-pole resonator (unity DC) at f
const res2=(f,F,B)=>{const a=F*F+B*B/4,x=a-f*f,y=B*f;return a*a/(x*x+y*y)};
// analytic power spectra on a grid of n points up to fs/2 : {v: voiced envelope, n: noise envelope}
function spectra(fr,fs,n){const v=new Float64Array(n),u=new Float64Array(n);const hi=[4500,5600,6600];
 for(let i=0;i<n;i++){const f=(i+.5)/n*fs/2;let h=1;for(let j=0;j<4;j++)h*=res2(f,fr.F[j],fr.B[j]);for(const x of hi)h*=res2(f,x,400);
  const tilt=1/(1+(f/180)**2)*(1/(1+(f/2600)**2));if(fr.nas){const z=1-((f/1150)**2);h*=.35+.65*Math.min(1,z*z)}
  v[i]=fr.av*fr.av*h*tilt*(f/(f+30));
  const d=((f-fr.fc)/(fr.fb/2));const fric=fr.af*fr.af*(1/(1+d*d))*.35*(f/(f+600));u[i]=fric+fr.ah*fr.ah*h*.012*(f/(f+300))}
 return{v,u}}
// reference voice: cascade/parallel formant synth, used to feed waveform chips and for A/B
function reference(T,fs){if(T.smp)return resamp(T.smp,24000,fs);if(fs>=20000)return refHi(T,fs);const m=Math.ceil(22000/fs),x=refHi(T,fs*m);for(const q of[.54,.71,1.3])lpf(x,fs*.44,q,fs*m);const o=new Float32Array(Math.floor(x.length/m));for(let i=0;i<o.length;i++)o[i]=x[i*m];return o}
function lpf(x,f,q,fs){const w=2*Math.PI*f/fs,c=Math.cos(w),a=Math.sin(w)/(2*q),b=(1-c)/2/(1+a),a1=-2*c/(1+a),a2=(1-a)/(1+a);let x1=0,x2=0,y1=0,y2=0;for(let i=0;i<x.length;i++){const v=x[i],y=b*(v+2*x1+x2)-a1*y1-a2*y2;x2=x1;x1=v;y2=y1;y1=y;x[i]=y}}
function refHi(T,fs){
 const spf=fs*.005,n=Math.floor(T.length*spf);const out=new Float32Array(n);const y1=new Float64Array(8),y2=new Float64Array(8);let ph=0,seed=1,nz=0,g1=0,g2=0,x1=0,f1=0,f2=0,lastp=0,np=0;const co=[];let fr=T[0],k=-1;const hp=[0,0];
 const set=(i,F,B)=>{F=Math.min(F,fs*.47);const r=Math.exp(-Math.PI*B/fs),c=-r*r,b=2*r*Math.cos(2*Math.PI*F/fs);co[i]=[1-b-c,b,c]};
 for(let i=0;i<n;i++){const q=Math.floor(i/spf);if(q!==k){k=q;fr=T[q];for(let j=0;j<4;j++)set(j,fr.F[j],fr.B[j]);set(4,4500,400);set(5,5600,400);set(6,6600,400);set(7,fr.fc,fr.fb)}
  seed=(seed*1664525+1013904223)|0;const w=seed/2147483648;
  ph+=fr.f0/fs;let p=0;if(ph>=1){ph-=1;p=1}
  // LF-like pulse from two one-poles
  g1+=p*Math.sqrt(fs/fr.f0)*.5;g1*=Math.exp(-2*Math.PI*180/fs);const nn=w*.5;g2+=(g1-g2)*(1-Math.exp(-2*Math.PI*2600/fs));
  let x=g2*fr.av*2.2*(8000/fs)*2+nn*fr.ah*.8;
  if(fr.nas){x*=.8}
  for(let j=0;j<7;j++){if(j>3&&[4500,5600,6600][j-4]>fs*.47)continue;const c=co[j];const y=c[0]*x+c[1]*y1[j]+c[2]*y2[j];y2[j]=y1[j];y1[j]=y;x=y}
  const c=co[7];const fy=w*Math.min(.6,fr.fb/fs*3)+c[1]*f1+c[2]*f2;f2=f1;f1=fy;const fd=fy-np;np=fy;
  const s=x+(fd)*fr.af*4;hp[0]=s-hp[1]+.995*hp[0];hp[1]=s;out[i]=hp[0]}
 return out}
