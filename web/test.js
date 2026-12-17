// SPDX-License-Identifier: AGPL-3.0-or-later
// node test.js   Checks the speech engine without a browser. Exits with an error if anything is wrong.
const fs=require("fs"),path=require("path"),D=__dirname,read=f=>fs.readFileSync(path.join(D,f),"utf8");
const X=new Function(["front.js","tract.js","tables.js","chips.js","match.js","song.js"].map(f=>read("src/"+f)).join("\n")+";return{ENG,speak,sing,loadDict,flowOf,borrowFlow,analyseSound,resamp,songSegments,analyze,spreadLyrics}")();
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
{const o=(i,f=0)=>String.fromCharCode(0xe100+i*8+f),ph=w=>X.analyze(w,{}).map(x=>x.ph.map(p=>p.p).join(" ")).join(" | "),u=[4,3,9,0,11].map(i=>o(i)).join("");
 ok(ph(u+" "+o(11)+o(2)+o(6)+" hello")==="UW OW B AA K | K IY M | HH AH L OW","Otolum letters become words, and mix with English");ok(ph(o(9,3)+o(0,2))===ph(o(9)+o(0)),"every form of a character has the same sound");ok(X.spreadLyrics(u,{}).length===3,"a sung Otolum word spreads over its syllables")}
{const L="abcdefgiklmnorstuM",C="ISAK",R=t=>[...t].map(c=>{const k=c==="J"?0:C.indexOf(c);return k>=0?String.fromCharCode(0xe1c2+k):L.includes(c)?String.fromCharCode(0xe1b0+L.indexOf(c)):c}).join(""),ph=w=>X.analyze(R(w),{}).map(x=>x.ph.map(p=>p.p).join(" ")).join(" | ");
 const G="M.rnlls esreuel seecJde sgtssmf unteief niedrke kt,samn atrateS Saodrrn emtnaeI nuaect rrilSa Atuaar .nscrc ieaabs ccdrmi eeutul frantu dt,iac oseibo KediiI".split(" ");let s="";for(let i=0;i<8;i++)for(const g of G)s+=g[i]||"";
 ok([...s].reverse().join("")==="InSneffelsIoculiscrateremkemdelibatumbraScartarisJuliiintracalendasdescende,audasuiator,etterrestrecentrumattinges.Kodfeci.ArneSaknusseM","Verne's parchment decodes to Latin");
 ok(ph("uiator Julii terrestre SaknusseM")==="W IY AA T OW R | Y UW L IY IY | T EH R EH S T R EH | S AA K N UW S EH M","runes are read with Latin sounds")}
console.log(bad?bad+" failed":"all passed");process.exit(bad?1:0);
