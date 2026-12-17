// SPDX-License-Identifier: AGPL-3.0-or-later
// ---------- text -> words -> phonemes -> timed, pitched segments ----------
const PH="AA AE AH AO AW AY B CH D DH EH ER EY F G HH IH IY JH K L M N NG OW OY P R S SH T TH UH UW V W Y Z ZH EE OO UE OE AN RR RZ GH BH X".split(" ");
const VOWELS=new Set("AA AE AH AO AW AY EH ER EY IH IY OW OY UH UW EE OO UE OE AN".split(" "));
const FUNC=new Set("a an the of to in on at by for from with and or but nor so as is am are was were be been it its he she we you i me him her us them they this that these those his my your our their do does did have has had will would can could shall should may might must not if than then there".split(" "));
let DICT=new Map();
function loadDict(csv){csv=csv.replace(/\r/g,"");const m=new Map();let i=csv.indexOf("\n")+1;while(i<csv.length){let e=csv.indexOf("\n",i);if(e<0)e=csv.length;const c=csv.indexOf(",",i);if(c>0&&c<e)m.set(csv.slice(i,c),csv.slice(c+1,e));i=e+1}DICT=m;return m.size}
function unpack(s){const o=[];for(let i=0;i<s.length;i++){const c=s.charCodeAt(i);const k=c>=97?c-97+26:c-65;let p=PH[k];let st=0;if(s[i+1]==="1"||s[i+1]==="2"){st=+s[i+1];i++}o.push({p,st})}return o}
const ONES="zero one two three four five six seven eight nine ten eleven twelve thirteen fourteen fifteen sixteen seventeen eighteen nineteen".split(" ");
const TENS="  twenty thirty forty fifty sixty seventy eighty ninety".split(" ");
function num(n){n=Math.floor(n);if(n<20)return ONES[n];if(n<100)return TENS[n/10|0]+(n%10?" "+ONES[n%10]:"");if(n<1000)return ONES[n/100|0]+" hundred"+(n%100?" "+num(n%100):"");
 for(const[v,w]of[[1e12,"trillion"],[1e9,"billion"],[1e6,"million"],[1e3,"thousand"]])if(n>=v)return num(n/v)+" "+w+(n%v?" "+num(n%v):"");return""}
