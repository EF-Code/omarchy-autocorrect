"""Deterministic throughput and memory smoke test; no user text."""
from pathlib import Path
import subprocess, json, math, random, statistics, tempfile, resource
root=Path(__file__).resolve().parent.parent
rng=random.Random(20261224)
known=(root/'model/known-english.txt').read_text().splitlines()
words=[w for w in known if 3<=len(w)<=24]
authored=[line.split('\t') for line in (root/'tests/cases.tsv').read_text().splitlines() if line and not line.startswith('#')]
typos=[a for a,b,g in authored if g=='typo']
sequence=[rng.choice(typos if i%50==0 else words) for i in range(100_000)]
with tempfile.TemporaryDirectory() as tmp:
    result=subprocess.run([str(root/'build/autocorrect-cli'),str(root/'model')],
      input='\n'.join(sequence)+'\n',capture_output=True,text=True,check=True)
    rows=[r.split('\t') for r in result.stdout.splitlines()]
    assert len(rows)==len(sequence)
    assert all(typed==r[0] for i,(typed,r) in enumerate(zip(sequence,rows)) if i%50)
    timings=sorted(float(r[3]) for r in rows)
    candidates=sorted(float(r[3]) for r in rows if int(r[2]))
    def report(t):return {'n':len(t),'p50_us':statistics.median(t),'p95_us':t[math.ceil(.95*len(t))-1],'p99_us':t[math.ceil(.99*len(t))-1],'max_us':max(t)}
    print(json.dumps({'all':report(timings),'candidate_bearing':report(candidates),'max_rss_kib':resource.getrusage(resource.RUSAGE_CHILDREN).ru_maxrss,'clean_unchanged':98000},indent=2))
