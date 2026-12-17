// SPDX-License-Identifier: AGPL-3.0-or-later
// node test.js   Checks the speech engine without a browser. Exits with an error if anything is wrong.
const fs=require("fs"),path=require("path"),D=__dirname,read=f=>fs.readFileSync(path.join(D,f),"utf8");
const X=new Function(["front.js","tract.js","tables.js","chips.js","match.js","song.js"].map(f=>read("src/"+f)).join("\n")+";return{ENG,speak,sing,loadDict,flowOf,borrowFlow,analyseSound,resamp,songSegments}")();
let bad=0;const ok=(c,t)=>{console.log((c?"pass  ":"FAIL  ")+t);if(!c)bad++};
ok(X.loadDict(read("dict.csv"))>1e5,"pronouncing dictionary loads");
const M=[[0,3,62],[3,3,59],[6,3,55],[9,3,50],[12,1,52],[13,1,54],[14,1,55],[15,2,52],[17,1,55],[18,5,50]],L="daisy + daisy + give me your answer + do".split(" ");
const song=(bpm=160)=>({bpm,notes:M.map((m,i)=>({t:m[0],d:m[1],n:m[2],l:L[i]}))}),st=f=>69+12*Math.log2(f/440),med=a=>a.sort((x,y)=>x-y)[a.length>>1],K=X.songSegments(song().notes,160,{},{}).K;
for(const id of Object.keys(X.ENG)){
 const say=X.speak("Hello. I am a talking chip.",{chip:id,strict:true,pitch:110},{}),pk=say.pcm.reduce((m,v)=>Math.max(m,Math.abs(v)),0),fin=say.pcm.every(Number.isFinite);
 const r=X.sing(song(),{chip:id,strict:false,vibDepth:0,human:0,scoop:0,glide:10},{}),A=X.analyseSound(X.resamp(r.pcm,48000,24000)),e=[];
 for(const n of K){const v=A.fr.slice(Math.round((n.a+90)/5),Math.round((n.b-90)/5)).filter(f=>f.v).map(f=>st(f.f0));if(v.length){const c=100*(med(v)-n.n);e.push(Math.abs(c-1200*Math.round(c/1200)))}}
 ok(fin&&pk>.05&&pk<=1&&e.length>5&&med(e)<10,id.padEnd(11)+"speaks (peak "+pk.toFixed(2)+") and sings within "+med(e).toFixed(1)+" cents")}
{const s=song();Object.assign(s.notes[1],{tl:120,ov:-.6,vib:.5,fall:1});const c={chip:"tms5220",strict:false,glide:40},a=X.flowOf(s,c,{}).pf,b=X.sing(s,c,{}).pf;ok(Math.max(...a.map((v,i)=>i<b.length?Math.abs(v-b[i]):0))<.01,"the pitch line you see is the pitch that is sung")}
{const r=X.sing({...song(),take:4},{chip:"none",strict:false,scoop:1.5,vibDepth:.6,glide:100,trans:5},{}),c={chip:"tms5220",strict:false,scoop:0,glide:10},b=X.borrowFlow(song(),X.analyseSound(X.resamp(r.pcm,48000,24000)),c,{}),f=X.flowOf({...song(),notes:b.notes,cp:{pit:b.pit}},c,{}).pf,e=[];for(let i=0;i<f.length&&i<r.pf.length;i++)if(r.f0[i]>0)e.push(100*Math.abs(st(f[i])-st(r.pf[i])+5));const m=med(e);ok(m<20&&Math.abs(b.shift-5)<.2,"flow copied from a recording in another key, "+m.toFixed(0)+" cents off")}
console.log(bad?bad+" failed":"all passed");process.exit(bad?1:0);
