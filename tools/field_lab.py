# SPDX-License-Identifier: GPL-3.0-or-later
"""One-camera GamePad study. Camera pixels never go to disk or the network."""
import json
from pathlib import Path

import cv2 as cv
import numpy as np

from autolab import colors, event_id, locate, rectify
from color_decision import MeasurementError, summarize
from lab_target import BADGE, FIELDS, TAGS, tag, target
from optics import MTF, edge_target, spatial, summarize_spatial
from research import optimize
from warpu_qa import Driver, Failure, Mock

WINDOW = 'WarpU Field Lab    /    Esc'
CAPTURE_LIMIT = 7.
SAMPLES = 8


class CaptureIssue(Exception):
    """Fixed local explanation. No camera data or network replies."""


class Camera:
    def __init__(self, source):
        from lab_camera import open_camera
        self.cam = open_camera(source)

    def start(self):
        if not self.cam.read()[0]:
            raise Failure('No camera image. Check permissions and other apps.')
        cv.namedWindow(WINDOW, cv.WINDOW_NORMAL)
        cv.setWindowProperty(WINDOW, cv.WND_PROP_FULLSCREEN, cv.WINDOW_FULLSCREEN)
        self.show(target())

    def show(self, frame):
        cv.imshow(WINDOW, frame)
        if cv.waitKey(10) == 27:
            raise KeyboardInterrupt

    def read(self):
        if cv.waitKey(1) == 27 or cv.getWindowProperty(WINDOW, cv.WND_PROP_VISIBLE) < 1:
            raise KeyboardInterrupt
        ok, image = self.cam.read()
        if not ok:
            raise CaptureIssue('Камера перестала отвечать. Освободите её и проверьте предпросмотр.')
        return image

    def close(self):
        self.cam.release()
        cv.destroyAllWindows()


def _is_field(rgb, field):
    # Reject an old chart or another field even if the console badge is fresh.
    mid = np.median(rgb, axis=0)
    if np.percentile(abs(rgb-mid), 95) > 40:
        return False
    if field in ('dark', 'gray'):
        return np.ptp(mid) < 60
    k = ['red', 'green', 'blue'].index(field)
    return mid[k]-max(np.delete(mid, k)) > 25


def _delta(a, b):
    d = b-a
    return dict(mae=float(abs(d).mean()), p95=float(np.percentile(abs(d), 95)),
                delta_rgb=d.tolist())


