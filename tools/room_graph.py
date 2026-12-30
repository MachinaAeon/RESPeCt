# Work in progress: see docs/randomizer.md. The measurements it reads (build/rooms/) are made from your own disc and aren't kept here.
import pickle,re,os,collections
R=pickle.load(open('build/rooms/rooms.pkl','rb'))
G=collections.defaultdict(list); miss=[]
for l in open('build/rooms/doors'):
    q=l.strip(); s,r,d=q.split(','); dest=None
    for base in ('d2','d','d5','d4'):
        p='build/rooms/%s/%s/log'%(base,q)
        if not os.path.exists(p): continue
        v=re.findall(r'VISIT (\d+) (\d+)|(door: taking)',open(p).read()); took=[i for i,x in enumerate(v) if x[2]]
        if took:
            a=[x for x in v[took[0]:] if x[0]]
            if a: dest='%s,%s'%a[0][:2]; break
    D=R['%s,%s'%(s,r)]['D'][int(d)]; fl=(D[8]&0xffff)|((D[9]&0xffff)<<16)
    lock=None
    if fl>>31: lock=('B' if fl>>30&1 else 'K',fl&0xffffff,fl>>24&63)
    elif fl>>30&1: lock=('U',fl&0xffffff,0)
    if dest: G['%s,%s'%(s,r)].append((int(d),dest,lock))
    else: miss.append(q)
pickle.dump(dict(G),open('build/rooms/graph.pkl','wb'))
if __name__=='__main__':
    print('no destination:',miss)
    for r in sorted(G,key=lambda x:tuple(map(int,x.split(',')))): print(r,' '.join('%s%s'%(t,'' if not k else '[%s%d%s]'%(k[0],k[1],':k%d'%k[2] if k[2] else '')) for d,t,k in G[r]),end=' | ')
