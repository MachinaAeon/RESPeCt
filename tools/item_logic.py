# Work in progress: see docs/randomizer.md. The measurements it reads (build/rooms/) are made from your own disc and aren't kept here.
import sys,io,contextlib,re,collections; sys.path.insert(0,'tools')
with contextlib.redirect_stdout(io.StringIO()): import item_logic_check as L
rooms=sorted(set(L.G)|{t for v in L.G.values() for _,t,_ in v}|{r for r,_ in L.SLOTS},key=lambda r:tuple(map(int,r.split(',')))); ix={r:i for i,r in enumerate(rooms)}
flags=sorted({k[1] for v in L.G.values() for _,_,k in v if k}); fx={f:i for i,f in enumerate(flags)}
base=collections.Counter(l for l in open('build/rooms/it/999/log') if l.startswith('TIM'))
o=['/* Made by tools/item_logic.py: the rooms as the doors join them (each door taken in the game to see where it goes), the doors\' locks,','  * the pickups and where in the picture memory each item\'s model has its texture. For items.c. */',
 'enum { LOCK_NONE, LOCK_KEY, LOCK_BACK, LOCK_OPENS };   /* a key; open from the other side only; this side, opening it */',
 'static const uint16_t il_room[] = {'+', '.join(str(int(r.split(',')[0])*30+int(r.split(',')[1])) for r in rooms)+'};',
 'static const uint16_t il_flag[] = {'+', '.join(map(str,flags))+'};','typedef struct { uint8_t from, to, lock, flag, key; } Way;','static const Way il_way[] = {']
W=[]
for r in rooms:
    for d,t,k in sorted(L.G.get(r,[])): W.append('{%d,%d,%s}'%(ix[r],ix[t],'0,0,0' if not k else '%d,%d,%d'%({'K':1,'B':2,'U':3}[k[0]],fx[k[1]],k[2])))
o+=['    '+', '.join(W[i:i+8])+',' for i in range(0,len(W),8)]+['};','typedef struct { uint8_t flag, room, item, pin; } Slot;','static const Slot il_slot[] = {']
P=[]
for (r,n),i in sorted(L.SLOTS.items(),key=lambda x:(ix[x[0][0]],x[0][1])): P.append('{%d,%d,%d,%d}'%(L.it[r][n][1],ix[r],i,i in(32,33,54,36,39,38,47,52)))
o+=['    '+', '.join(P[i:i+8])+',' for i in range(0,len(P),8)]+['};','typedef struct { uint8_t item, key, keep; uint16_t x, y, w, h, cx, cw; } Item;','static const Item il_item[] = {']
for i in sorted(set(L.SLOTS.values())):
    c=collections.Counter(l for l in open('build/rooms/it/%d/log'%i) if l.startswith('TIM'))-base; a=list(map(int,re.findall(r'\d+',list(c)[0]))); o.append('    {%d, %d, %d, %d, %d, %d, %d, %d, %d},'%(i,L.KEY.get(i,0),i in L.KEEP,a[0],a[1],a[2],a[3],a[4],a[6]))
o.append('};'); o.append('enum { IL_START = %d, IL_END = %d };'%(ix['0,0'],ix['17,2']))
open('port/src/item_logic.inc','w').write('\n'.join(o)+'\n'); print(len(rooms),'rooms',len(flags),'locks',len(W),'ways',len(P),'slots')
