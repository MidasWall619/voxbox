# SPDX-License-Identifier: AGPL-3.0-or-later
# The font this makes also contains Noto Sans Runic, so the font file itself is under the SIL Open Font License 1.1.
"""Draws the 46 "Letters of Otolum" and the 18 runes of Verne's parchment, and packs them into a small web font.
Redrawn by hand from column 3 of C. S. Rafinesque, "Tabular View of the Compared Atlantic Alphabets & Glyphs of
Africa and America", Philadelphia 1832 (public domain). The runes follow the cryptogram printed in Jules Verne, Voyage au centre de la Terre, Paris, Hetzel, 1864, first printing, p. 12 (public domain).\nScan: Bibliotheque nationale de France, bpt6k1340157. r_odd is the one misshapen rune on that page; the key on p. 15 makes it an a.
Needs: pip install fonttools shapely brotli
Coordinates: x right, y down, 0-100."""
import math, sys, base64, os
from shapely.geometry import LineString, Polygon, Point
from shapely.ops import unary_union
from shapely import affinity
from fontTools.fontBuilder import FontBuilder
from fontTools.pens.ttGlyphPen import TTGlyphPen
W=8.5
def line(*p,w=W): return LineString(p).buffer(w/2,cap_style=2,join_style=1,quad_segs=6)
def arc(cx,cy,rx,a,b,ry=None,rot=0,w=W):
    ry=ry or rx; n=max(8,int(abs(b-a)/6)); pts=[(cx+rx*math.cos(math.radians(a+(b-a)*i/n)),cy+ry*math.sin(math.radians(a+(b-a)*i/n))) for i in range(n+1)]
    g=LineString(pts); g=affinity.rotate(g,rot,origin=(cx,cy)) if rot else g
    return g.buffer(w/2,cap_style=1,quad_segs=6)
def curve(*p,w=W,n=14):   # smooth line through points (Catmull-Rom)
    P=[p[0],*p,p[-1]]; o=[]
    for i in range(1,len(P)-2):
        a,b,c,d=P[i-1:i+3]
        for k in range(n):
            t=k/n; o.append(tuple(.5*(2*b[j]+(c[j]-a[j])*t+(2*a[j]-5*b[j]+4*c[j]-d[j])*t*t+(3*b[j]-a[j]-3*c[j]+d[j])*t**3) for j in(0,1)))
    o.append(p[-1]); return LineString(o).buffer(w/2,cap_style=1,quad_segs=6)
def blob(*p,n=10): # filled smooth outline
    P=[p[-1],*p,p[0],p[1]]; o=[]
    for i in range(1,len(P)-2):
        a,b,c,d=P[i-1:i+3]
        for k in range(n):
            t=k/n; o.append(tuple(.5*(2*b[j]+(c[j]-a[j])*t+(2*a[j]-5*b[j]+4*c[j]-d[j])*t*t+(3*b[j]-a[j]-3*c[j]+d[j])*t**3) for j in(0,1)))
    return Polygon(o).buffer(0)
ring=lambda x,y,r,ry=None,w=W:arc(x,y,r,0,360,ry,w=w)
def hand(): # palm at the left, four fingers pointing right, thumb up
    palm=blob((6,44),(22,34),(36,38),(50,50),(52,68),(40,82),(22,82),(6,74)); thumb=blob((26,42),(36,24),(52,14),(58,20),(46,36),(38,50))
    cut=curve((38,44),(44,58),(36,74),w=4)
    return unary_union([unary_union([palm,thumb]).difference(cut)]+[curve((56,y),(76,y-3+i),(98,y+1),w=5.5) for i,y in enumerate((42,53,64,75))])
def fish(eye,gap):
    b=blob((22,50),(40,33),(62,27),(84,36),(98,52),(82,64),(60,70),(38,62)); t=Polygon([(26,50),(2,28),(9,50),(2,74)])
    g=unary_union([b,t,Polygon([(44,34),(52,19),(62,30)])])
    g=g.difference(Point(84,46).buffer(eye))
    return g.difference(curve((70,34),(64,48),(70,63),w=4.5)) if gap else g
