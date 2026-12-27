# Self time per function under FUNC, from a macOS `sample` report.
# usage: python3 tools/perf/tree.py samp.txt FUNC
import re,sys,collections
lines=open(sys.argv[1]).read().split('\n')
start=[i for i,l in enumerate(lines) if l.startswith('Call graph')][0]
nodes=[]
for l in lines[start+1:]:
    if not l.strip(): break
    m=re.match(r'^([ +!:|]*)(\d+) (\S+)',l)
    if not m: continue
    nodes.append((len(m.group(1)),int(m.group(2)),m.group(3)))
anc=sys.argv[2]
selfc=collections.Counter(); stack=[]
for i,(d,c,f) in enumerate(nodes):
    while stack and stack[-1][0]>=d: stack.pop()
    # children sum
    ch=0
    for j in range(i+1,len(nodes)):
        if nodes[j][0]<=d: break
        # direct child: depth is next level
    stack.append((d,c,f,i))
# compute self via children
childsum=[0]*len(nodes); st=[]
for i,(d,c,f) in enumerate(nodes):
    while st and nodes[st[-1]][0]>=d: st.pop()
    if st: childsum[st[-1]]+=c
    st.append(i)
st=[]
for i,(d,c,f) in enumerate(nodes):
    while st and nodes[st[-1]][0]>=d: st.pop()
    names=[nodes[k][2] for k in st]
    if anc in names or f==anc:
        selfc[f]+=c-childsum[i]
    st.append(i)
tot=sum(selfc.values()); print('total',tot)
for f,c in selfc.most_common(25): print(f'{c:6d} {100*c/tot:5.1f}% {f}')
