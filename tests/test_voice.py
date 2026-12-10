"""Exercise the compiled voice worker with deterministic PCM and a local CLI fixture."""
from pathlib import Path
from tempfile import TemporaryDirectory
import os
import subprocess

with TemporaryDirectory() as folder:
    root=Path(folder)
    def executable(name,source):
        path=root/name
        path.write_text("#!/usr/bin/python3\n"+source)
        path.chmod(0o755)
        return str(path)
    executable("arecord", """import os, sys, struct
mode=os.environ['FIXTURE']
n=16000 if mode=='partial' else 48000
for i in range(n):
    x=0 if mode=='silent' or i>=1600 else 3000 if i%2 else -3000
    sys.stdout.buffer.write(struct.pack('<h',x))
""")
    cli=executable("whisper", """import sys, wave, os
with wave.open(sys.argv[sys.argv.index('-f')+1],'rb') as w:
    assert (w.getnchannels(),w.getframerate(),w.getnframes())==(1,16000,48000)
    assert w.readframes(1)==b'\\x48\\xf4'  # onset at sample zero
if os.environ['FIXTURE']=='error':sys.exit(1)
print(' Apple! ' if os.environ['FIXTURE']=='word' else 'apple pie')
""")
    for mode,lines,ok in [
        ("partial",["recording"],False),("silent",["recording","recorded","result silence"],True),
        ("word",["recording","recorded","result apple"],True),("phrase",["recording","recorded","result unknown"],True),
        ("error",["recording","recorded"],False)
    ]:
        env={**os.environ,"PATH":folder+":"+os.environ["PATH"],"MIC":"fixture","WHISPER_CLI":cli,"WHISPER_MODEL_PATH":"fixture","FIXTURE":mode}
        proc=subprocess.run(["build/voice"],env=env,capture_output=True,text=True,timeout=5)
        assert (proc.returncode==0)==ok and proc.stdout.splitlines()==lines,(mode,proc)
print("Voice PCM onset, 3s length, silence, exact word, phrase and process failures passed")
