# SPDX-License-Identifier: GPL-3.0-or-later
"""Keep fullscreen and analysis event loops separate from the desktop UI."""
import json
from pathlib import Path
import socket
import sys
from warpu_qa import Client, Driver, Failure, PORT, private_ip


def execute(req):
    mode=req['mode']
    if mode in ('field','demo'):
        from field_lab import execute as study
        return study(req)
    if mode=='movie':
        from autolab import analyze,save
        report=analyze(Path(req['path']))
        save(report,req['out'])
        return 'OK' if report['complete'] else 'PARTIAL'
    if mode=='target':
        import cv2 as cv
        from lab_target import target
        cv.imshow('WarpU',target())
        while cv.getWindowProperty('WarpU',cv.WND_PROP_VISIBLE)>0 and cv.waitKey(40)!=27:
            pass
        cv.destroyAllWindows()
        return 'OK'
    ip=private_ip(req['ip'])
    key=bytes.fromhex(req.pop('key'))
    if len(key)!=16:
        raise ValueError
    if mode=='run':
        from autolab import present
        present(ip,key)
        return 'OK'
    with socket.socket(socket.AF_INET,socket.SOCK_DGRAM) as sock:
        sock.connect((ip,PORT))
        driver=Driver(Client(sock,key),lambda r:None)
        if mode in ('tap','physical'):
            from input_lab import run
            data=run(driver,mode=='physical')
        elif mode in ('spatial','cadence','optimize'):
            from research import run
            data=run(driver,mode,req['primary'],req['secondary'])
        else:
            raise ValueError
        Path(req['out']+'.json').write_text(json.dumps(data,indent=2,allow_nan=False))
        return data['selected'] if mode=='optimize' else 'OK'


if __name__=='__main__':
    try:
        result=execute(json.loads(sys.stdin.buffer.readline(32768)))
        print('RESULT '+result)
    except Failure as exc:
        # Failure messages are fixed by the local driver, never server input.
        print('FAIL '+str(exc))
        sys.exit(1)
    except KeyboardInterrupt:
        sys.exit(2)
    except Exception as exc:
        print('FAIL '+type(exc).__name__)
        sys.exit(1)