const digits=s=>[...s].map(c=>ONES[+c]).join(" ");
function year(n){if(n>=2000&&n<2010||n%1000===0)return num(n);const a=n/100|0,b=n%100;return num(a)+" "+(b===0?"hundred":b<10?"oh "+num(b):num(b))}
const ORD={one:"first",two:"second",three:"third",five:"fifth",eight:"eighth",nine:"ninth",twelve:"twelfth"};
function ordinal(n){const w=num(n).split(" ");const l=w.pop();w.push(ORD[l]||(l.endsWith("y")?l.slice(0,-1)+"ieth":l+"th"));return w.join(" ")}
const ABBR={"mr.":"mister","mrs.":"missus","ms.":"miz","dr.":"doctor","st.":"street","vs.":"versus","etc.":"et cetera","e.g.":"for example","i.e.":"that is","jr.":"junior","sr.":"senior","prof.":"professor","no.":"number","approx.":"approximately"};
const UNIT={hz:"hertz",khz:"kilohertz",mhz:"megahertz",ghz:"gigahertz",db:"decibels",ms:"milliseconds",kg:"kilograms",km:"kilometers",cm:"centimeters",mm:"millimeters",kb:"kilobytes",mb:"megabytes",gb:"gigabytes",bpm:"beats per minute"};
function normalize(t){
 t=t.replace(/[\u2018\u2019]/g,"'").replace(/[\u201c\u201d]/g,'"').replace(/[\u2013\u2014]/g,", ").replace(/\u2026/g,"...").normalize("NFD").replace(/[\u0300-\u036f]/g,"");
 t=t.replace(/\b(mr|mrs|ms|dr|st|vs|etc|e\.g|i\.e|jr|sr|prof|no|approx)\./gi,(m)=>ABBR[m.toLowerCase()]&&!/^no\.$/i.test(m)?ABBR[m.toLowerCase()]+" ":m);
 t=t.replace(/\$\s?(\d[\d,]*)(?:\.(\d\d))?/g,(m,a,c)=>{const n=+a.replace(/,/g,"");return num(n)+(n===1?" dollar":" dollars")+(c&&+c?" and "+num(+c)+(+c===1?" cent":" cents"):"")});
 t=t.replace(/\b(\d{1,2}):(\d\d)\b/g,(m,h,n)=>num(+h)+" "+(n==="00"?"o'clock":+n<10?"oh "+num(+n):num(+n)));
 t=t.replace(/\b(\d+)(st|nd|rd|th)\b/gi,(m,n)=>ordinal(+n));
 t=t.replace(/(\d)\s?(hz|khz|mhz|ghz|db|ms|kg|km|cm|mm|kb|mb|gb|bpm)\b/gi,(m,d,u)=>d+" "+UNIT[u.toLowerCase()]);
 t=t.replace(/(\d)\s?%/g,"$1 percent").replace(/\u00b0/g," degrees ");
 t=t.replace(/([A-Za-z])-?(?=\d)/g,"$1 ").replace(/(\d)(?=[A-Za-z])/g,"$1 ");
 t=t.replace(/(^|[^\d])-(?=\d)/g,"$1 minus ");
 t=t.replace(/\d[\d,]*(?:\.\d+)?/g,s=>{let tail="";if(s.endsWith(",")){s=s.slice(0,-1);tail=","}const comma=s.includes(",");const[a,b]=s.replace(/,/g,"").split(".");const n=+a;
  let w;if(b!==undefined)w=num(n)+" point "+digits(b);else if(a.length>1&&a[0]==="0"||a.length>15)w=digits(a);else if(a.length===4&&!comma&&n>=1100&&n<2100)w=year(n);else if(a.length===3&&!comma&&n%100&&n%10===0===false&&false)w=digits(a);else w=num(n);return w+tail});
 return t.replace(/&/g," and ").replace(/@/g," at ").replace(/\+/g," plus ").replace(/=/g," equals ").replace(/#/g," number ").replace(/\//g," ").replace(/_/g," ")}
const LET={a:"EY1",b:"B IY1",c:"S IY1",d:"D IY1",e:"IY1",f:"EH1 F",g:"JH IY1",h:"EY1 CH",i:"AY1",j:"JH EY1",k:"K EY1",l:"EH1 L",m:"EH1 M",n:"EH1 N",o:"OW1",p:"P IY1",q:"K Y UW1",r:"AA1 R",s:"EH1 S",t:"T IY1",u:"Y UW1",v:"V IY1",w:"D AH1 B AH0 L Y UW0",x:"EH1 K S",y:"W AY1",z:"Z IY1"};
function parseArp(s){const o=[];for(const t of s.toUpperCase().trim().split(/[\s,]+/)){const m=/^([A-Z]{1,2})([012])?$/.exec(t);if(m&&PH.includes(m[1]))o.push({p:m[1],st:m[2]?+m[2]:VOWELS.has(m[1])?1:0})}return o}
// letter-to-sound rules for words outside the dictionary: [left, letters, right, phones]
// left/right: # vowel(s)  : consonant(s)*  ^ one consonant  . voiced cons  + e/i/y  _ word edge  % suffix
const R=`_|are|_|AA R;_|ar|O|AH R;|ar|#|EH R;^|as|#|EY S;|a|wa|AH;|aw||AO;_:|any||EH N IY;|a|^+#|EY;#:|ally||AH L IY;_|al|#|AH L;|again||AH G EH N;#:|ag|e|IH JH;|a|^+:#|AE;_:|a|^+_|EY;|a|^%|EY;_|arr||AH R;|arr||AE R;_:|ar|_|AA R;|ar|_|ER;|ar||AA R;|air||EH R;|ai||EY;|ay||EY;|au||AO;#:|al|_|AH L;#:|als|_|AH L Z;|alk||AO K;|al|^|AO L;_:|able||EY B AH L;|able||AH B AH L;|ang|+|EY N JH;_|a|_|AH;|a|_|AH;|a||AE;_|be|^#|B IH;|being||B IY IH NG;|bb||B;|bil||B IH L;_|both|_|B OW TH;|b||B;_|ch|^|K;^e|ch||K;|ch||CH;_s|ci|#|S AY;|ci|a|SH;|ci|o|SH;|ci|en|SH;|c|+|S;|ck||K;|com|%|K AH M;|cc|+|K S;|cc||K;|c||K;#:|ded|_|D IH D;.e|d|_|D;#:^e|d|_|T;_|de|^#|D IH;|dge||JH;|dd||D;|d||D;#:|e|_|;':^|e|_|;_:|e|_|IY;#|ed|_|D;#:|e|d_|;|ev|er|EH V;|e|^%|IY;|eri|#|IY R IY;|eri||EH R IH;#:|er|#|ER;|er|#|EH R;|er||ER;_|even||IY V EH N;#:|e|w|;@|ew||UW;|ew||Y UW;|e|o|IY;#:&|es|_|IH Z;#:|e|s_|;#:|ely|_|L IY;#:|ement||M EH N T;|eful||F UH L;|ee||IY;|earn||ER N;_|ear|^|ER;|ead||EH D;#:|ea|_|IY AH;|ea|su|EH;|ea||IY;|eigh||EY;|ei||IY;_|eye||AY;|ey||IY;|eu||Y UW;|e||EH;|ful||F UH L;|ff||F;|f||F;|giv||G IH V;_|g|i^|G;|ge|t|G EH;su|gges||G JH EH S;|gg||G;_b#|g||G;|g|+|JH;|great||G R EY T;#|gh||;|gh||G;_|gn||N;|g||G;_|hav||HH AE V;_|here||HH IY R;_|hour||AW ER;|how||HH AW;|h|#|HH;|h||;_|in||IH N;_|i|_|AY;|in|d|AY N;|ier||IY ER;#:r|ied||IY D;|ied|_|AY D;|ien||IY EH N;|ie|t|AY EH;_:|i|%|AY;|i|%|IY;|ie||IY;|i|^+:#|IH;|ir|#|AY R;|iz|%|AY Z;|is|%|AY Z;|i|d%|AY;+^|i|^+|IH;|i|t%|AY;#:^|i|^+|IH;|i|^+|AY;|ir||ER;|igh||AY;|ild||AY L D;|ign|_|AY N;|ign|^|AY N;|ign|%|AY N;|ique||IY K;|i||IH;|j||JH;_|k|n|;|kk||K;|k||K;|lo|c#|L OW;l|l||;#:^|l|%|AH L;|lead||L IY D;|ll||L;|l||L;|mov||M UW V;|mm||M;|m||M;e|ng|+|N JH;|ng|r|NG G;|ng|#|NG G;|ngl|%|NG G AH L;|ng||NG;|nk||NG K;_|now|_|N AW;|nn||N;|n||N;|of|_|AH V;|orough||ER OW;#:|or|_|ER;#:|ors|_|ER Z;|or||AO R;_|one||W AH N;|ow||OW;_|over||OW V ER;|ov||AH V;|o|^%|OW;|o|^en|OW;|o|^i#|OW;|ol|d|OW L;|ought||AO T;|ough||AH F;_|ou||AW;h|ou|s#|AW;|ous||AH S;|our||AO R;|ould||UH D;^|ou|^l|AH;|oup||UW P;|ou||AW;|oy||OY;|oing||OW IH NG;|oi||OY;|oor||AO R;|ook||UH K;|ood||UH D;|oo||UW;|o|e|OW;|o|_|OW;|oa||OW;_|only||OW N L IY;_|once||W AH N S;c|o|n|AA;|o|ng|AO;_:^|o|n|AH;i|on||AH N;#:|on|_|AH N;#^|on||AH N;|o|st_|OW;|of|^|AO F;|other||AH DH ER;|oss|_|AO S;#:^|om||AH M;|o||AA;|ph||F;|peop||P IY P;|pow||P AW;|put|_|P UH T;|pp||P;|p||P;|quar||K W AO R;|que|_|K;|qu||K W;|q||K;_|re|^#|R IY;|rr||R;|r||R;|sh||SH;#|sion||ZH AH N;|some||S AH M;#|sur|#|ZH ER;|sur|#|SH ER;#|su|#|ZH UW;#|ssu|#|SH UW;#|sed|_|Z D;#|s|#|Z;|said||S EH D;^|sion||SH AH N;|s|s|;.|s|_|Z;#:.e|s|_|Z;#:^##|s|_|Z;#:^#|s|_|S;u|s|_|S;_:#|s|_|Z;_|sch||S K;|s|c+|;#|sm||Z M;#|sn|'|Z AH N;|s||S;_|the|_|DH AH;|to|_|T UW;|that|_|DH AE T;_|this|_|DH IH S;_|they||DH EY;_|there||DH EH R;|ther||DH ER;|their||DH EH R;_|than|_|DH AE N;_|them|_|DH EH M;_|these|_|DH IY Z;_|then||DH EH N;|through||TH R UW;|those||DH OW Z;|though|_|DH OW;_|thus||DH AH S;|th||TH;#:|ted|_|T IH D;s|ti|#n|CH;|ti|o|SH;|ti|a|SH;|tien||SH AH N;|tur|#|CH ER;|tu|a|CH UW;_|two||T UW;|tch||CH;|tt||T;|t||T;_|un|i|Y UW N;_|un||AH N;_|upon||AH P AO N;@|ur|#|UH R;|ur|#|Y UH R;|ur||ER;|u|^_|AH;|u|^^|AH;|uy||AY;_g|u|#|;g|u|%|;g|u|#|W;#n|u||Y UW;@|u||UW;|u||Y UW;|view||V Y UW;|v||V;_|were||W ER;|wa|s|W AA;|wa|t|W AA;|where||W EH R;|what||W AH T;|whol||HH OW L;|who||HH UW;|wh||W;|war||W AO R;|wor|^|W ER;|wr||R;|w||W;_|x||Z;|x||K S;|young||Y AH NG;_|you||Y UW;_|yes||Y EH S;_|y||Y;#:^|y|_|IY;#:^|y|i|IY;_:|y|_|AY;_:|y|#|AY;_:|y|^+:#|IH;_:|y|^#|AY;|y||IH;|zz||Z;|z||Z`.split(";").map(r=>{const[l,m,x,p]=r.split("|");return{l,m,x,p}});
const V_="aeiouy",isV=c=>c&&V_.includes(c),isC=c=>c&&c>="a"&&c<="z"&&!isV(c);
function right(p,w,i){for(let k=0;k<p.length;k++){const c=p[k],ch=w[i];if(c==="#"){if(!isV(ch))return false;while(isV(w[i]))i++}else if(c===":"){while(isC(w[i]))i++}else if(c==="^"){if(!isC(ch))return false;i++}else if(c===".")  {if(!ch||!"bdvgjlmnrwz".includes(ch))return false;i++}else if(c==="+"){if(!ch||!"eiy".includes(ch))return false;i++}else if(c==="_"){if(ch!==undefined)return false}
 else if(c==="%"){const r=w.slice(i);const m=/^(ing(ly)?|er|es|ed|ely|e)(?=$|s$)/.exec(r);if(!m)return false;i+=m[0].length}else{if(ch!==c)return false;i++}}return true}
function left(p,w,i){for(let k=p.length-1;k>=0;k--){const c=p[k],ch=w[i];if(c==="#"){if(!isV(ch))return false;while(isV(w[i]))i--}else if(c===":"){while(isC(w[i]))i--}else if(c==="^"){if(!isC(ch))return false;i--}else if(c==="."){if(!ch||!"bdvgjlmnrwz".includes(ch))return false;i--}else if(c==="+"){if(!ch||!"eiy".includes(ch))return false;i--}else if(c==="_"){if(ch!==undefined)return false}
 else if(c==="@"){if(!ch||!"tsrdlznjh".includes(ch))return false;i--}else if(c==="&"){if(!ch||!"scgzxjh".includes(ch))return false;i--}else{if(ch!==c)return false;i--}}return true}
function lts(w){const o=[];let i=0;w=w.replace(/[^a-z']/g,"");while(i<w.length){let hit=0;for(const r of R){if(r.m&&w.startsWith(r.m,i)&&left(r.l,w,i-1)&&right(r.x,w,i+r.m.length)){if(r.p)for(const p of r.p.split(" "))o.push({p,st:0});i+=r.m.length;hit=1;break}}if(!hit)i++}
 const v=o.filter(x=>VOWELS.has(x.p));if(v.length){(v.length>2?v[v.length-3]:v[0]).st=1}return o}
function pronounce(raw){const w=raw.toLowerCase();let d=DICT.get(w);if(d)return{ph:unpack(d),src:"dictionary"};
 if(/^[A-Z]{2,5}$/.test(raw)&&(!/[AEIOUY]/.test(raw)||raw.length<=3)||/^[b-hj-z]$/i.test(raw)||!/[aeiouy]/.test(w)){const o=[];for(const c of w)if(LET[c])o.push(...parseArp(LET[c]));return{ph:o,src:"spelled"}}
 const voiced=p=>!["P","T","K","F","TH"].includes(p);
 const add=(b,suf)=>{const e=DICT.get(b);if(!e)return null;const u=unpack(e),l=u[u.length-1].p;
  if(suf==="s")u.push(...(["S","Z","SH","ZH","CH","JH"].includes(l)?parseArp("IH0 Z"):[{p:voiced(l)?"Z":"S",st:0}]));
  if(suf==="ed")u.push(...(l==="T"||l==="D"?parseArp("IH0 D"):[{p:["P","K","F","TH","S","SH","CH"].includes(l)?"T":"D",st:0}]));
  if(suf==="ing")u.push(...parseArp("IH0 NG"));if(suf==="er")u.push({p:"ER",st:0});if(suf==="ly")u.push(...parseArp("L IY0"));return u};
 for(const[re,s,alts]of[[/'s$|s'$/,"s",[""]],[/es$/,"s",["","e"]],[/s$/,"s",[""]],[/ed$/,"ed",["","e"]],[/ing$/,"ing",["","e"]],[/er$/,"er",["","e"]],[/ly$/,"ly",[""]]])if(re.test(w))for(const a of alts){const u=add(w.replace(re,"")+a,s);if(u)return{ph:u,src:"dictionary + suffix"}}
 for(let k=w.length-3;k>=3;k--){const a=DICT.get(w.slice(0,k)),b=DICT.get(w.slice(k));if(a&&b){const ub=unpack(b);ub.forEach(x=>{if(x.st===1)x.st=2});return{ph:[...unpack(a),...ub],src:"compound"}}}
 return{ph:lts(w),src:"rules"}}
// Japanese kana -> phonemes, one entry per mora
const KANA={};{const V={a:"AA",i:"IY",u:"UW",e:"EH",o:"AO"},rows=[["\u3042\u3044\u3046\u3048\u304a",""],["\u304b\u304d\u304f\u3051\u3053","K"],["\u304c\u304e\u3050\u3052\u3054","G"],["\u3055\u3057\u3059\u305b\u305d","S",{i:"SH"}],["\u3056\u3058\u305a\u305c\u305e","Z",{i:"JH"}],["\u305f\u3061\u3064\u3066\u3068","T",{i:"CH",u:"T S"}],["\u3060\u3062\u3065\u3067\u3069","D",{i:"JH",u:"Z"}],["\u306a\u306b\u306c\u306d\u306e","N"],["\u306f\u3072\u3075\u3078\u307b","HH",{u:"F"}],["\u3070\u3073\u3076\u3079\u307c","B"],["\u3071\u3074\u3077\u307a\u307d","P"],["\u307e\u307f\u3080\u3081\u3082","M"],["\u3089\u308a\u308b\u308c\u308d","L"]];for(const[s,c,x]of rows)[..."aiueo"].forEach((v,i)=>KANA[s[i]]=[(x&&x[v])||c,v]);Object.assign(KANA,{"\u3084":["Y","a"],"\u3086":["Y","u"],"\u3088":["Y","o"],"\u308f":["W","a"],"\u3092":["","o"],"\u3094":["V","u"]});KANA.V=V}
const KSM={"\u3083":"a","\u3085":"u","\u3087":"o","\u3041":"a","\u3043":"i","\u3045":"u","\u3047":"e","\u3049":"o"};
function morae(s){const h=[...s.normalize("NFC")].map(c=>{const k=c.charCodeAt(0);return k>=0x30a1&&k<=0x30f6?String.fromCharCode(k-0x60):c});const o=[];let v="a";for(let i=0;i<h.length;i++){const c=h[i];if(c==="\u3093"){o.push({k:c,ph:[{p:"N",st:0}]});continue}if(c==="\u30fc"){o.push({k:"-",ph:[{p:KANA.V[v],st:1}]});continue}const e=KANA[c];if(!e)continue;let[C,w]=e,k=c;const sm=KSM[h[i+1]];if(sm){k+=h[++i];const pal=/[\u3083\u3085\u3087]/.test(h[i]);if(!C&&w==="u")C="W";w=sm;if(pal&&!/^(SH|CH|JH)$/.test(C))C+=" Y"}v=w;o.push({k,ph:[...(C?C.trim().split(" ").map(p=>({p,st:0})):[]),{p:KANA.V[w],st:1}]})}return o}
const isKana=s=>/^[\u3041-\u3096\u30a1-\u30fc]+$/.test(s);
// "Letters of Otolum": the American column of C. S. Rafinesque's 1832 table, reprinted in Priest's American Antiquities, 1833.
// Code points U+E100 + sound*8 + form, drawn by otolum/font.py. The sounds are the table's; the script they were read from is Maya.
const OTS="AA EH IY OW UW L M N R B P K D T G V F S SH TH Z".split(" "),isOt=s=>/^[\ue100-\ue1a7]+$/.test(s);
function otWord(s){const ph=[...s].map(c=>({p:OTS[(c.charCodeAt(0)-0xe100)>>3],st:0}));let v=0;for(const x of ph)if(VOWELS.has(x.p))x.st=v++?2:1;if(!v)ph.splice(1,0,{p:"AH",st:1});return ph}
// The runes of Verne's parchment, 1864: U+E1B0 + letter. They spell Latin, so they are read with Latin sounds:
// i and u before a vowel become y and w, doubled consonants are said once, and the last syllable but one is stressed.
const RUL="abcdefgiklmnorstuMisaka",RUP={a:"AA",b:"B",c:"K",d:"D",e:"EH",f:"F",g:"G",i:"IY",k:"K",l:"L",m:"M",n:"N",o:"OW",r:"R",s:"S",t:"T",u:"UW",M:"M"},isRu=s=>/^[\ue1b0-\ue1c6]+$/.test(s);
function ruWord(s){const c=[...s].map(x=>RUL[x.charCodeAt(0)-0xe1b0]),V=x=>x&&"aeiou".includes(x),ph=[];c.forEach((x,i)=>{let p=RUP[x];if((x==="i"||x==="u")&&V(c[i+1])&&(!i||V(c[i-1])&&!/^[YW]$/.test(ph[ph.length-1].p)))p=x==="i"?"Y":"W";if(ph.length&&ph[ph.length-1].p===p&&!VOWELS.has(p))return;ph.push({p,st:0})});const v=ph.filter(x=>VOWELS.has(x.p));v.forEach((x,i)=>x.st=i===Math.max(0,v.length-2)?1:2);if(!v.length)ph.splice(1,0,{p:"AH",st:1});return ph}
// Real runes, read the Norse way. Sounds shift with their neighbours as they did in speech:
// f and th soften between vowels, g b d soften after vowels in the oldest runes, k t b turn to g d b after a nasal,
// i and u before a vowel glide. The first syllable is stressed. A mark U+E1D0+k after a rune picks its k-th other sound.
const isNorse=s=>/^[\u16a0-\u16f8\ue1d0-\ue1d7]+$/.test(s);
function norseWord(s,age){age=age||runeAge(s);const r=[];for(const c of s){const k=c.charCodeAt(0)-0xe1d0;if(k>=0){if(r.length)r[r.length-1].k=k}else if(RUNES[c])r.push({c,k:0})}
 const base=x=>x?x.k?RUNES[x.c].s[x.k]||RUNES[x.c].s[0]:runeSays(x.c,age)[1]:"",V=x=>VOWELS.has(base(x)),nas=x=>/^(N|NG|M)$/.test(base(x)),old=age==="eld",ph=[];
 r.forEach((x,i)=>{const a=r[i-1],b=r[i+1],v=V(a),w=V(b);let p=base(x);
  if(p==="@"){for(const q of norseSpelling(RUNES[x.c].n))ph.push({p:q,st:0});return}if(p==="_")return;
  if(!x.k){if(p==="F"&&v&&w&&!old)p="V";else if(p==="TH"&&v&&(w||!b)&&!old)p="DH";else if(p==="TH"&&v&&b&&!old&&/^(RR|RZ|L|M|N)$/.test(base(b)))p="DH";
   else if(old&&p==="G"&&a&&!nas(a))p="GH";else if(old&&p==="B"&&a&&!nas(a))p="BH";else if(old&&p==="D"&&a&&!nas(a)&&base(a)!=="L")p="DH";
   else if(!old&&p==="K"&&nas(a))p="G";else if(!old&&p==="T"&&base(a)==="N")p="D";
   else if(p==="N"&&/^(K|G)$/.test(base(b)))p="NG";
   else if((p==="UW"||p==="IY")&&w&&(!a||v&&!/^[YW]$/.test(ph[ph.length-1]?.p)))p=p==="UW"?"W":"Y"}
  for(const q of p.split("_")){if(ph.length&&ph[ph.length-1].p===q)continue;ph.push({p:q,st:0})}});
 let n=0;for(const x of ph)if(VOWELS.has(x.p))x.st=n++?2:1;if(!n&&ph.length)ph.splice(1,0,{p:"AH",st:1});return ph}
// words: [{text,ph,src,pause,end}]
function analyze(text,over={}){
 const out=[];const parts=text.replace(/[\u16eb\u16ec]/g," ").replace(/\u16ed/g,". ").replace(/[\u3001\uff0c]/g,", ").replace(/[\u3002\uff0e]/g,". ").replace(/\uff1f/g,"? ").replace(/\uff01/g,"! ").split(/(\[\[[^\]]*\]\]|[\u3041-\u3096\u30a1-\u30fc]+|[\ue100-\ue1a7]+|[\ue1b0-\ue1c6]+|[\u16a0-\u16f8\ue1d0-\ue1d7]+)/);
 const age=runeAge(text);for(const part of parts){if(isNorse(part)){const o=over[part],ph=o?parseArp(o):norseWord(part,age);if(ph.length)out.push({text:part,ph,src:o?"your edit":"runes",end:""});continue}if(isOt(part)||isRu(part)){const ru=isRu(part);const o=over[part];out.push({text:part,ph:o?parseArp(o):ru?over["@ru"]==="la"?ruWord(part):norseWord([...part].map(x=>VERNE_NORSE[x.charCodeAt(0)-0xe1b0]).join(""),"verne"):otWord(part),src:o?"your edit":ru?"Verne's parchment":"the 1832 table",end:""});continue}if(isKana(part)){const ph=morae(part).flatMap(m=>m.ph);if(ph.length)out.push({text:part,ph,src:"kana",end:""});continue}const m=/^\[\[([^\]]*)\]\]$/.exec(part);
  if(m){const ph=parseArp(m[1]);if(ph.length)out.push({text:"[["+m[1].trim()+"]]",ph,src:"typed phonemes",end:""});continue}
  const t=normalize(part);const re=/[A-Za-z']+|[.!?]+|[,;:()\n]|"/g;let x;
  while(x=re.exec(t)){const w=x[0];if(/[A-Za-z]/.test(w)){const c=w.replace(/^'+|'+$/g,m=>"");if(!c)continue;const k=c.toLowerCase();const o=over[k];const p=o?{ph:parseArp(o),src:"your edit"}:pronounce(c);if(p.ph.length)out.push({text:k,...p,end:""})}
   else if(out.length&&w!=='"'){const l=out[out.length-1];const e=/\?/.test(w)?"?":/!/.test(w)?"!":/\./.test(w)?".":",";if(!l.end||l.end===",")l.end=e}}}
 for(let i=0;i<out.length;i++){const w=out[i],n=out[i+1];if(w.text==="the"&&n&&VOWELS.has(n.ph[0].p)&&w.src==="dictionary")w.ph=parseArp("DH IY0");if(w.text==="a"&&w.src==="dictionary")w.ph=parseArp("AH0");w.func=FUNC.has(w.text)}
 if(out.length&&!out[out.length-1].end)out[out.length-1].end=".";return out}
// inherent / minimum durations in ms
const DUR={AA:[230,90],AE:[220,80],AH:[135,55],AO:[235,95],AW:[250,100],AY:[245,120],B:[80,60],CH:[110,75],D:[70,50],DH:[50,30],EH:[150,65],ER:[180,75],EY:[190,90],F:[105,75],G:[80,60],HH:[75,30],IH:[130,50],IY:[160,60],JH:[95,70],K:[90,60],L:[75,40],M:[75,55],N:[65,45],NG:[90,55],OW:[210,85],OY:[270,140],P:[95,60],R:[80,40],S:[115,70],SH:[120,80],T:[80,50],TH:[95,60],UH:[145,60],UW:[190,70],V:[65,45],W:[75,50],Y:[60,40],Z:[85,50],ZH:[80,50],EE:[180,80],OO:[190,80],UE:[170,70],OE:[180,80],AN:[220,90],RR:[95,75],RZ:[100,80],GH:[80,55],BH:[75,50],X:[110,75]};
function segments(words,c){
 const segs=[];let syl=0;const rate=c.rate||1;
 words.forEach((w,wi)=>{const ph=w.ph;const lastV=ph.map(x=>VOWELS.has(x.p)).lastIndexOf(true);const nV=ph.filter(x=>VOWELS.has(x.p)).length;
  ph.forEach((x,i)=>{const[inh,min]=DUR[x.p];let f=1;const vow=VOWELS.has(x.p);const fin=w.end&&i>=lastV;
   if(vow){if(fin)f*=1.35;if(!x.st)f*=.6;else if(x.st===2)f*=.85;if(w.func)f*=.72;if(nV>1&&i!==lastV)f*=.85;if(nV>2)f*=.9;const n=ph[i+1];if(n&&["P","T","K","CH","F","S","TH","SH"].includes(n.p))f*=.78;else if(n&&["V","Z","DH","ZH"].includes(n.p))f*=1.12}
   else{if(fin)f*=1.2;const a=ph[i-1],b=ph[i+1];if(a&&!VOWELS.has(a.p)&&b&&!VOWELS.has(b.p))f*=.6;else if(a&&!VOWELS.has(a.p)||b&&!VOWELS.has(b.p))f*=.75;if(!x.st&&w.func)f*=.9}
   const d=((inh-min)*Math.max(f-.15,.05)+min*Math.min(1,.6+f*.4))/rate;
   if(vow)syl++;
   segs.push({p:x.p,st:w.func&&x.st===1?.5:x.st===1?1:x.st===2?.6:0,dur:Math.max(d,18/Math.sqrt(rate)),w:wi,syl:vow?syl-1:-1,first:i===0,last:i===ph.length-1})});
  if(w.end){const big=w.end!==",";segs.push({p:"_",dur:(wi===words.length-1?120:big?380:190)*(c.pause??1)/Math.sqrt(rate)+10,w:wi,end:w.end,syl:-1})}});
 segs.unshift({p:"_",dur:40,w:0,syl:-1});
 let t=0;for(const s of segs){s.t=t;t+=s.dur}return{segs,dur:t,syls:syl}}
const NOTE={c:0,d:2,e:4,f:5,g:7,a:9,b:11};
function parseMelody(s){const o=[];for(const t of(s||"").trim().split(/[\s,|]+/)){if(!t)continue;if(t==="-"||t==="_"){o.push(o.length?o[o.length-1]:null);continue}const m=/^([a-g])([#b]?)(-?\d)?$/i.exec(t);if(m)o.push(12*((m[3]===undefined?3:+m[3])+1)+NOTE[m[1].toLowerCase()]+(m[2]==="#"?1:m[2]==="b"?-1:0))}return o.filter(x=>x!==null)}
const midi=n=>440*2**((n-69)/12);
// pitch targets -> continuous contour (Hz) sampled every 5 ms
function contour(S,words,c,draw){
 const N=Math.ceil(S.dur/5)+1,f=new Float32Array(N),pts=[];const base=c.pitch||110,rng=c.intonation??1;const mel=parseMelody(c.melody);
 let a=0;const segs=S.segs;
 while(a<segs.length){let b=a;while(b<segs.length&&!segs[b].end)b++;b=Math.min(b,segs.length-1);const t0=segs[a].t,t1=segs[b].t,end=segs[b].end||".";const len=Math.max(t1-t0,1);
  pts.push([t0,2]);const vs=segs.slice(a,b).filter(s=>s.syl>=0);const lastSt=[...vs].reverse().find(s=>s.st>=.6)||vs[vs.length-1];
  for(const s of vs){const x=(s.t-t0)/len;const decl=3-4.2*x;const acc=s.st>=1?3.6-1.2*x:s.st>=.6?1.6:s.st>0?.4:-.6;pts.push([s.t+s.dur*.35,decl+acc+(end==="!"?1.5*s.st:0)]);if(s.st>=.6)pts.push([s.t+s.dur*.95,decl+acc*.35]);
   if(s===lastSt){if(end==="?"){pts.push([s.t+s.dur*.5,-1]);pts.push([t1,8])}else if(end===",")pts.push([t1,1.5]);else{pts.push([s.t+s.dur*.9,-2.5]);pts.push([t1,-5])}}}
  a=b+1}
 pts.sort((p,q)=>p[0]-q[0]);let k=0;
 for(let i=0;i<N;i++){const t=i*5;while(k<pts.length-2&&pts[k+1][0]<=t)k++;const p=pts[k]||[0,0],q=pts[k+1]||p;const u=q[0]>p[0]?Math.min(1,Math.max(0,(t-p[0])/(q[0]-p[0]))):0;const s=u*u*(3-2*u);f[i]=p[1]+(q[1]-p[1])*s}
 const g=new Float32Array(N);let y=f[0];for(let i=0;i<N;i++){y+=(f[i]-y)*.35;g[i]=y}
 const out=new Float32Array(N);
 if(mel.length){let cur=midi(mel[0]),si=0;const von=segs.filter(s=>s.syl>=0);const gl=Math.exp(-5/Math.max(1,c.glide??25));
  for(let i=0;i<N;i++){const t=i*5;while(si<von.length-1&&von[si+1].t-45<=t)si++;const tg=midi(mel[(von[si]?.syl||0)%mel.length]);cur=tg+(cur-tg)*gl;out[i]=cur*2**(Math.log2(base/110))}}
 else for(let i=0;i<N;i++)out[i]=base*2**(g[i]*rng/12);
 let r=0,rn=0;let seed=12345;const rnd=()=>(seed=(seed*1103515245+12345)&0x7fffffff)/0x7fffffff*2-1;
 for(let i=0;i<N;i++){const t=i*5/1000;if(i%12===0)rn=rnd();r+=(rn-r)*.12;let st=(c.vibDepth||0)*Math.sin(2*Math.PI*(c.vibRate||5.5)*t)+r*(c.wobble||0)*6;if(draw&&draw.length)st+=draw[Math.min(draw.length-1,Math.floor(i/(N)*draw.length))]||0;out[i]=Math.min(900,Math.max(30,out[i]*2**(st/12)))}
 return out}
