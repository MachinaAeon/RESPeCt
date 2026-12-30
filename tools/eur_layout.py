#!/usr/bin/env python3
"""Makes port/res/sles02732.bin: how the European disc's programs (SLES-02732)
become the USA release's (SLUS-01087), for port/src/disc_eur.c.

    python3 tools/eur_layout.py <USA disc .bin> <European disc .bin>

The two releases' programs are lined up (instructions compared without the
addresses in them), and what's written is only places, lengths and the
differences between numbers: the blocks they share, the corrections of the
addresses in them, and where each text and table of the menus is on each,
found by the instructions and pointers that use it. Nothing of the game.

Which words are code comes from port/meta/meta.c's tables. The European
disc may have a fan translation: its texts are never written here."""
import bisect, collections, os, re, struct, sys, zlib
ROOT=os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
if len(sys.argv)!=3: sys.exit(__doc__)
t='pal'
class Disc:
    def __init__(s,fn):
        s.f=open(fn,'rb');p=s.sec(16);s.L={};s.walk(*struct.unpack_from('<I4xI',p,158),'')
    def sec(s,l): s.f.seek(l*2352+24);return s.f.read(2048)
    def walk(s,l,z,pre):
        for k in range((z+2047)//2048):
            d=s.sec(l+k);o=0
            while o<2048 and d[o]:
                n=d[o];a=struct.unpack_from('<I',d,o+2)[0];sz=struct.unpack_from('<I',d,o+10)[0];nm=d[o+33:o+33+d[o+32]]
                if nm not in(b'\0',b'\1'):
                    nm=nm.decode('latin1').split(';')[0]
                    if d[o+25]&2: s.walk(a,sz,pre+nm+'/')
                    else: s.L[pre+nm]=(a,sz)
                o+=n
    def rd(s,n):
        a,z=s.L[n];return b''.join(s.sec(a+k) for k in range((z+2047)//2048))[:z]
    def raw(s,n):
        a,z=s.L[n];s.f.seek(a*2352);return s.f.read((z+2047)//2048*2352)
def words(d): return struct.unpack('<%dI'%(len(d)//4),d[:len(d)//4*4])
def norm(w):
    op=w>>26
    if op in(2,3): return op<<26
    if 0x80010000<=w<0x80200000: return 0x80000000
    if op==15 or op in(9,8,13) or op>=32: return w&0xffff0000
    return w
def align(A,B,K=8):
    """segments (ia,ib,n) in words, monotone"""
    a,b=words(A),words(B);na=list(map(norm,a));nb=list(map(norm,b))
    def uniq(n,K):
        s={}
        for i in range(len(n)-K+1):
            t=tuple(n[i:i+K])
            if len(set(t))>2: s[t]=-1 if t in s else i
        return s
    sa,sb=uniq(na,10),uniq(nb,10)
    pts=sorted((i,sb[t]) for t,i in sa.items() if i>=0 and sb.get(t,-1)>=0)
    # LIS on b
    tails=[];idx=[];prev=[-1]*len(pts)
    for q,(i,j) in enumerate(pts):
        k=bisect.bisect_left(tails,j)
        if k==len(tails): tails.append(j);idx.append(q)
        else: tails[k]=j;idx[k]=q
        prev[q]=idx[k-1] if k else -1
    ch=[];q=idx[-1] if idx else -1
    while q>=0: ch.append(pts[q]);q=prev[q]
    ch.reverse();segs=[]
    ea=eb=0
    if na[0]==nb[0]: ch.insert(0,(0,0))
    if len(a)==len(b): ch.append((len(a)-1,len(b)-1))
    for i,j in ch:
        if i<ea or j<eb: continue
        s,t=i,j
        while s>ea and t>eb and na[s-1]==nb[t-1]: s-=1;t-=1
        e,f=i,j
        while e<len(a) and f<len(b) and na[e]==nb[f]: e+=1;f+=1
        if e==s: continue
        if segs and segs[-1][0]+segs[-1][2]==s and segs[-1][1]+segs[-1][2]==t: segs[-1][2]+=e-s
        else: segs.append([s,t,e-s])
        ea,eb=e,f
    return a,b,segs
u,o=Disc(sys.argv[1]),Disc(sys.argv[2])
METAC=src=open(os.path.join(ROOT,'port/meta/meta.c')).read()
rng={}
for m in re.finditer(r'static const uint32_t rng_(\w+)\[\] = \{([^}]*)\}',src):
    v=[int(x,16) for x in m[2].split(',') if x.strip()];rng[m[1]]=sorted(zip(v[::2],v[1::2]))
slot={'KERNEL.BIN':('kernel',0x8000F800),'TEST.BIN':('test',0x8006C118),'SCORE.BIN':('score',0x8006C118),'TYPEW.BIN':('typew',0x8006C118),'OPTION.BIN':('option',0x800C3E48),'TITLE.BIN':('title',0x8006C118),'STAFF.BIN':('staff',0x8006C118),'DEBUG.BIN':('debug',0x8006C118),'CONPAU.BIN':('conpau_e',0x800C3E48)}
slot['STATUS']=('conpau_e',0x800C3E48);del slot['CONPAU.BIN']
def lzun(s):
    n=struct.unpack_from('<I',s)[0];i=4;o=bytearray();fl=0
    while len(o)<n:
        if not fl&0x100: fl=s[i]|0xff00;i+=1
        if fl&1: o.append(s[i]);i+=1
        else:
            w=s[i]|s[i+1]<<8;i+=2;d=w>>5
            for _ in range((w&31)+3): o.append(o[-d] if d<=len(o) else 0)
        fl>>=1
    global LZEND;LZEND=i
    return bytes(o[:n])
_rd=Disc.rd
def rd2(self,n): return lzun(_rd(self,'STAGPROG.BIN')[0x21800:]) if n=='STATUS' else _rd(self,n)
Disc.rd=rd2
def pairs(w,base,codeat):
    """per lo-instruction index: absolute address formed (lui tracked linearly, reset at function starts)"""
    out={};hi={}
    for q,x in enumerate(w):
        if not codeat(q): hi={};continue
        op=x>>26;rs=x>>21&31;rt=x>>16&31
        if op==15: hi[rt]=(x&0xffff)<<16;continue
        if op in(9,8,13) or op>=32:
            if rs in hi:
                im=x&0xffff
                v=hi[rs]+(im if op==13 else im-(im>>15<<16))&0xffffffff
                out[q]=v
            if op in(9,8,13) or op in(32,33,35,36,37):
                if rt in hi and not(op in(9,8,13) and rt==rs and False): hi.pop(rt,None)
        elif op==0:
            hi.pop(x>>11&31,None)
        elif op==3: pass
    return out
def PBASE(n):
    if n=='KERNEL.BIN': return 0x8000F800
    k=o.rd('SLPS_025.53' if t=='jp' else 'KERNEL.BIN');return struct.unpack_from('<I',k,0x840+(16 if n in('OPTION.BIN','STATUS') else 0))[0]
def analyse(n):
    m,base=slot[n];A=u.rd(n);B=o.rd('SLPS_025.53' if n=='KERNEL.BIN' and t=='jp' else n);a,b,s=align(A,B)
    code=bytearray(len(a))
    for lo,hi in rng[m]:
        for q in range(max(0,(lo-base)//4),min((hi-base)//4,len(a))): code[q]=1
    cb=bytearray(len(b))
    for i,j,k in s:
        for x in range(k): cb[j+x]=code[i+x]
    ea=eb=0
    for i,j,k in s:                         # code gaps in the other file
        if ea and code[ea-1]:
            for x in range(eb,j): cb[x]=1
        ea,eb=i+k,j+k
    pb0=PBASE(n);pa=pairs(a,base,lambda q:code[q]);pb=pairs(b,pb0,lambda q:cb[q])
    refs=[]
    for i,j,k in s:
        for x in range(k):
            qa,qb=i+x,j+x
            if code[qa]:
                if qa in pa and qb in pb: refs.append((pa[qa],pb[qb],base+4*qa,pb0+4*qb,'c'))
            elif 0x80010000<=a[qa]<0x80200000 and 0x80010000<=b[qb]<0x80200000: refs.append((a[qa],b[qb],base+4*qa,pb0+4*qb,'w'))
    return m,base,a,b,s,code,refs
def classify(d):
    e=len(d)
    while e and d[e-1]==0: e-=1
    if e>=2 and d[e-1]==0xff and d[e-2]==0xff and e%2==0: return 'T'
    if e and d[e-1]==0xff: return 't'
    return 'D'
def objects(n):
    m,base,a,b,s,code,refs=analyse(n);pb0=PBASE(n)
    A=struct.pack('<%dI'%len(a),*a);B=struct.pack('<%dI'%len(b),*b)
    gaps=[];ea=eb=0
    for i,j,k in s+[[len(a),len(b),0]]:
        if (i>ea or j>eb) and not(ea<len(a) and code[ea]): gaps.append((base+4*ea,base+4*i,pb0+4*eb,pb0+4*j))
        ea,eb=i+k,j+k
    if n=='KERNEL.BIN': gaps=[g for g in gaps if g[1]<0x800C3E48]
    if n=='TEST.BIN': gaps=[g for g in gaps if g[0]<0x800AB2A8]
    def ing(x): return next((g for g in gaps if g[0]<=x<g[1]),None)
    O={}   # ua -> (pa, how)
    st=[]
    for ua,pa,ca,cb,kd in refs:
        if ing(ua) and ua not in O: O[ua]=(pa,(kd,cb));st.append(ua)
        elif ing(ua) and O[ua][0]!=pa: print('   two sources',hex(ua),hex(pa),hex(O[ua][0]),kd,hex(ca))
    for g in gaps:
        if g[1]-g[0]!=g[3]-g[2]: continue
        for q in range(0,g[1]-g[0],4):
            x=struct.unpack_from('<I',A,g[0]-base+q)[0];y=struct.unpack_from('<I',B,g[2]-pb0+q)[0]
            if ing(x) and x not in O and any(z[2]<=y<z[3] for z in gaps): O[x]=(y,('w',g[2]+q))
    changed=1
    while changed:
        changed=0;L=sorted(O)
        for ix,ua in enumerate(L):
            g=ing(ua);hi=min([g[1]]+[y for y in L if y>ua]);pa=O[ua][0]
            for q in range((-ua)%4,hi-ua-3,4):
                x=struct.unpack_from('<I',A,ua-base+q)[0]
                if 0x8006C000<=x<0x80200000 and ing(x) and x not in O and 0<=pa+q-pb0<len(B)-3:
                    y=struct.unpack_from('<I',B,pa+q-pb0)[0]
                    if 0x8006C000<=y<0x80200000: O[x]=(y,('n',ua,q));changed=1
            if changed:break
    return m,base,pb0,A,B,s,code,refs,gaps,O,ing
u32=lambda *v:struct.pack('<%dI'%len(v),*[x&0xffffffff for x in v])
fnv=lambda d:__import__('functools').reduce(lambda h,c:(h^c)*0x100000001B3&(1<<64)-1,d,0xCBF29CE484222325)
ORDER=['KERNEL.BIN','TEST.BIN','SCORE.BIN','TYPEW.BIN','OPTION.BIN','TITLE.BIN','STAFF.BIN','DEBUG.BIN','STATUS']
EXTRA=[('TEST.BIN',0x800A2E84,0x800A3038),('SCORE.BIN',0x8006D92C,0x8006D90C),('TITLE.BIN',0x8007FEB0,0x8007F828),('TITLE.BIN',0x8007F248,0x8007F3D4),
       ('TITLE.BIN',0x8007F284,0x8007F414),('TITLE.BIN',0x80080480,0x80080574),('TITLE.BIN',0x8007F9A0,0x8007FA2C)]   # no single instruction or pointer to find these by
EXTRA_AT={0x8007F248:0x8007F478,0x8007F284:0x8007F47C,0x80080480:0x800805B4,0x8006D92C:0x8006DA48}   # ... but the European disc's table has these
def narrow(d):                                   # the USA small font's codes: capitals, digits and - .
    e=d.find(b'\xff');return e>0 and all(c in(0,13,14) or 16<=c<=26 or 33<=c<=58 for c in d[:e]) and any(33<=c<=58 for c in d[:e])
def module(n):
    m,base,pb0,A,B,s,code,rf,gaps,O,ing=objects(n)
    a,b=words(A),words(B)
    # pair table for code refs (hi, lo positions) in PAL
    cb=bytearray(len(b))
    for i,j,k in s:
        for x in range(k): cb[j+x]=code[i+x]
    ea=eb=0
    for i,j,k in s:
        if ea and code[ea-1]:
            for x in range(eb,j): cb[x]=1
        ea,eb=i+k,j+k
    O={k:v for k,v in O.items() if k!=v[0]}      # equal addresses: not a real pair
    forced={}
    for f,ua,pa in EXTRA:
        if f==n:
            O[ua]=(pa,('f',pa));e=ua-base
            while A[e:e+2]!=b'\xff\xff' and not(f=='TITLE.BIN' and ua!=0x8007FEB0 and A[e]==0xff): e+=1 if f=='TITLE.BIN' and ua!=0x8007FEB0 else 2
            forced[ua]=(e+2-(ua-base)+3)&~3
    fix=[];val=[];known={}
    wr={ca for ua,pa,ca,cb_,kd in rf if kd=='w' and ua in O}
    for i,j,k in s:
        for x in range(k):
            q=i+x;ad=base+4*q
            if a[q]==b[j+x]: continue
            if ad in wr: val.append((q,a[q]));continue
            if not code[q] and not norm(a[q])==norm(b[j+x]): continue
            if n=='STAFF.BIN' and not code[q] and a[q]>>16==0xffff: continue
            if n=='STATUS' and not code[q] and not 0x80010000<=a[q]<0x80200000: 
                known.setdefault('st',[]).append((hex(ad),hex(a[q]),hex(b[j+x])));continue
            fix.append((q,(a[q]-b[j+x])&0xffffffff))
    # code gaps: every US word from the nearest PAL word that gives it
    pi={}
    for y,w in enumerate(b):
        if cb[y]: pi.setdefault(w>>16,[]).append(y)
    bad={0x80017124}
    cg=[]
    cov=bytearray(len(a))
    for i,j,k in s:
        for x in range(k): cov[i+x]=1
    odd=0x80017400 if n=='KERNEL.BIN' else None
    fix2=[]
    for q,d in fix:
        if odd and base+4*q==odd: cov[q]=0
        else: fix2.append((q,d))
    fix=fix2
    lab=0
    for q in range(len(a)):
        if cov[q] or not code[q]: continue
        w=a[q];best=None
        for y in pi.get(w>>16,[]):
            d=(w-b[y])&0xffffffff;c=min(d,2**32-d)
            if n=='KERNEL.BIN' and 0x80017124-16<=pb0+4*y<0x80017A5C and b[y]>>16 in(0x1000,0x0c00): continue
            if best is None or c<best[0]: best=(c,y,d)
        if best is None:
            c,y=min((bin(w^x).count('1'),y) for y,x in enumerate(b) if cb[y] and x>>26==w>>26 or cb[y] and y%97==0);best=(c,y,(w-b[y])&0xffffffff);lab+=1
        cg.append((q,best[1],best[2]))
    # objects
    order=[];idx={}
    def add(ua):
        if ua in idx: return idx[ua]
        pa,how=O[ua];par=add(how[1]) if how[0]=='n' else 0
        idx[ua]=len(order);order.append((ua,pa,how,par));return idx[ua]
    zero=0
    L=sorted(O)
    size={}
    for ix,ua in enumerate(L):
        g=ing(ua);size[ua]=min([g[1]] if g else [ua+forced[ua]]+[y for y in L if y>ua])-ua if g else min([ua+forced[ua]]+[y for y in L if y>ua])-ua
        if g: size[ua]=min([g[1]]+[y for y in L if y>ua])-ua
    for ua in L:
        U=A[ua-base:ua-base+size[ua]]
        if not any(U) and not any(B[O[ua][0]-pb0:O[ua][0]-pb0+size[ua]]): zero+=1;continue
        add(ua)
    ob=[]
    pairhi={}
    hi={}
    for q,x in enumerate(b):                    # where each lo's lui is
        if not cb[q]: hi={};continue
        op=x>>26;r=x>>21&31;t_=x>>16&31
        if op==15: hi[t_]=q;continue
        if (op in(9,8,13) or op>=32) and r in hi: pairhi[q]=hi[r]
        if op in(9,8,13,32,33,35,36,37): hi.pop(t_,None)
        elif op==0: hi.pop(x>>11&31,None)
    for ua,pa,how,par in order:
        U=A[ua-base:ua-base+size[ua]];k=classify(U);K={'T':2,'t':1,'D':0}[k]
        if how[0]=='c': q=(how[1]-pb0)//4;src=(0,pairhi[q],q)
        elif how[0]=='w': src=(1,(how[1]-pb0)//4,0)
        elif how[0]=='n': src=(2,par,how[2])
        elif ua in EXTRA_AT: src=(1,(EXTRA_AT[ua]-pb0)//4,0)
        else: src=(3,pa,0)
        if K==0 and how[0]=='f': K=1
        if K==1 and n in('OPTION.BIN','TITLE.BIN') and narrow(U): K=3
        if K==2 and n=='SCORE.BIN': K=4
        subs=[]
        if K in(1,3):
            z=U.find(b'\xff')+1
            while 0<z<len(U) and any(U[z:]) and K==3: subs.append(z);z=U.find(b'\xff',z)+1
        elif K in(2,4):
            z=0
            while z+2<=len(U):
                if U[z:z+2]==b'\xff\xff' and any(U[z+2:]): subs.append(z+2)
                z+=2
        if n=='TEST.BIN': subs=[]
        if subs: print('   parts %08X'%ua,subs)
        subs=(subs+[0,0])[:2]
        ob.append((ua,size[ua],K|src[0]<<8|subs[0]<<16|subs[1]<<24,src[1],src[2]))
    # leading unreferenced parts of data gaps and small gaps: PAL's bytes, same place
    head=[]
    for g in gaps:
        l=[x for x in L if g[0]<=x<g[1]];f=l[0] if l else g[1]
        N=min(f-g[0],g[3]-g[2])
        if N>0 and (any(A[g[0]-base:f-base])): head.append(((g[0]-base)//4,(g[2]-pb0)//4,N//4))
    D=[(ua-base,ua-base+size[ua]) for ua,pa,how,par in order if classify(A[ua-base:ua-base+size[ua]])=='D']+[(4*x,4*(x+z)) for x,y,z in head]
    for lo,hi_ in D:
        for q in range((lo+3)//4,hi_//4):
            if 0x8006C000<=a[q]<0x80110000 and not any(v[0]==q for v in val): val.append((q,a[q]))
    if n=='KERNEL.BIN':                          # the disc's places: numbers, made at run time
        head=[]
        for q in range(len(a)):
            ad=base+4*q
            if ad in(0x80058D08,0x80058D0C) or 0x80059614<=ad<0x80059684 or ad==0x8005851C: 
                fix=[f for f in fix if f[0]!=q];val=[v for v in val if v[0]!=q];val.append((q,a[q]))
    for w0,w1 in((1534,1542),(1572,1588)):       # OPTTIM's last two pictures as the USA disc has them (menus_pictures)
        if n in('OPTION.BIN','TITLE.BIN'):
            z=[q for q in range(46,len(a)) if not code[q] and a[q]==w1 and a[q-(1 if w0==1572 else 0)]==1542 and a[q-46+(0 if w0==1534 else -1)]==0]
            assert len(z)==1,(n,z);val.append((z[0],w1))
    h=fnv(b''.join(struct.pack('<I',a[q]) for q in range(len(a)) if code[q]))
    rg=[];q=0
    while q<len(a):
        if code[q]:
            e=q
            while e<len(a) and code[e]: e+=1
            rg.append((q,e-q));q=e
        else: q+=1
    nm=n.encode().ljust(16,b'\0')
    out=nm+u32(len(A),len(B),base,pb0,h&0xffffffff,h>>32,len(s),len(rg),len(fix),len(val),len(cg),len(head),len(ob))
    out+=b''.join(u32(*x) for x in s)+b''.join(u32(*x) for x in rg)
    p=0
    for q,d in fix: out+=u32(q-p,d);p=q
    for v in(val,cg,head,ob): out+=b''.join(u32(*x) for x in v)
    # what tells a translation's changes from another program: the bytes the
    # port knows the program by, and each 256 bytes of its code
    vram,siglen=(int(x,0) for x in re.search(r'\{"%s", (0x\w+)u,(?: \w+,){3} (\d+),'%m,METAC).groups())
    cs=b''.join(struct.pack('<I',a[q]) for q in range(len(a)) if code[q]);h32=lambda d:(lambda x:(x^x>>32)&0xffffffff)(fnv(d))
    parts=[h32(cs[k:k+256]) for k in range(0,len(cs),256)]
    out+=u32(vram-base,siglen,h32(A[vram-base:vram-base+siglen]),len(parts))+u32(*parts)
    print(n,'segs',len(s),'code runs',len(rg),'fix',len(fix),'val',len(val),'codegap',len(cg),'loose',lab,'head',len(head),'objs',len(ob),'zero objs',zero,'heads',[('%08X'%(base+4*x[0]),4*x[2]) for x in head],known.get('st',[])[:5])
    return out
def inplace(n,limit):
    A,B=_rd(u,n),_rd(o,n);a,b=words(A),words(B);r=[(q,(a[q]-b[q])&0xffffffff) for q in range(limit//4) if a[q]!=b[q] and norm(a[q])==norm(b[q])]
    out=n.encode().ljust(16,b'\0')+u32(len(r));p=0
    for q,d in r: out+=u32(q-p,d);p=q
    z=[(q,a[q]) for q in range(limit//4) if a[q]!=b[q] and norm(a[q])!=norm(b[q])];out+=u32(len(z))+b''.join(u32(*x) for x in z)
    print(n,'fixes',len(r),'numbers',len(z));return out
if __name__=='__main__':
    body=u32(len(ORDER))+b''.join(module(n) for n in ORDER)
    body+=u32(2)+inplace('STAGPROG.BIN',0x21800)+inplace('ENEMPROG.BIN',len(_rd(u,'ENEMPROG.BIN')))
    z=zlib.compress(body,9);open(os.path.join(ROOT,'port/res/sles02732.bin'),'wb').write(b'RPL2'+u32(len(body))+z);print('raw',len(body),'packed',len(z))
