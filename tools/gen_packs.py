# Makes src/packs.h: the mod shop's 19 sticker packs and their designs. Usage: gen_packs.py <menu.json from the unpacked game data>. Names are ours, from tools/pack-names.txt.
import json,re,struct,sys
M=json.load(open(sys.argv[1])); own=open('src/data.h',encoding='utf-8').read(); mine=set(re.findall(r'^    \{0x([0-9A-F]{8})u, 0x[0-9A-F]{16}ull',own,re.M)); assert len(mine)==90
text=open('tools/pack-names.txt',encoding='utf-8').read().split('== ')[1:]; names={}; order=[]; packs=[]; bad=[]
for t in text:
    head,*lines=t.strip().split('\n'); part,title=head.split(' ',1); g=dict((p[2:],g) for p,g in M['packs'])[part]; L=M['groups'][g]; assert len(lines)==len(L),(title,len(lines),len(L)); inside=[]
    for i,(l,d) in enumerate(zip(lines,L)):
        n,name=l.split(' ',1); assert int(n)==i,(title,l); id_=d[0][2:]; assert id_ not in mine
        if name=='-': continue   # no picture in the game
        if len(name)>41: bad.append((title,l,len(name)))
        if id_ in names and names[id_][0]!=name: bad.append((id_,names[id_][0],name))
        if id_ not in names: order.append(id_); names[id_]=(name,d)
        inside.append(id_)
    packs.append((part,title,inside))
assert not bad,'\n'.join(map(str,bad))
# one name, several designs (the same picture in other colours): numbered
seen={}; final={}
for i in order:
    n=names[i][0]; seen[n]=seen.get(n,0)+1; final[i]=n if seen[n]==1 else '%s (%d)'%(n,seen[n])
assert len(set(final.values()))==len(final),[n for n in final.values() if list(final.values()).count(n)>1]
o=['// Made by tools/gen_packs.py. The sticker packs of the mod shop: hashes, names of our own, and shapes. The first part belongs into DESIGNS (data.h).','#ifdef PACK_DESIGNS']
for i in order:
    d=names[i][1]; k=struct.unpack('<Q',bytes.fromhex(d[1].replace('0x','').zfill(16)))[0]; assert k and d[2]<4 and d[3]<4; o.append('    {0x%su, 0x%016Xull, %d, %d, "%s"},'%(i,k,d[2],d[3],final[i].replace('"','\\"')))
o+=['#else','constexpr int PACK_DESIGN_N = %d;'%len(order)]; at={i:90+n for n,i in enumerate(order)}; flat=[]; rows=[]
for part,title,inside in packs: rows.append('    {0x%su, "%s", %d, %d},'%(part,title,len(flat),len(inside))); flat+=[at[i] for i in inside]
o+=['struct Pack { unsigned part; const char* name; int first, n; };   // part: what the car wears. first, n: its designs in PACKED','static const Pack PACKS[] = {',*rows,'};','static const unsigned short PACKED[] = {'+','.join(map(str,flat))+'};','#endif']
open('src/packs.h','w',encoding='utf-8',newline='\n').write('\n'.join(o)+'\n'); print(len(order),'designs in',len(packs),'packs,',len(flat),'places')
