# Work in progress: see docs/randomizer.md. The measurements it reads (build/rooms/) are made from your own disc and aren't kept here.
import pickle,math,collections,re
R=pickle.load(open('rooms.pkl','rb'))
ent=collections.defaultdict(list);it=collections.defaultdict(list);b=None
for l in open('x/data/ROOMS.txt'):
    l=l.split('#')[0].split()
    if not l: continue
    if l[0][0]=='@': b='%d,%d'%(int(l[0][1:])//30,int(l[0][1:])%30)
    elif l[0]=='enemy': ent[b].append(list(map(int,l[1:])))
    else: it[b].append(list(map(int,l[1:])))
def side(x0,z0,x1,z1,x,z): return (x1-x0)*(z-z0)-(z1-z0)*(x-x0)
def cross(w,p,q):
    a=side(*w[:4],*p);b=side(*w[:4],*q)
    if (a>0)==(b>0): return False
    c=side(*p,*q,w[0],w[1]);d=side(*p,*q,w[2],w[3]); return (c>0)!=(d>0)
def dist(w,p):
    dx,dz=w[2]-w[0],w[3]-w[1]; L=dx*dx+dz*dz; t=0 if not L else max(0,min(1,((p[0]-w[0])*dx+(p[1]-w[1])*dz)/L)); return math.hypot(p[0]-w[0]-t*dx,p[1]-w[1]-t*dz)
G=320; S={}
for sr,r in R.items():
    G=320
    if '%d,%d'%r['st']!=sr and sr not in('8,4','12,11','3,1','15,0'): continue
    if '%d,%d'%r['st']!=sr: print(sr,'not visited'); continue
    W=[w for w in r['W'] if abs(w[0])<300000 and abs(w[1])<300000]; T=W+[l[:4] for l in r['L']]
    if not W: continue
    x0=min(min(w[0],w[2]) for w in W);x1=max(max(w[0],w[2]) for w in W);z0=min(min(w[1],w[3]) for w in W);z1=max(max(w[1],w[3]) for w in W)
    org=[(e[2],e[4]) for e in ent[sr] if e[0]<34 and e[3]==0 and e[2:5]!=[0,0,0]]; seeds=org or [(e[2],e[4]) for e in it[sr]]; how='enemies' if org else 'items'
    if not seeds: seeds=[((x0+x1)//2,(z0+z1)//2)]; how='middle'
    def flood(seeds,G,rad):
        seen=set(); q=collections.deque()
        for s in seeds:
            for dx in(0,1):
                for dz in(0,1):
                    c=(int((s[0]-x0)//G)+dx,int((s[1]-z0)//G)+dz); p=(x0+c[0]*G,z0+c[1]*G)
                    if c not in seen and not any(cross(w,s,p) for w in W): seen.add(c); q.append(c)
        while q:
            c=q.popleft(); p=(x0+c[0]*G,z0+c[1]*G)
            for d in((1,0),(-1,0),(0,1),(0,-1)):
                n=(c[0]+d[0],c[1]+d[1])
                if n in seen: continue
                t=(x0+n[0]*G,z0+n[1]*G)
                if any(cross(w,p,t) or dist(w,t)<rad for w in W): continue
                if t[0]<x0-300 or t[0]>x1+300 or t[1]<z0-300 or t[1]>z1+300: return None
                seen.add(n); q.append(n)
                if len(seen)>40000: return None
        return seen
    high=[(e[2],e[4]) for e in ent[sr] if e[0]<34 and e[3]!=0]
    for seeds,how in ((seeds,how),([(e[2],e[4]) for e in it[sr]],'items'),(high,'hanging')):
        if not seeds: continue
        G=200; seen=set(); leak=False
        if max(x1-x0,z1-z0)>30000: G=400
        for s in seeds:
            f=None
            for rad in (120,200,280):
                f=flood([s],G,rad)
                if f is not None: break
            if f is None: leak=True; continue
            seen|=f
        if len(seen)*G*G/1e6>4: break
    if seen: leak=False
    C=[(x0+c[0]*G,z0+c[1]*G) for c in seen]; big=(x1-x0)>30000 or (z1-z0)>30000
    ok=[p for p in C if all(dist(w,p)>420 for w in T)]
    pick=[]
    cand=[s for s in org] if not leak else []
    for s in cand:
        if all(math.hypot(s[0]-p[0],s[1]-p[1])>700 for p in pick): pick.append(s)
    while len(pick)<16 and ok:
        best=max(ok,key=lambda p:min([math.hypot(p[0]-s[0],p[1]-s[1]) for s in pick] or [0 if pick else 1e9-abs(p[0])-abs(p[1])]))
        if pick and min(math.hypot(best[0]-s[0],best[1]-s[1]) for s in pick)<900: break
        pick.append(best)
    S[sr]=dict(spots=pick,area=len(seen)*G*G/1e6,leak=leak,how=how,open=len(ok)*G*G/1e6)
    print(sr,how,'area %.0f open %.0f'%(S[sr]['area'],S[sr]['open']),'LEAK' if leak else '','spots',len(pick))
pickle.dump((S,dict(ent),dict(it)),open('spots.pkl','wb'))
