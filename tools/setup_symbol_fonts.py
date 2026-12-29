"""Builds the fallback fonts for letters and symbols a reading font lacks.
Usage: setup_symbol_fonts.py OUTPUT_DIR Gentium-Regular.ttf DejaVuSerif.ttf DejaVuSans.ttf"""
from fontTools.ttLib import TTFont
from fontTools import subset
from fontTools.merge import Merger, Options
from fontTools.ttLib.scaleUpem import scale_upem
import sys,os,tempfile
def cmap(f): return set(TTFont(f).getBestCmap())
G,S,N=sys.argv[2:5]
letters=set(range(0x100,0x370))|set(range(0x370,0x400))|set(range(0x400,0x460))|set(range(0x490,0x4a0))|set(range(0x1e00,0x2000))
sym=(set(range(0x2010,0x205f))-set(range(0x2028,0x202f)))|set(range(0x2070,0x2100))|set(range(0x2100,0x2500))|set(range(0x25a0,0x27c0))|set(range(0x27e0,0x2800))|set(range(0x2900,0x2980))|set(range(0x29b0,0x2a10))|set(range(0x2a70,0x2aa0))|set(range(0x2b00,0x2b60))|{0xb5,0xac,0xb1,0xd7,0xf7,0xfffd}
done=set();parts=[]
for i,(f,want) in enumerate(((G,letters|(sym&set(range(0x2010,0x2300)))),(S,sym),(N,sym))):
    u=(want&cmap(f))-done; done|=u
    o=subset.Options(); o.layout_features=[]; o.hinting=False; o.notdef_outline=False; o.glyph_names=False; o.name_IDs=[]; o.drop_tables+=['GSUB','GPOS','GDEF','kern','MATH','FFTM','Feat','Glat','Gloc','Silf','Sill','meta','DSIG','cvt ','fpgm','prep','gasp']
    font=subset.load_font(f,o); s=subset.Subsetter(o); s.populate(unicodes=u); s.subset(font)
    p=os.path.join(tempfile.gettempdir(),f'symbols{i}.ttf'); font.save(p); parts.append(p); print(f.split('/')[-1],len(u),os.path.getsize(p))
def finish(m,out,family,lic,copy):
    if m['head'].unitsPerEm!=1000: scale_upem(m,1000)
    n=m['name']; n.names=[]
    for i,v in ((0,copy),(1,family),(2,'Regular'),(4,family+' Regular'),(6,family.replace(' ','')+'-Regular'),(13,lic)): n.setName(v,i,3,1,0x409)
    m['post'].formatType=3.0; m.save(out); print(out,len(m.getBestCmap()),os.path.getsize(out))
d=sys.argv[1]
finish(TTFont(parts[0]),d+'/PicoPageLetters-Regular.ttf','Pico Page Letters','SIL Open Font License 1.1','Copyright (c) 2003-2022 SIL International. Modified subset, renamed for Pico Page.')
m=Merger().merge(parts[1:])
for t in m['cmap'].tables:
    if 0x25CE in t.cmap: t.cmap[0x29BE]=t.cmap[0x25CE]
finish(m,d+'/PicoPageSymbols-Regular.ttf','Pico Page Symbols','DejaVu Fonts License','Copyright (c) 2003 by Bitstream, Inc. DejaVu changes are in public domain. Modified subset, renamed for Pico Page.')
