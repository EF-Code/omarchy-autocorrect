"""Fixed, authored pilot: no external benchmark or production typing claims."""
import math, pathlib, statistics, subprocess, json
ROOT=pathlib.Path(__file__).resolve().parent.parent
cases=[tuple(line.split('\t')) for line in (ROOT/'tests/cases.tsv').read_text().splitlines() if line and not line.startswith('#')]
assert len({c[0] for c in cases})==len(cases)
def run(dictionary=False, repeat=1):
    cmd=[str(ROOT/'build/autocorrect-cli'),str(ROOT/'model')]
    if dictionary:cmd.append('--dictionary')
    result=subprocess.run(cmd,input=''.join(word+'\n' for word,_,_ in cases)*repeat,text=True,capture_output=True,check=True)
    lines=[line.split('\t') for line in result.stdout.splitlines()]
    assert len(lines)==len(cases)*repeat
    first=lines[:len(cases)]
    assert all(first[i%len(cases)][:3]==x[:3] for i,x in enumerate(lines))
    results={}
    for group in ('typo','clean','protected'):
        rows=[(word,expected,row[0],int(row[2])) for (word,expected,g),row in zip(cases,first) if g==group]
        results[group]={'n':len(rows),'exact':sum(expected==actual for _,expected,actual,_ in rows),
                        'changed':sum(word!=actual for word,_,actual,_ in rows),
                        'incorrect_changes':[{'input':word,'expected':expected,'actual':actual} for word,expected,actual,_ in rows if actual!=expected and actual!=word]}
    for name, rows in [('all',lines),('candidate-bearing',[x for x in lines if int(x[2])>0])]:
        us=sorted(float(x[3]) for x in rows)
        results[name+'_latency_us']={'n':len(us),'p50':round(statistics.median(us),2),'p95':round(us[math.ceil(.95*len(us))-1],2),'p99':round(us[math.ceil(.99*len(us))-1],2),'max':round(us[-1],2)}
    return results
model=run(repeat=10);dictionary=run(dictionary=True,repeat=10)
assert model['protected']['exact']==model['protected']['n']
assert model['typo']['exact']>=30
assert model['clean']['exact']>=model['clean']['n']-2
assert model['all_latency_us']['p95']<20000
print(json.dumps({'model':model,'dictionary':dictionary},indent=2,ensure_ascii=False))
