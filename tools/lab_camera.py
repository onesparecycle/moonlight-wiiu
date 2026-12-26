# SPDX-License-Identifier: GPL-3.0-or-later
"""Local USB/Continuity cameras and an optional bounded LAN MJPEG reader."""
import http.client
import ipaddress
import time
import threading

_detector_lock=threading.Lock()
from urllib.parse import urlsplit
import cv2 as cv
import numpy as np


def sources():
    from cv2_enumerate_cameras import enumerate_cameras
    try:
        devices=enumerate_cameras()
    except (OSError,RuntimeError,NotImplementedError):
        devices=[]
    return [(f'{d.name}  ·  {d.index}',int(d.index)) for d in devices]


def endpoint(url):
    p=urlsplit(url)
    ip=ipaddress.IPv4Address(p.hostname or '')
    if (p.scheme!='http' or p.username is not None or p.query or p.fragment or not p.port
        or not any(ip in ipaddress.ip_network(n) for n in
                   ('127.0.0.0/8','192.168.0.0/16','10.0.0.0/8','172.16.0.0/12'))):
        raise ValueError('Use http://LAN-IP:port/path without credentials')
    return str(ip),p.port,p.path or '/'


class MJPEG:
    def __init__(self,url):
        ip,port,path=endpoint(url)
        self.conn=http.client.HTTPConnection(ip,port,timeout=3)
        self.buf=bytearray()
        try:
            self.conn.request('GET',path)
            self.response=self.conn.getresponse()
            if self.response.status!=200 or self.response.headers.get_content_type()!='multipart/x-mixed-replace':
                raise ValueError('Expected MJPEG multipart stream')
        except Exception:
            self.conn.close()
            raise

    def read(self):
        end=time.monotonic()+3
        while len(self.buf)<6_000_000 and time.monotonic()<end:
            start=self.buf.find(b'\xff\xd8')
            stop=self.buf.find(b'\xff\xd9',start+2)
            if start>=0 and stop>start:
                data=bytes(self.buf[start:stop+2])
                del self.buf[:stop+2]
                image=cv.imdecode(np.frombuffer(data,np.uint8),cv.IMREAD_COLOR)
                return image is not None,image
            block=self.response.read1(65536)
            if not block:
                break
            self.buf.extend(block)
        return False,None

    def release(self):
        self.response.close()
        self.conn.close()


def open_camera(device):
    if isinstance(device,str):
        return MJPEG(device)
    cam=cv.VideoCapture(device)
    if not cam.isOpened():
        cam.release()
        raise OSError('Camera unavailable')
    cam.set(cv.CAP_PROP_BUFFERSIZE,1)
    cam.set(cv.CAP_PROP_FRAME_WIDTH,1920)
    cam.set(cv.CAP_PROP_FRAME_HEIGHT,1080)
    return cam


def inspect(image):
    from autolab import locate,rectify,colors,MODEL
    image=image.copy()
    with _detector_lock:
        boards=locate(image)
    if not boards:
        return image,'Нет мишени · покажите все четыре угла экрана'
    lines=[]
    centers=[]
    for xy,H,mode in boards:
        b=rectify(image,H)
        g=cv.cvtColor(b,cv.COLOR_BGR2GRAY)
        corners=cv.perspectiveTransform(MODEL.reshape(-1,1,2)/2,H).reshape(4,4,2)
        focus=float(cv.Laplacian(g[5:55,5:55],cv.CV_32F).var())
        v=colors(b).mean(1)
        hints=[]
        if np.mean(np.linalg.norm(corners[:,1]-corners[:,0],axis=1))<38:
            hints.append('приблизьте камеру')
        if focus<120:
            hints.append('проверьте фокус')
        if np.ptp(v)<110:
            hints.append('мало контраста')
        if np.count_nonzero(v>250)>6 or np.count_nonzero(v<5)>7:
            hints.append('проверьте экспозицию')
        cv.polylines(image,[corners.mean(1).round().astype(np.int32)],True,
                     (15,180,255) if hints else (165,227,0),3,cv.LINE_AA)
        centers.append(xy[1])
        lines.append((mode or 'Экран')+' · '+(', '.join(hints) or '4 угла, фокус и контраст в норме'))
    if len(centers)==2 and abs(centers[0]-centers[1])>=image.shape[0]*.12:
        lines.append('Выровняйте экраны по высоте')
    return image,'\n'.join(lines)
