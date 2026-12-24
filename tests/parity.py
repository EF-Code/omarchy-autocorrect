"""Compare the static candidate score table and direct inference."""
from pathlib import Path
import math, statistics, subprocess, json
root=Path(__file__).resolve().parent.parent
cases=[line.split('\t')[0] for line in (root/'tests/cases.tsv').read_text().splitlines() if line and not line.startswith('#')]
def run(options):
    p=subprocess.run([str(root/'build/autocorrect-cli'),str(root/'model'),*options],input=('\n'.join(cases)+'\n')*100,text=True,capture_output=True,check=True)
    rows=[line.split('\t') for line in p.stdout.splitlines()]
    assert len(rows)==100*len(cases)
    def stats(t):
        t=sorted(t)
        return {'n':len(t),'p50_us':statistics.median(t),'p95_us':t[math.ceil(.95*len(t))-1],'p99_us':t[math.ceil(.99*len(t))-1]}
    return rows,{'all':stats([float(x[3]) for x in rows]),'candidate':stats([float(x[3]) for x in rows if int(x[2])])}
cached,cached_stats=run([])
uncached,uncached_stats=run(['--uncached'])
assert [v[:3] for v in cached]==[v[:3] for v in uncached]
print(json.dumps({'exact_decisions':len(cached),'cached':cached_stats,'uncached':uncached_stats},indent=2))
