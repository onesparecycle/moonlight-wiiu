# SPDX-License-Identifier: GPL-3.0-or-later
"""Test paired local trigger bits and streamed response on a single panel."""
from pathlib import Path
import sys
sys.path.insert(0,str(Path(__file__).resolve().parents[2]/'tools'))
from autolab import Capture,cv,target

def test():
    capture=Capture()
    for i in range(13):
        for j in range(96):
            if j in (0,6):
                board=target('padlab',64+(i-1 if i and not j else i))
                for k in range(4):
                    y=200+80*k
                    level=255*((i>>k)&1)
                    board[y:y+80,8:120]=level
                    board[y:y+80,1160:1272]=255-level
                frame=cv.resize(board,(640,360))
            capture.add((i*96+j)/120,frame)
    r=capture.result()
    assert r['complete'] and len(r['input_marker_ms']['events'])==12
    assert r['input_marker_ms']['median']==50
    print('12 matching local X events, 50 ms optical delay')

if __name__=='__main__':
    test()
