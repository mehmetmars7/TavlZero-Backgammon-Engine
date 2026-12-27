"""Build the two menu decoders and the common bank of exact finish laws."""
from collections import defaultdict
from gzip import decompress
from hashlib import sha256
from itertools import combinations_with_replacement
from math import comb
from pathlib import Path
import sys

ROOT = Path(__file__).resolve().parents[1]/'proof-data'
ROLLS = tuple(combinations_with_replacement(range(1,7),2))
PINS = {
    "pathwise": ("d83cc83cf3739912808ff361581c744484057edfc99d850f7d9272b85f385297",
                 "ecef3b81e049212719f750f2e9cb17860acf0047391bb49f40147cb11c166913",
                 "55e97cf81502f024f2d7092fb374a11e1e4de107237500171897cedaa530a610"),
    "simulation": ("2cff3635fecb05cc32f45ba09604efe3065ceaa0521fd33648618962da8586f1",
                   "db086b5978a7496059a48fdf44f3509c4b282673f536c61c6784171181efa629",
                   "515b07964f7af51ae315e64cd9e1dcd2d68a9db4263285d802faf7318ec56ea7")
}
JOINT = "1911fb9c2129cc0da7d0fb883ea767b460b47891695417572809b567a74a7850"


def rank(x):
    return sum(comb(d+14-j,15-j) for j,d in enumerate(x))


def board(s):
    q = tuple(int(k) for k in s.split(','))
    assert 1 <= len(q) <= 15 and 1 <= q[-1] <= q[0] <= 23 and q == tuple(sorted(q,reverse=True))
    return q


def lines(path, pin):
    raw = path.read_bytes()
    if path.suffix == '.gz':
        raw = decompress(raw)
    if sha256(raw).hexdigest() != pin:
        raise ValueError(f'verify {path} before updating its digest')
    return raw.decode('ascii').splitlines()


def emit(f, name, records):
    print('static constexpr uint64_t '+name+'[]={', file=f)
    vals=sorted(records)
    assert max(vals)<1<<64 and all(v>=0 for v in vals)
    for i in range(0,len(vals),6):
        print('    '+','.join(str(n)+'ULL' for n in vals[i:i+6])+',',file=f)
    print('};',file=f)


def menus(f, name, tag, counts, cdf, ids):
    root = ROOT/("roll-matching" if name == "simulation" else name)
    a,b,c = [lines(root/p, pin) for p,pin in zip(('all.rpa','all.rpm.gz','gaps.txt'),PINS[name])]
    assert a[0] == 'RPA'+tag and b[0] == 'RPM'+tag
    states = [()]
    classes = [0]
    signatures = {}
    for line in a[1:]:
        label,*raw = line.split()
        x = board(label)
        child = list(map(int,raw))
        assert len(child)==len(ROLLS) and all(0<=v<len(states) for v in child)
        # The joint deadline bank was derived by another recursion.
        assert cdf[x] == (0,)+tuple(sum((1+(r!=s))*cdf[states[v]][t]
                                   for v,(r,s) in zip(child,ROLLS)) for t in range(14))
        sig = tuple(classes[v] for v in child)
        classes.append(signatures.setdefault(sig,len(signatures)+1))
        states.append(x)
    assert len(set(states))==len(states)==counts[0]+1
    masks = defaultdict(int)
    for line in b[1:]:
        r,label,pick = line.split()
        x,j = board(label),int(r)
        assert 0<=int(pick)<len(states) and 0<=j<21 and not masks[x]&(1<<j)
        masks[x] |= 1<<j
    assert sum(u.bit_count() for u in masks.values())==counts[1]
    assert len(set(map(rank,masks)))==len(masks)
    gaps = {}
    for line in c:
        i, label, bits, *_ = line.split()
        w = board(label) if label!='off' else ()
        k, mask = ids[cdf[states[int(i)]]], int(bits)
        key = (rank(w)<<11)|k
        if not 0<=mask<(1<<14) or gaps.setdefault(key,mask)!=mask:
            raise ValueError('inconsistent deadline comparison')
    emit(f, name+'_indices', ((rank(x)<<11)|ids[cdf[x]] for x in states))
    emit(f, name+'_roll_masks', ((rank(x)<<21)|v for x,v in masks.items()))
    emit(f, name+'_differences', ((u<<14)|mask for u,mask in gaps.items()))
    print(f'{name}: {len(states)} states including off, {len(signatures)+1} strategy trees, '
          f'{len(set(cdf[x] for x in states))} laws, {len(gaps)} comparisons, '
          f'{len(masks)} roll masks, {max(map(sum,masks))} maximum menu pips')
    return set(states), masks


def build(out):
    cdf = {():tuple(36**t for t in range(15))}
    for line in lines(ROOT/'deadlines/joint.txt.gz', JOINT):
        label,*raw = line.split()
        x = board(label)
        assert len(raw)==13 and x not in cdf
        cdf[x] = (0,)+tuple(map(int,raw))+(36**14,)
        assert all(0<=36*a<=b for a,b in zip(cdf[x],cdf[x][1:]))
        assert sum(x)<=38 and x[1:2]<=(6,)
    assert len(set(map(rank,cdf)))==len(cdf)==1367
    def expected(f):
        return sum((36**t-c)*36**(14-t) for t,c in enumerate(f))
    laws = sorted(set(cdf.values()),key=lambda f:(expected(f),f))
    assert len(laws)<2048
    ids = {a:i for i,a in enumerate(laws)}
    with out.open('w') as f:
        print('// Generated from verified archives by scripts/pathpack.py.',file=f)
        emit(f,'joint_indices',((rank(x)<<11)|ids[c] for x,c in cdf.items()))
        a, r = menus(f, 'pathwise', '1 15 23 645', (645,31563), cdf, ids)
        b, s = menus(f, 'simulation', '2 15 23 984', (984,52311), cdf, ids)
        assert a<=b and all(v & s[x] == v for x,v in r.items())
        print('static constexpr Law laws[]={',file=f)
        for c in laws:
            print('    {{'+','.join(str(u)+'ULL' for u in c[1:13])+'},'+
                  str(c[13]%(1<<64))+'ULL,'+str(c[13]>>64)+'},',file=f)
        print('};',file=f)
    print(f'{len(cdf)} jointly feasible states including off, {len(laws)} laws')
    print(sha256(out.read_bytes()).hexdigest())


if __name__=='__main__':
    if not __debug__:
        raise RuntimeError('enable assertions')
    build(Path(sys.argv[1]))
