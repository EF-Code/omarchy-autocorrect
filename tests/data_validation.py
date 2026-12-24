import pathlib, shutil, subprocess, tempfile, struct
root=pathlib.Path(__file__).resolve().parent.parent
cli=root/'build/autocorrect-cli'
with tempfile.TemporaryDirectory() as td:
    temp=pathlib.Path(td)
    for p in ('student.bin','words.txt','known-english.txt','candidate-scores.bin'):
        shutil.copyfile(root/'model'/p,temp/p)
    def run():
        return subprocess.run([str(cli),str(temp)],input='teh\n',text=True,capture_output=True)
    assert run().stdout.startswith('the\t')
    original=(temp/'student.bin').read_bytes()
    for bad in (original[:-1],b'0000'+original[4:],original[:16]+struct.pack('<f',float('nan'))+original[20:],original[:16]+struct.pack('<f',0.)+original[20:],original[:-1]+bytes([original[-1]^1])):
        (temp/'student.bin').write_bytes(bad)
        assert run().returncode==1
    (temp/'student.bin').write_bytes(original)
    words=(temp/'words.txt').read_bytes()
    (temp/'words.txt').write_bytes(b'X'+words[1:])
    assert run().returncode==1
    (temp/'words.txt').write_bytes(words)
    cache=(temp/'candidate-scores.bin').read_bytes()
    baseline=run().stdout.split('\t')[:3]
    for bad in (cache[:-1], b'X'+cache[1:], cache[:-8]+struct.pack('<d',float('nan'))):
        (temp/'candidate-scores.bin').write_bytes(bad)
        assert run().stdout.split('\t')[:3]==baseline
    (temp/'known-english.txt').write_text('small\n')
    assert run().returncode==1
print('10 data validation cases passed')