mir=lambda g:affinity.scale(g,-1,1,origin=(50,50))
U=lambda *g:unary_union(g)
F={
'a':[U(arc(44,50,42,-128,128),arc(50,37,13,-170,85),arc(50,63,13,-85,170)), U(arc(44,50,42,-82,82),arc(20,50,42,-72,72)), U(arc(40,50,42,-84,84),arc(34,62,15,-100,40)), U(arc(34,50,42,-84,84),arc(64,50,17,70,290))],
'e':[U(ring(50,50,42),Point(50,50).buffer(9)), U(ring(50,50,42),ring(50,50,19)), U(ring(50,50,46,31),arc(50,50,25,-60,250,14))],
'i':[line((50,6),(50,94),w=11), U(curve((66,6),(40,44),(22,66),(30,76),(44,74),(52,92)),curve((52,10),(62,4),(70,8),w=6)), curve((22,62),(26,82),(48,92),(70,80),(82,58),(70,46),(82,26),(66,6))],
'o':[arc(50,50,50,0,360,20,rot=-52), curve((10,94),(16,64),(44,24),(78,8),(94,22),(82,42),(52,54)), Polygon([(8,92),(40,72),(70,44),(86,18),(92,8),(96,20),(88,38),(64,62),(36,82)]).buffer(1.5)],
'u':[hand(),mir(hand())],
'l':[line((10,82),(44,18),(90,84)), U(ring(0,0,1)).intersection(Point(99,99).buffer(1)).union(LineString([(14,14),(86,14),(86,86),(14,86),(14,14),(86,14)]).buffer(W/2,cap_style=2,join_style=2)), U(LineString([(8,90),(8,12),(92,12),(92,90)]).buffer(W/2,cap_style=2,join_style=2),LineString([(34,90),(34,52),(66,52),(66,90)]).buffer(W/2,cap_style=2,join_style=2))],
'm':[fish(0.1,False),fish(6,True)],
'n':[curve((6,14),(14,56),(34,64),(56,44),(78,38),(90,52),(92,88)), U(curve((4,92),(22,70),(38,62)),curve((46,54),(60,38),(70,34)),curve((78,26),(88,14),(98,8)))],
'r':[line((4,92),(50,12),(58,74),(98,10)), U(curve((4,72),(24,44),(52,30)),curve((22,86),(40,56),(72,38)),curve((46,88),(62,64),(94,48))), U(curve((36,8),(28,32),(42,56),(34,92)),curve((62,12),(54,36),(70,60),(60,90)))],
'b':[ring(50,50,42), U(ring(50,50,42),line((8,50),(92,50),w=7)), U(ring(50,50,42),line((8,50),(92,50),w=7),line((50,8),(50,92),w=7)), U(ring(50,50,42),line((20,20),(80,80),w=7),line((80,20),(20,80),w=7))],
'k':[U(arc(40,50,42,-96,120),Point(22,76).buffer(9)), U(arc(44,50,42,-136,136),line((46,50),(84,50),w=7),Point(16,76).buffer(7)), U(arc(56,50,42,42,318),line((87,10),(87,34),w=10),line((87,66),(87,90),w=10))],
'd':[U(line((50,6),(50,94),w=11),line((6,50),(94,50),w=7)), U(line((12,8),(48,56),w=11),line((90,6),(26,94),w=7)), U(line((32,8),(32,94),w=11),line((28,12),(88,12),w=7))],
'g':[arc(50,50,30,0,360,30).union(Point(0,0).buffer(0)) and curve((20,88),(8,66),(22,34),(58,12),(90,14),(88,34),(62,40),(46,62),(38,86),(20,88)), U(curve((88,12),(56,44),(34,52),(14,40),(18,18),(38,14),(48,32),(38,50),(14,58),(6,78),(22,92),(44,80),(54,58)),curve((54,58),(68,72),(92,80)))],
'v':[U(line((10,10),(50,92),w=11),line((90,10),(48,92),w=7)), U(curve((50,6),(40,30),(14,52),(16,82),(38,90),(50,70)),curve((50,6),(60,30),(86,52),(84,82),(62,90),(50,70))), U(LineString([(8,12),(92,12),(50,92),(8,12),(92,12)]).buffer(W/2,join_style=1),line((26,42),(74,42),w=7))],
's':[U(arc(54,27,20,-30,-330),arc(54,71,24,0,360)), U(ring(28,50,24),ring(72,50,24),line((50,4),(50,96),w=7)), U(ring(50,50,34),line((2,50),(98,50),w=7))],
't':[U(line((12,12),(12,88),w=11),line((50,12),(50,88),w=11),line((88,12),(88,88),w=11),line((7,86),(93,86))), U(line((10,14),(90,14)),line((16,14),(86,86),w=11),line((10,86),(90,86),w=7)), U(curve((12,10),(16,66),(50,90),(84,66),(88,10)),line((50,8),(50,90),w=11))],
}
CH=['a','e','i','o','u','l','m','n','r','b','k','d','g','v','s','t']
assert sum(len(F[c]) for c in CH)==46
# sound -> character. Six characters carry two sounds in the table (B.p, D.t, V.f, S.sh, Th.z; C.k is one here).
SO=['a','e','i','o','u','l','m','n','r','b','b','k','d','d','g','v','v','s','s','t','t']
st=lambda x:line((x,3),(x,97),w=11)
serif=lambda g,x,x2=None:U(g,line((x-19,5),(x+19,5),w=9),line(((x2 or x)-19,95),((x2 or x)+19,95),w=9))
RM=U(line((50,54),(11,5),w=10),line((50,54),(89,5),w=10)); RR=U(curve((50,52),(22,64),(12,95),w=10),curve((50,52),(78,64),(88,95),w=10))
RU={'a':U(st(62),line((63,7),(20,46),w=10)),'b':U(st(26),curve((26,7),(70,12),(70,40),(30,48),w=10),curve((30,48),(80,56),(78,88),(26,93),w=10)),'c':U(st(30),line((32,58),(84,5),w=10)),
'd':U(st(26),curve((28,34),(62,38),(80,56),(62,80),(28,92),w=10)),'e':U(st(50),line((8,70),(92,30),w=10)),'f':U(st(28),line((28,26),(86,8),w=10),line((28,60),(84,44),w=10)),'g':U(st(64),line((22,52),(64,93),w=10)),
'i':st(50),'k':U(st(30),line((30,18),(86,7),w=10)),'l':U(st(30),line((31,8),(78,58),w=10)),'m':U(st(50),RM),'n':U(st(30),line((31,46),(86,95),w=10)),'o':U(st(28),line((30,30),(80,54),w=10),line((30,66),(80,90),w=10)),
'r':U(st(50),RR),'s':LineString([(20,3),(20,66),(80,30),(80,97)]).buffer(5.5,cap_style=2,join_style=1),'t':U(st(50),line((50,6),(10,46),w=10),line((50,6),(90,46),w=10)),'u':LineString([(22,97),(22,8),(78,38),(78,97)]).buffer(5.5,cap_style=2,join_style=1),'M':U(st(50),RM,RR)}
RO=[*'abcdefgiklmnorstuM']; CAPS={'I':serif(RU['i'],50),'S':serif(RU['s'],20,80),'A':serif(RU['a'],62),'K':serif(RU['c'],30)}   # the four letters printed with serifs, as capitals
def glyph(g):
    pen=TTGlyphPen(None); g=affinity.affine_transform(g.simplify(.18),[8,0,0,-8,80,760])
    for p in (g.geoms if g.geom_type.startswith('Multi') else [g]):
        for k,r in enumerate([p.exterior,*p.interiors]):
            c=[(round(x),round(y)) for x,y in r.coords[:-1]]
            if r.is_ccw==(k==0): c.reverse()   # outer clockwise, holes the other way
            if len(c)<3: continue
            pen.moveTo(c[0]); [pen.lineTo(q) for q in c[1:]]; pen.closePath()
    return pen.glyph()
