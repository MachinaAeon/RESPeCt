# Work in progress: see docs/randomizer.md. The measurements it reads (build/rooms/) are made from your own disc and aren't kept here.
import pickle
S,ent,it=pickle.load(open('spots.pkl','rb')); R=pickle.load(open('rooms.pkl','rb'))
PIN={44,45,46,47,245,99,100,105,160,206,244,214,179,240}; NOROOM={'5,0','6,0','3,13','4,5','17,2','2,12','7,0'}
rooms=[r for r in open('rooms').read().split()]
o=['/* Made by tools/encounters.py from the rooms\' walls (0x800B60C8) and enemies: where a random enemy can stand (biggest first apart), the',
 ' * walls\' bounds, and which enemies the rooms\' scripts and scenes need as they are. Coordinates in units of 16. */',
 'static const int16_t enc_xz[] = {']
at=0; rows=[]
for r in rooms:
    s=S.get(r,dict(spots=[]))['spots'][:16]; W=[w for w in R[r]['W'] if max(map(abs,w))<300000]
    if W: bb=[min(min(w[0],w[2]) for w in W),min(min(w[1],w[3]) for w in W),max(max(w[0],w[2]) for w in W),max(max(w[1],w[3]) for w in W)]
    else: bb=[0]*4
    if s: o.append('    '+' '.join('%d,%d,'%(round(x/16),round(z/16)) for x,z in s))
    st,rm=map(int,r.split(',')); rows.append('    {%d, %d, %d, %d, %d, {%s}},'%(st*30+rm,at,len(s),r in NOROOM,sum(x[0]>=34 for x in ent.get(r,[])),', '.join(str(round(b/16)) for b in bb))); at+=len(s)
o+=['};','typedef struct { int16_t room, at, n, as_is, people, box[4]; } EncRoom;','static const EncRoom enc_rooms[] = {']+rows+['};','static const int16_t enc_pinned[] = {'+', '.join(map(str,sorted(PIN)))+'};']
open('port/src/encounter_spots.inc','w').write('\n'.join(o)+'\n'); print(len(rows),at)
