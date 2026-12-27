# Inclusive time of each direct child of FUNC, from a macOS `sample` report.
# usage: python3 tools/perf/incl.py samp.txt FUNC
import re,sys,collections
lines=open(sys.argv[1]).read().split('\n')
start=[i for i,l in enumerate(lines) if l.startswith('Call graph')][0]
nodes=[]
for l in lines[start+1:]:
    if not l.strip(): break
    m=re.match(r'^([ +!:|]*)(\d+) (\S+)',l)
    if m: nodes.append((len(m.group(1)),int(m.group(2)),m.group(3)))
tgt=sys.argv[2]; c=collections.Counter(); tot=0
for i,(d,n,f) in enumerate(nodes):
    if f!=tgt: continue
    tot+=n
    for j in range(i+1,len(nodes)):
        dj,nj,fj=nodes[j]
        if dj<=d: break
        # direct child: next depth level after d
        if all(nodes[k][0]<dj for k in range(i+1,j) if nodes[k][0]>d and False): pass
    # direct children = nodes with minimal depth > d
    kids=[]; md=None
    for j in range(i+1,len(nodes)):
        if nodes[j][0]<=d: break
        if md is None: md=nodes[j][0]
        if nodes[j][0]==md: c[nodes[j][2]]+=nodes[j][1]
print('total',tot)
for f,n in c.most_common(25): print(f'{n:6} {100*n/tot:5.1f}% {f}')