if __name__=='__main__':
    names=['.notdef']; gl={'.notdef':TTGlyphPen(None).glyph()}; cmap={}
    for c in CH:
        for i,g in enumerate(F[c]): n=f'{c}{i+1}'; names.append(n); gl[n]=glyph(g)
    for s,c in enumerate(SO):
        for i in range(len(F[c])): cmap[0xE100+s*8+i]=f'{c}{i+1}'
    for i,(n,g) in enumerate([*[(f'r_{c}',RU[c]) for c in RO],*[(f'R_{c}',CAPS[c]) for c in 'ISAK'],('r_odd',mir(RU['u']))]): names.append(n); gl[n]=glyph(g); cmap[0xE1B0+i]=n
    for k in range(1,8): gl[f'alt{k}']=glyph(affinity.translate(Point(0,0).buffer(7),-60,112)); names.append(f'alt{k}'); cmap[0xE1D0+k]=f'alt{k}'
    # the real runes, U+16A0-16F8, from Noto Sans Runic
    from fontTools.ttLib import TTFont
    noto=TTFont(os.path.join(os.path.dirname(os.path.abspath(__file__)),'noto-runic.woff2')); gs=noto.getGlyphSet(); wide={}
    from fontTools.pens.recordingPen import DecomposingRecordingPen
    for u,g in noto.getBestCmap().items():
        if 0x16a0<=u<=0x16f8:
            n=f'u{u:X}'; pen=TTGlyphPen(None); rec=DecomposingRecordingPen(gs); gs[g].draw(rec); rec.replay(pen); gl[n]=pen.glyph(); names.append(n); cmap[u]=n; wide[n]=gs[g].width
    fb=FontBuilder(1000,isTTF=True); fb.setupGlyphOrder(names); fb.setupCharacterMap(cmap); fb.setupGlyf(gl)
    fb.setupHorizontalMetrics({n:(wide[n] if n in wide else 0 if n.startswith('alt') else 960 if n!='.notdef' else 500,gl[n].xMin if hasattr(gl[n],'xMin') else 0) for n in names}); fb.setupHorizontalHeader(ascent=820,descent=-180)
    fb.setupNameTable(dict(familyName='VoxBox Old Letters',styleName='Regular')); fb.setupOS2(sTypoAscender=820,sTypoDescender=-180,usWinAscent=820,usWinDescent=180); fb.setupPost()
    d=os.path.dirname(os.path.abspath(__file__)); fb.font.flavor='woff2'; fb.save(d+'/otolum.woff2'); print(os.path.getsize(d+'/otolum.woff2'),'bytes',len(cmap),'codes')
