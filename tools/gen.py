# Makes src/data.h from the tables read out of the game's files (names, hashes and shapes only, no pictures).
import json,sys,struct,re,glob,subprocess
S=sys.argv[2].replace('\\','/').rstrip('/')+'/'   # usage: gen.py <vicerpf.exe> <work folder with the unpacked game xml, menu.json and spots.json>
M=json.load(open(S+'stickerphoto/menu.json')); sp=json.load(open(S+'stickerphoto/spots.json')); P,cars=sp['P'],sp['cars']
L=open(glob.glob(S+'stickers/out/**/sticker_layout_presets.zmt.xml',recursive=True)[0],encoding='utf-8').read()
half=lambda a,b:struct.unpack('<I',struct.pack('<ee',float(a),float(b)))[0]
SZ={}
for b in re.split(r'<Item type="_0xB0DD20CB">',L)[1:]:
    n=re.search(r'<_0xACEC22BE>(\w+)',b)[1]; SZ[n]=[]
    for q in re.split(r'<Item type="_0xE2D9C73A">',b)[1:]:
        f=lambda k:re.search('<_0x'+k+r'[^>]*>([^<]*)<',q)[1]
        SZ[n].append((half(f('9D2FF2B1'),f('8EED562C')),half(f('26BAB388'),f('79DD59CC'))))
names={l[:8]:l[9:].strip() for l in open('tools/names.txt',encoding='utf-8') if l.strip()}
v=subprocess.run([sys.argv[1],'hash','name64',*sorted(cars)],capture_output=True,text=True).stdout.split()
h64=dict(zip(sorted(cars),v)); assert len(v)==len(cars),(len(v),v[:4]); assert h64['banshee'].lower().replace('0x','')=='4892be1f9e76de37',h64['banshee']
base=S+'codex-stickers/work/all/packs.rpf/packs/base/data/vehicles/vehicle_metadata.rpf/'
o=['// Made by tools/gen.py. Game data: hashes, names of our own, and shapes.','#pragma once','struct Design { unsigned id; unsigned long long tex; unsigned char w, h; const char* name; };','struct Spot { unsigned name, tag; unsigned char w, h, flag; unsigned size, pos; };   // size, pos: two half floats each, as in memory','struct Part { unsigned model, part, entry, preset; int list, first, n; };']
idx={d[0]:i for i,d in enumerate(M['u'])}
o.append('static const Design DESIGNS[] = {'); 
for d in M['u']:
    k=struct.unpack('<Q',bytes.fromhex(d[1].replace('0x','').zfill(16)))[0]; o.append('    {%su, 0x%016Xull, %d, %d, "%s"},'%(d[0],k,d[2],d[3],names[d[0][2:]].replace('"','\\"')))
o+=['#define PACK_DESIGNS   // the mod shop\'s sticker packs come after the 90 of the game\'s own bumper lists','#include "packs.h"','#undef PACK_DESIGNS','};','#include "packs.h"']   # packs.h: gen_packs.py
lists=['0xC55DC900','0xF35124E6']
for k in lists: o.append('static const unsigned LIST_%s[] = {%s};'%(k[2:],','.join(d[0] for d in M['groups'][k])))
o.append('static const struct { unsigned group; const unsigned* d; int n; } STICKER_LISTS[] = {'+', '.join('{%su, LIST_%s, %d}'%(k,k[2:],len(M['groups'][k])) for k in lists)+'};')
spots=[];parts=[];skip=[]
for c in sorted(cars):
    s=open(base+c+'/vehicleinfo.zmt.xml',encoding='utf-8').read()
    for p,g,pre in cars[c]:
        m=re.search(r'<name>'+p+r'</name>\s*<slot>0xE9E16D84</slot>.*?<_0x61E1E572 n="(\d+)">\s*<Item>(\w+)',s,re.S)
        if g not in lists or len(pre)!=1 or m[1]!='1' or not P[pre[0]] or len(P[pre[0]])>8: skip.append((c,p,g,len(pre))); continue
        q=P[pre[0]]; parts.append('    {0x%su, %su, %su, %su, %d, %d, %d},   // %s'%(h64[c].replace('0x','')[-8:].upper(),p,m[2],pre[0],lists.index(g),len(spots),len(q),c))
        spots+=['    {%su, %su, %d, %d, %d, 0x%08Xu, 0x%08Xu},'%(x[0],x[6],x[1][0],x[1][1],x[2],*SZ[pre[0]][i]) for i,x in enumerate(q)]
o+=['static const Spot SPOTS[] = {',*spots,'};','static const Part PARTS[] = {',*parts,'};']
open('src/data.h','w',encoding='utf-8').write('\n'.join(o)+'\n'); print(len(parts),'parts',len(spots),'spots; left out',skip)
