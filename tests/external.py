"""Reproduce restricted word-level diagnostics from separately obtained public annotations."""
import csv, json, re, subprocess, argparse, pathlib
root=pathlib.Path(__file__).resolve().parent.parent
parser=argparse.ArgumentParser()
parser.add_argument('--toefl',type=pathlib.Path,required=True)
parser.add_argument('--makes-sense',type=pathlib.Path,required=True)
args=parser.parse_args()
seen={line.split('\t')[0] for line in (root/'tests/cases.tsv').read_text().splitlines() if line and not line.startswith('#')}
def single(a,b):
    return bool(re.fullmatch('[a-z]{3,24}',a or '') and re.fullmatch('[a-z]{3,24}',b or '') and a!=b)
with args.toefl.open() as f:
    toefl=list(dict.fromkeys((r['Misspelling'],r['Correction']) for r in csv.DictReader(f,delimiter='\t')
                 if r['Type']=='M' and single(r['Misspelling'],r['Correction']) and r['Misspelling'] not in seen))
with args.makes_sense.open() as f:
    rows=[json.loads(x) for x in f]
    upstream=list(dict.fromkeys((r['typed'],r['truth']) for r in rows if single(r['typed'],r['truth'])))
for name, cases in [('toefl',toefl),('upstream_real',upstream)]:
    for mode in ('model','legacy','weighted','dictionary'):
        options=[] if mode=='model' else ['--'+mode]
        p=subprocess.run([str(root/'build/autocorrect-cli'),str(root/'model'),*options],
            input=''.join(a+'\n' for a,b in cases),capture_output=True,text=True,check=True)
        actual=[r.split('\t')[0] for r in p.stdout.splitlines()]
        assert len(actual)==len(cases)
        print(json.dumps({'cohort':name,'mode':mode,'n':len(cases),'correct':sum(b==c for (a,b),c in zip(cases,actual)),
            'incorrect_changes':sum(a!=c and c!=b for (a,b),c in zip(cases,actual)),'unchanged':sum(a==c for (a,b),c in zip(cases,actual))}))