class Study:
    def __init__(self, driver, camera):
        self.driver, self.camera = driver, camera
        self.clock = driver.clock.monotonic
        self.report = dict(schema='warpu.field.v1', simulated=driver.simulated, complete=False,
                           color=None, fields={}, spatial={}, settings={}, reason='partial',
                           problems=[], samples=[])

    def change(self, name):
        s = self.driver.ask(name)  # acknowledgement describes the previous state
        if not (s['screen']=='stream' and s.get('owned') == 1 and
                s.get('run') == self.driver.run and s.get('target_fps') == 60 and s.get('kbps') == 3500):
            raise Failure('Lost the owned test session.')
        if s['ms'] >= 550000:
            raise Failure('Open a fresh Full WarpU test session.')

    def acquire(self, mode, field=None):
        """Read the actual console badge and a unique host pulse before each streamed target."""
        started = self.clock()
        samples = []
        row = dict(mode=mode, field=field, accepted=0, discarded=0, elapsed_ms=0)
        self.report['samples'].append(row)
        local = mode in ('native','endref') or (field and mode=='n'+field)
        code = len(self.report['samples'])
        pattern = edge_target() if mode in MTF else target(field=field)
        self.change(mode)
        # Wake an idle desktop even when the previous image was identical.
        # The local reference covers the full screen, so no host code is
        # visible there. Its distinct native badge is the transition.
        if local:
            self.camera.show(target(event=code))
        self.camera.show(pattern if local else target(event=code))
        synced = bool(local)
        stable_since = None
        next_sample = started
        try:
            while self.clock()-started < CAPTURE_LIMIT:
                image = self.camera.read()
                now = self.clock()
                if now-started >= CAPTURE_LIMIT:
                    break
                if now < next_sample:
                    continue
                next_sample = now+.045
                views = [H for _, H, label in locate(image) if label == mode]
                row['discarded'] += 1
                if len(views) != 1:
                    stable_since = None
                    continue
                board = rectify(image, views[0])
                event = event_id(board)
                if not synced:
                    if event == code:
                        self.camera.show(pattern)
                        synced = True
                    continue
                if event is not None:
                    stable_since = None
                    continue
                if stable_since is None:
                    stable_since = now
                if now-stable_since < .45:
                    continue
                if mode in MTF:
                    try:
                        value = spatial(board)
                    except ValueError:
                        continue
                else:
                    value = colors(board)
                    if field and not _is_field(value, field):
                        continue
                    if not field and np.ptp(value.mean(axis=1)) < 85:
                        continue
                samples.append(value)
                row['accepted'] += 1
                row['discarded'] -= 1
                if len(samples) == SAMPLES:
                    return samples
            why = ('Нет свежего кадра с ПК. Проверьте захват рабочего стола и видимость меток.'
                   if not synced else 'Проверьте фокус, четыре угла GamePad и фиксацию экспозиции.')
            raise CaptureIssue(mode+' · '+why)
        finally:
            row['elapsed_ms'] = round((self.clock()-started)*1000)

    def run(self):
        d, out = self.driver, self.report
        try:
            self.camera.start()
            if d.ready()['ms'] > 285000:
                raise Failure('Open a fresh Full WarpU test session.')
            d.profile = 'response'
            d.ask('response')
            d.ask('start')
            d.wait(30, lambda s: s['screen']=='stream' and s.get('owned')==1 and
                   s.get('run')==d.run and s.get('target_fps')==60 and
                   s.get('kbps')==3500 and s.get('fps',0)>0, 'No active 60 Hz trial.')
            try:
                self.study()
            except MeasurementError as exc:
                out.update(reason=exc.reason, settings={})
                out['problems'].append(out['samples'][-1]['mode']+' · Повторите замер при неизменном освещении.')
            except CaptureIssue as exc:
                out.update(reason='partial', settings={})
                out['problems'].append(str(exc))
            self.change('normal')
            d.stop()
        finally:
            try:
                d.cleanup()
            finally:
                self.camera.close()
        return out

    def study(self):
        out = self.report
        decision = optimize(self.acquire)
        # A chart winner is provisional until corroborated by the full-screen fields.
        proposed = decision.pop('settings', {})
        out['color'] = decision
        margin = max(row['threshold'] for row in decision['passes'])
        worse = False
        native = {}
        for name in FIELDS:
            # Bracket both streamed captures with native fields on the very same panel.
            start, n0 = summarize(self.acquire('n'+name, name), SAMPLES)
            base, nb = summarize(self.acquire('s'+name, name), SAMPLES)
            candidate, nc = None, 0
            if decision['confirmed']:
                # s* restores the baseline. Re-apply the winner itself with this host field.
                candidate, nc = summarize(self.acquire(decision['selected'], name), SAMPLES)
            end, n1 = summarize(self.acquire('n'+name, name), SAMPLES)
            drift = float(np.percentile(abs(end-start), 95))
            if drift > 6:
                raise CaptureIssue(name+' · Изменился локальный эталон. Зафиксируйте камеру и свет.')
            native[name] = ref = (start+end)/2
            limit = max(margin, drift, n0, n1, nb, nc)
            pair = dict(base=_delta(ref, base), drift=drift, threshold=limit)
            out['fields'][name] = pair
            if candidate is not None:
                pair['candidate'] = _delta(ref, candidate)
                if any(pair['candidate'][k] > pair['base'][k]+limit for k in ('mae','p95')):
                    out['problems'].append(name+' · Рост ошибки на сплошной заливке.')
                    worse = True
        if np.median(native['gray']-native['dark']) < 25:
            raise CaptureIssue('Не различаются тёмная и серая заливки. Проверьте автоэкспозицию.')
        details = {}
        for name in MTF:
            details[name] = self.acquire(name)
            out['spatial'] = summarize_spatial(details)
        out['complete'] = True
        out['reason'] = 'field_regression' if worse else decision['reason']
        if out['simulated']:
            out['reason'] = 'simulation'
        elif not worse and decision['confirmed']:
            out['settings'] = proposed


class DemoConsole(Mock):
    mode = None
    def request(self, name):
        if name in TAGS or name=='normal':
            if self.started is None:
                raise AssertionError('trial must be active')
            self.mode = name
            return super().request('status')
        return super().request(name)


class DemoCamera:
    """Synthetic optical loop. Feed real pixels through the same detector, clock and state machine."""
    def __init__(self, console):
        self.console = console
        self.closed = False
        self.transform = cv.getPerspectiveTransform(
            np.float32([[0,0],[1279,0],[1279,719],[0,719]]),
            np.float32([[22,17],[749,28],[737,436],[12,419]]))

    def start(self):
        pass

    def show(self, board):
        mode = self.console.mode
        local = mode in ('native','endref') or mode in ['n'+key for key in FIELDS]
        image = board.copy()
        if not local and mode!='lim709':
            image = cv.convertScaleAbs(image, alpha=.81, beta=23)
        if mode in MTF:
            image = cv.GaussianBlur(image,(21,21),1+MTF.index(mode))
        tag(image, BADGE, 4+TAGS.index(mode))
        self.view = cv.warpPerspective(image, self.transform, (768,452))

    def read(self):
        self.console.sleep(.08)
        return self.view

    def close(self):
        self.closed = True


def execute(req):
    if req['mode']=='demo':
        console = DemoConsole()
        report = Study(Driver(console,lambda _:None,console),DemoCamera(console)).run()
    else:
        import socket
        from warpu_qa import Client, PORT, private_ip
        ip = private_ip(req['ip'])
        key = bytes.fromhex(req.pop('key'))
        if len(key)!=16:
            raise ValueError
        with socket.socket(socket.AF_INET,socket.SOCK_DGRAM) as sock:
            sock.connect((ip,PORT))
            driver = Driver(Client(sock,key),lambda _:None)
            report = Study(driver,Camera(req['primary'])).run()
    from field_report import render
    prefix = req['out']
    Path(prefix+'.json').write_text(json.dumps(report,indent=2,allow_nan=False,ensure_ascii=False),encoding='utf8')
    Path(prefix+'.html').write_text(render(report),encoding='utf8')
    return 'OK' if report['complete'] else 'PARTIAL'
