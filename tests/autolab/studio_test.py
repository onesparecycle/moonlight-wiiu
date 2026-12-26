# SPDX-License-Identifier: GPL-3.0-or-later
from pathlib import Path
import os,sys,time,tempfile
os.environ['QT_QPA_PLATFORM']='offscreen'
sys.path.insert(0,str(Path(__file__).resolve().parents[2]/'tools'))
from unittest.mock import patch
import cv2 as cv
import numpy as np
from lab_target import target
from lab_camera import inspect,endpoint,MJPEG
from research import consensus
import studio


class Stream:
    def __init__(self):
        self.data=b'--frame\r\n'+cv.imencode('.jpg',target())[1].tobytes()+b'\r\n'
    def read1(self,n):
        data,self.data=self.data[:3072],self.data[3072:]
        return data


class Camera:
    released=0
    def read(self):
        time.sleep(.015)
        return True,target()
    def release(self):
        Camera.released+=1


def test():
    assert endpoint('http://127.0.0.1:8080/a')==('127.0.0.1',8080,'/a')
    for bad in ['https://10.0.0.1:42/a','http://name:pass@10.1.2.3:9/','http://8.8.8.8:8080/x','file:///etc/hosts','http://10.1.2.3:9/?token=x']:
        try:
            endpoint(bad)
        except ValueError:
            continue
        raise AssertionError('unsafe endpoint')
    cam=MJPEG.__new__(MJPEG)
    cam.buf=bytearray()
    cam.response=Stream()
    ok,im=cam.read()
    assert ok and '4 угла' in inspect(im)[1]
    assert 'Нет мишени' in inspect(np.zeros_like(im))[1]
    winner=dict(selected='full601',confirmed=True,settings={'video_levels':'full'})
    assert consensus(winner,winner)['confirmed']
    veto=consensus(winner,dict(selected='lim601',confirmed=True))
    assert veto['selected']=='base' and 'settings' not in veto
    assert not consensus(winner,dict(confirmed=False))['confirmed']
    app=studio.W.QApplication([])
    s=studio.Studio([('USB',0),('Phone',1)])
    s.show()
    assert s.selection()==[0,None]
    s.pickers[1].setCurrentIndex(1)
    s.toggle()
    assert not s.threads
    s.pickers[1].setCurrentIndex(2)
    assert s.selection()==[0,1]
    with patch.object(studio,'open_camera',lambda n:Camera()):
        s.toggle()
        try:
            end=time.monotonic()+6
            while time.monotonic()<end:
                app.processEvents()
                if all('4 угла' in l.text() for l in s.notes):
                    break
                time.sleep(.025)
            assert all('4 угла' in l.text() for l in s.notes)
            if len(sys.argv)>1:
                s.grab().save(sys.argv[1])
        finally:
            assert s.stop_preview()
        assert Camera.released==2
    s.ip.setText('192.168.1.2')
    s.key.setText('bad')
    s.trial()
    assert not s.job
    with tempfile.TemporaryDirectory() as td:
        s.directory=lambda:Path(td)
        s.launch(dict(mode='movie',path='missing.mov'))
        end=time.monotonic()+12
        while s.job and time.monotonic()<end:
            app.processEvents()
            time.sleep(.02)
        assert not s.job and not s.key.text() and s.start.isEnabled()
    s.close()
    print('Dual preview, image checks, camera veto, invalid code, worker recovery passed')


if __name__=='__main__':
    test()
