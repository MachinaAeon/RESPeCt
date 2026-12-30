# Work in progress: see docs/randomizer.md. The measurements it reads (build/rooms/) are made from your own disc and aren't kept here.
import pickle,collections,re,itertools
G=pickle.load(open('build/rooms/graph.pkl','rb')); S,ent,it=pickle.load(open('build/rooms/spots.pkl','rb'))
R=pickle.load(open('build/rooms/rooms.pkl','rb'))
KEY={33:1,34:2,36:3,37:4,39:5,41:6,42:7,43:11,44:8,45:10,46:9,47:13,48:12,53:63,54:16,55:14}
KEEP={47}
# which entries to the unknown destinations? list what's asked for
for r in ('2,12','2,13','11,4','11,6','12,0','17,1'): print(r,[ (d[1],hex((d[8]&0xffff)|((d[9]&0xffff)<<16))) for d in R[r]['D']], 'from',[a for a,v in G.items() for x in v if x[1]==r])
# entry number -> room, from the known ones
E={}
for a,v in G.items():
    s=a.split(',')[0]
    for d,t,k in v:
        c=R[a]['D'][d][1]
        key=(s,c) if c>=0 else ('x',(-c)>>8,(-c)&255); E.setdefault(key,set()).add(t)
print({k:v for k,v in E.items() if len(v)>1}); 
for s in ('2','11','12','17'): print(s,sorted((k[1],*v) for k,v in E.items() if k[0]==s))
print('-----')
fill={'2,12':['2,11','2,13'],'2,13':['2,12','2,14','2,15'],'11,4':['11,3'],'11,6':['11,5','11,7'],'12,0':['7,3','12,1'],'17,1':['17,0','17,2']}
for r,l in fill.items():
    have={d for d,_,_ in G.get(r,[])}
    for d,t in enumerate(l):
        if d in have: continue
        D=R[r]['D'][d]; fl=(D[8]&0xffff)|((D[9]&0xffff)<<16)
        G.setdefault(r,[]).append((d,t,('B' if fl>>30&1 else 'K',fl&0xffffff,fl>>24&63) if fl>>31 else ('U',fl&0xffffff,0) if fl>>30&1 else None))
for a in list(G): G[a]=[x for x in G[a] if x[1]!='4,0' ]
G['3,1']=[(0,'3,8',None),(1,'3,5',None)]
G['3,13']=[(0,'3,14',None)]
SLOTS={}
for r,v in it.items():
    for n,x in enumerate(v):
        if x[0] not in(17,90,91,92,93,94,95): SLOTS[(r,n)]=x[0]
import sys
sys.setrecursionlimit(100000)
END='17,2'
def check(place,verbose=False,limit=400000):
    byroom=collections.defaultdict(list)
    for (r,n),i in place.items():
        if i in KEY: byroom[r].append(((r,n),KEY[i],i in KEEP))
    seen={}; order=[]; edges={}
    def norm(room,un,keys,taken):
        # wander where nothing's spent, picking up; un: flags open
        while True:
            comp={room}; st=[room]; ch=False
            while st:
                a=st.pop()
                for d,t,k in G.get(a,[]):
                    if k and k[0]=='K' and k[1] not in un: continue
                    if k and k[0]=='B' and k[1] not in un: continue
                    if t not in comp: comp.add(t); st.append(t)
            # only those that can come back count as "here"
            back={room}; ch2=True
            while ch2:
                ch2=False
                for a in comp:
                    if a in back: continue
                    for d,t,k in G.get(a,[]):
                        if k and k[0] in 'KB' and k[1] not in un: continue
                        if t in back: back.add(a); ch2=True; break
            for a in back:
                for s,k,keep in byroom.get(a,[]):
                    if s not in taken: taken=taken|{s}; keys=keys+((k,keep),); ch=True
                for d,t,k in G.get(a,[]):
                    if k and k[0]=='U' and k[1] not in un: un=un|{k[1]}; ch=True
            if not ch: return min(back),frozenset(back),un,tuple(sorted(keys)),taken
    start=norm('0,0',frozenset(),(),frozenset()); 
    def key(s): return (s[0],s[2],s[3],s[4])
    todo=[start]; seen[key(start)]=start; ed=collections.defaultdict(list); win=set()
    while todo:
        s=todo.pop(); ks=key(s)
        if END in s[1]: win.add(ks); continue
        nx=[]
        for a in s[1]:
            for d,t,k in G.get(a,[]):
                op=not k or k[0]=='U' or k[1] in s[2]
                if op:
                    if t not in s[1]: nx.append(norm(t,s[2],s[3],s[4]))
                elif k[0]=='K':
                    for h in s[3]:
                        if h[0]==k[2]:
                            kk=list(s[3]); 
                            if not h[1]: kk.remove(h)
                            nx.append(norm(t,s[2]|{k[1]},tuple(kk),s[4])); break
        for n in nx:
            kn=key(n); ed[kn].append(ks)
            if kn not in seen:
                seen[kn]=n; todo.append(n)
                if len(seen)>limit: return None,len(seen),[]
    good=set(win); st=list(win)
    while st:
        for p in ed[st.pop()]:
            if p not in good: good.add(p); st.append(p)
    bad=[seen[k] for k in seen if k not in good]
    return len(bad)==0 and bool(win),len(seen),bad
if __name__=='__main__':
    ok,n,bad=check(SLOTS); print('original:',ok,'states',n,'stuck',len(bad))
    for b in bad[:6]: print(sorted(b[1]),'open',sorted(b[2]),'keys',b[3])
