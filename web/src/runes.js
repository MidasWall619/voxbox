// SPDX-License-Identifier: AGPL-3.0-or-later
// Every rune in Unicode (U+16A0-16F8, 89 of them) with the sounds it stood for. Used by the engine and the keys.
// [rune, letter, sounds (first is the usual one, "|" between readings), name]. Names with * are reconstructed.
// Sounds English lacks: EE e, OO o (pure vowels), UE y, OE \u00f8, AN nasal a, RR trilled r, RZ the r/z sound \u0280, GH soft g, BH soft b, X as in loch.
const RUNE_ROWS=`ᚠ f F|V fé
ᚡ v V dotted_fé
ᚢ u UW|OO|UE|OE|W úr
ᚣ y UE yr
ᚤ y UE dotted_úr
ᚥ w W dotted_úr
ᚦ þ TH|DH þurs
ᚧ ð DH dotted_þurs
ᚨ a AA *ansuz
ᚩ o OO ōs
ᚪ a AA āc
ᚫ æ AE æsc
ᚬ ą AN|OO|AE áss
ᚭ ą AN|OO áss
ᚮ o OO óss
ᚯ ø OE dotted_óss
ᚰ ǫ AO dotted_óss
ᚱ r RR reið
ᚲ k K *kaunan
ᚳ c CH|K cēn
ᚴ k K|G|NG kaun
ᚵ g G|GH dotted_kaun
ᚶ ŋ NG dotted_kaun
ᚷ g G|GH *gebō
ᚸ g G gār
ᚹ w W *wunjō
ᚺ h HH|X *hagalaz
ᚻ h HH|X hægl
ᚼ h HH|GH hagall
ᚽ h HH|GH hagall
ᚾ n N|NG nauðr
ᚿ n N|NG nauðr
ᛀ n N dotted_nauðr
ᛁ i IY|EE|Y íss
ᛂ e EE|AE dotted_íss
ᛃ j Y *jēra
ᛄ j Y gēr
ᛅ a AA|AE|EE ár
ᛆ a AA ár
ᛇ ï IH|IY|X *īwaz
ᛈ p P *perþō
ᛉ z RZ|Z *algiz
ᛊ s S *sōwilō
ᛋ s S|Z sól
ᛌ s S|Z sól
ᛍ c S|T_S dotted_sól
ᛎ z S|Z dotted_sól
ᛏ t T|D týr
ᛐ t T|D týr
ᛑ d D|DH dotted_týr
ᛒ b B|BH|P bjarkan
ᛓ b B|P bjarkan
ᛔ p P dotted_bjarkan
ᛕ p P plástr
ᛖ e EE *ehwaz
ᛗ m M *mannaz
ᛘ m M maðr
ᛙ m M maðr
ᛚ l L lǫgr
ᛛ l L dotted_lǫgr
ᛜ ŋ NG *ingwaz
ᛝ ŋ NG ing
ᛞ d D|DH *dagaz
ᛟ o OO *ōþila
ᛠ ea AE_AA ēar
ᛡ io IY_OO īor
ᛢ q K_W cweorþ
ᛣ k K calc
ᛤ k K calc
ᛥ st S_T stān
ᛦ ʀ RZ|UE ýr
ᛧ ʀ RZ|UE ýr
ᛨ y UE|RZ ýr
ᛩ q K_W kú
ᛪ x K_S ex
᛫ · _ dot
᛬ : _ two_dots
᛭ + _ cross
ᛮ 17 @ árlaug
ᛯ 18 @ tvímaðr
ᛰ 19 @ belgþórr
ᛱ k K modern_k
ᛲ sh SH modern_sh
ᛳ oo UW modern_oo
ᛴ o OO ōs
ᛵ i IY īs
ᛶ e EE eh
ᛷ a AA āc
ᛸ æ AE æsc`.split("\n").map(r=>{const[c,l,s,n]=r.split(" ");return[c,l,s.split("|"),n.replace(/_/g," ")]});
const RUNES=Object.fromEntries(RUNE_ROWS.map(r=>[r[0],{l:r[1],s:r[2],n:r[3]}]));
const RUNE_SETS={eld:"ᚠᚢᚦᚨᚱᚲᚷᚹᚺᚾᛁᛃᛇᛈᛉᛊᛏᛒᛖᛗᛚᛜᛞᛟ",vik:"ᚠᚢᚦᚬᚱᚴᚼᚾᛁᛅᛋᛏᛒᛘᛚᛦᚭᚽᚿᛆᛌᛐᛓᛙᛧ",med:"ᛆᛒᛍᛑᚧᛂᚠᚡᚵᚼᛁᚴᛚᛘᚿᚮᛔᛕᛩᚱᛌᛋᛐᛏᚢᚥᚦᛪᛦᛨᚤᛎᛅᚯᚰᚶᛀᛛ",oth:"ᚣᚩᚪᚫᚳᚸᚻᛄᛝᛠᛡᛢᛣᛤᛥᛮᛯᛰᛱᛲᛳᛴᛵᛶᛷᛸ᛫᛬᛭"};
// some runes changed value over time: this is what they say in each row
const RUNE_AGE={verne:{"ᛅ":["æ","AE"]},med:{"ᛅ":["æ","AE"],"ᚭ":["o","OO"],"ᛦ":["y","UE"],"ᛧ":["y","UE"]},eld:{"ᚠ":["f","F"]}};
const ELDER_ONLY=/[ᚨᚲᚷᚹᚺᛃᛇᛈᛉᛊᛖᛗᛜᛞᛟ]/,STUNG=/[ᚡᚤᚥᚧᚮᚯᚰᚵᚶᛀᛂᛍᛎᛑᛔᛕᛛᛨᛩᛪ]/;
const runeAge=w=>ELDER_ONLY.test(w)?"eld":STUNG.test(w)||/ᛅ/.test(w)&&/ᛆ/.test(w)?"med":"vik";
const runeSays=(c,age)=>RUNE_AGE[age]?.[c]||[RUNES[c].l,RUNES[c].s[0]];
// spelling of Old Norse (and the reconstructed names) to sounds
function norseSpelling(t){const M={a:"AA",á:"AA",ā:"AA",æ:"AE",ǫ:"AO",ą:"AN",e:"EE",é:"EE",ē:"EE",i:"IY",í:"IY",ī:"IY",o:"OO",ó:"OO",ō:"OO",ø:"OE",u:"UW",ú:"UW",ū:"UW",y:"UE",ý:"UE",b:"B",c:"K",d:"D",ð:"DH",f:"F",g:"G",h:"HH",j:"Y",k:"K",l:"L",m:"M",n:"N",p:"P",q:"K",r:"RR",s:"S",t:"T",þ:"TH",v:"V",w:"W",x:"K S",z:"RZ"},o=[];for(const c of t.toLowerCase().replace(/ei/g,"\u0001").replace(/au/g,"\u0002").replace(/ng/g,"\u0003"))for(const p of(c==="\u0001"?"EY":c==="\u0002"?"AW":c==="\u0003"?"NG G":M[c]||"").split(" "))if(p&&(o[o.length-1]!==p))o.push(p);return o}
// Verne's letters as the real runes they are drawn from or stand in for, for reading them the Norse way
const VERNE_NORSE="ᛆᛒᚴᚦᛅᚠᚵᛁᚴᛚᛘᚿᚮᛦᛋᛏᚢᛘᛁᛋᛆᚴᛆ";
