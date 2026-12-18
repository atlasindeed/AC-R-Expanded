from audit import gate,digest
from tempfile import TemporaryDirectory
from pathlib import Path

with TemporaryDirectory() as temp:
    root=Path(temp)
    stage=root/'stage'
    stage.mkdir()
    def blocked():
        try:gate(stage,review)
        except ValueError:return
        raise AssertionError('unexpected approval')
    review=root/'review'
    header='path,sha256,classification,evidence\n'
    review.write_text(header)
    blocked()
    p=stage/'test.txt'
    p.write_text('synthetic')
    blocked()
    review.write_text(header+f'test.txt,{digest(p)},original,test only\n')
    gate(stage,review)
    p.write_text('changed')
    blocked()
    p.write_text('synthetic')
    (stage/'link').symlink_to(p)
    blocked()
    (stage/'link').unlink()
    p.rename(stage/'test.bin')
    review.write_text(header+f'test.bin,{digest(stage/"test.bin")},original,test only\n')
    blocked()
    print('empty, unknown, changed, symlink and prohibited extension blocked')

# Exercise the historical comparison independently of local Git history.
from subprocess import CompletedProcess
from unittest.mock import patch
from audit import classify

with TemporaryDirectory() as temp:
    p=Path(temp)/'build.py'
    p.write_bytes(b'study')
    for status,data,expected in [(128,b'study','unverified'),(0,b'old','unverified'),(0,b'study','original')]:
        with patch('audit.subprocess.run',return_value=CompletedProcess([],status,data)):
            category,source,_=classify('tools/foundry/build.py',p)
            assert category==expected and '780fc31' in source
    print('unavailable, changed and matching historical blobs checked')
