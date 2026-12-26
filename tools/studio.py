#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""WarpU desktop lab. Only explicit user actions open cameras or the network."""
from datetime import datetime
import json
from pathlib import Path
import sys
import time
from PySide6 import QtCore as C, QtGui as G, QtWidgets as W
from lab_camera import inspect,open_camera,sources,endpoint
from warpu_live import private_ip

HERE=Path(__file__).resolve().parent
MODES={
    'run':('Цвет и задержка','Снимайте оба экрана в 120 или 240 fps. Монитор слева, GamePad справа.'),
    'cadence':('Равномерность кадров','Снимайте оба экрана в 240 fps. Быстро меняющиеся контрастные полосы.'),
    'spatial':('Резкость и текст','Снимайте GamePad крупно. Зафиксируйте фокус, достаточно 60 fps.'),
    'optimize':('Автоподбор цвета','Нужен прямой вид GamePad. Вторая камера должна подтвердить выбор первой.'),
    'physical':('Физическая кнопка X','Нажимайте X 12 раз по подсказке. Снимайте GamePad и внешний LED, если он есть.'),
    'tap':('Автотест X через API','На экране подтверждения нажмите ZL вместо A. Закройте игры. Будет 12 импульсов X.'),
}


class Preview(C.QThread):
    status=C.Signal(str)
    def __init__(self,source,parent):
        super().__init__(parent)
        self.source=source
        self.latest=None

    def run(self):
        cam=None
        try:
            cam=open_camera(self.source)
            start=last=time.monotonic()
            count=0
            rate='…'
            while not self.isInterruptionRequested():
                ok,frame=cam.read()
                if not ok:
                    raise OSError
                count+=1
                now=time.monotonic()
                if now-start>=1:
                    rate=f'{count/(now-start):.1f}'
                    start,count=now,0
                if now-last<.12:
                    continue
                last=now
                img,tip=inspect(frame)
                h,w=img.shape[:2]
                view=G.QImage(img.data,w,h,img.strides[0],G.QImage.Format_BGR888).copy()
                self.latest=(view,f'{w} × {h}  ·  {rate} fps\n{tip}')
        except Exception:
            self.status.emit('Нет изображения. Проверьте доступ к камере, источник и занятость устройства.')
        finally:
            if cam is not None:
                cam.release()


class Studio(W.QWidget):
    def __init__(self,devices=None):
        super().__init__()
        self.setWindowTitle('WarpU • Optical Lab 3.9.6')
        self.resize(1060,730)
        self.threads=[]
        self.job=None
        self.output=None
        self.devices=devices
        self.setStyleSheet("""
        QWidget{background:#f2f7fb;color:#12344b;font:15px "Segoe UI","Helvetica Neue",sans-serif}
        QLabel#title{font-size:27px;font-weight:700;color:#103954}
        QLabel#view{background:#112e43;color:#b8dce8;border-radius:13px;font-size:16px}
        QLabel#note{color:#24667a}
        QLineEdit,QComboBox,QPushButton{background:white;border:1px solid #bfdae6;border-radius:9px;padding:8px}
        QPushButton{font-weight:600} QPushButton:hover{background:#d7eef8}
        QPushButton#go{background:#006b8b;color:white;padding:11px 24px}
        QPushButton:disabled,QPushButton#go:disabled{background:#dee7eb;color:#69828d}
        """)
        root=W.QVBoxLayout(self)
        root.setContentsMargins(23,18,23,18)
        root.setSpacing(11)
        def row(parent=root):
            layout=W.QHBoxLayout()
            layout.setSpacing(10)
            parent.addLayout(layout)
            return layout
        def button(layout,text,fn):
            b=W.QPushButton(text)
            b.clicked.connect(fn)
            layout.addWidget(b)
            return b
        def label(layout,text,style='note',stretch=0):
            l=W.QLabel(text)
            l.setObjectName(style)
            l.setWordWrap(True)
            layout.addWidget(l,stretch)
            return l
        top=row()
        label(top,'WarpU   /   Optical Lab','title',1)
        button(top,'Декодер CSV',self.decoder_file)
        button(top,'Инструкция',self.guide)
        self.movie=button(top,'Открыть MOV / MP4',self.movie_file)
        control=row()
        self.refresh=button(control,'Найти камеры',self.scan)
        self.preview=button(control,'Предпросмотр',self.toggle)
        self.target=button(control,'Показать мишень',lambda:self.launch({'mode':'target'}))
        label(control,'Мишень закрывается клавишей Esc',stretch=1)
        panes=row()
        self.pickers=[]
        self.views=[]
        self.notes=[]
        self.urls=[]
        for i in range(2):
            col=W.QVBoxLayout()
            panes.addLayout(col,1)
            picker=W.QComboBox()
            picker.setMinimumContentsLength(12)
            picker.setSizeAdjustPolicy(W.QComboBox.AdjustToMinimumContentsLengthWithIcon)
            col.addWidget(picker)
            self.pickers.append(picker)
            url=W.QLineEdit()
            url.setPlaceholderText('http://192.168.1.30:8080/video')
            col.addWidget(url)
            self.urls.append(url)
            picker.currentIndexChanged.connect(lambda _,j=i:self.urls[j].setVisible(self.pickers[j].currentData()=='url'))
            view=label(col,'Камера '+str(i+1),'view',1)
            view.setMinimumSize(320,180)
            view.setAlignment(C.Qt.AlignCenter)
            view.setSizePolicy(W.QSizePolicy.Ignored,W.QSizePolicy.Expanding)
            self.views.append(view)
            note=label(col,'')
            note.setMinimumHeight(60)
            self.notes.append(note)
        self.mode=W.QComboBox()
        for key,(title,_) in MODES.items():
            self.mode.addItem(title,key)
        form=row()
        form.addWidget(self.mode,2)
        self.ip=W.QLineEdit()
        self.ip.setPlaceholderText('IPv4 консоли')
        form.addWidget(self.ip,1)
        self.key=W.QLineEdit()
        self.key.setPlaceholderText('Код Live')
        self.key.setEchoMode(W.QLineEdit.Password)
        self.key.setMaxLength(48)
        form.addWidget(self.key,1)
        self.start=button(form,'Запустить',self.trial)
        self.start.setObjectName('go')
        self.hint=label(root,'')
        self.mode.currentIndexChanged.connect(self.help_mode)
        self.help_mode()
        label(root,'Full WarpU test → X → A (для автотеста X выберите ZL). Скройте код кнопкой B дважды. Запустите запись на телефоне отдельно.')
        bottom=row()
        self.status=label(bottom,'Предпросмотр локальный. Запись с камер не сохраняется.',stretch=1)
        self.results=button(bottom,'Результаты',self.folder)
        self.tick=C.QTimer(self)
        self.tick.timeout.connect(self.update_views)
        self.tick.start(120)
        self.scan()

    def help_mode(self):
        self.hint.setText(MODES[self.mode.currentData()][1])

    def scan(self):
        try:
            dev=sources() if self.devices is None else self.devices
        except Exception:
            dev=[]
        for i,p in enumerate(self.pickers):
            p.clear()
            p.addItem('Без второй камеры' if i else 'Выберите камеру',None)
            for name,index in dev:
                p.addItem(name,index)
            for index in range(4):
                p.addItem('OpenCV '+str(index),index)
            p.addItem('MJPEG · локальная сеть / USB','url')
            p.setCurrentIndex(0 if i or not dev else 1)
            self.urls[i].hide()
        self.status.setText(f'Найдено источников: {len(dev)}. Проверьте выбранное устройство в предпросмотре.')

    def selection(self):
        items=[p.currentData() for p in self.pickers]
        for j,value in enumerate(items):
            if value=='url':
                items[j]=self.urls[j].text().strip()
                endpoint(items[j])
        if items[0] is None or items[0]==items[1]:
            raise ValueError
        return items

    def busy(self,flag):
        for w in [self.mode,self.ip,self.key,self.movie,self.start,self.target,self.preview,self.refresh,*self.pickers,*self.urls]:
            w.setEnabled(not flag)

    def toggle(self):
        if self.threads:
            self.stop_preview()
            return
        try:
            devices=self.selection()
        except ValueError:
            self.status.setText('Проверьте адрес MJPEG или выберите разные камеры.')
            return
        for i,source in enumerate(devices):
            if source is not None:
                t=Preview(source,self)
                t.status.connect(self.notes[i].setText)
                self.threads.append(t)
                self.notes[i].setText('Открываю камеру…')
                t.start()
        self.status.setText('Проверьте фокус и положение экрана. FPS измеряется в окне предпросмотра.')
        self.preview.setText('Остановить камеры')
        for widget in [self.refresh,*self.pickers,*self.urls]:
            widget.setEnabled(False)

    def stop_preview(self):
        for t in self.threads:
            t.requestInterruption()
        if any(not t.wait(3500) for t in self.threads):
            self.status.setText('Дождитесь освобождения камеры и повторите.')
            return False
        for t in self.threads:
            t.latest=None
            t.deleteLater()
        self.threads.clear()
        for i,v in enumerate(self.views):
            v.setText('Камера '+str(i+1))
            self.notes[i].clear()
        self.status.setText('Камеры освобождены.')
        self.preview.setText('Предпросмотр')
        self.busy(False)
        return True

    def update_views(self):
        for i,t in enumerate(self.threads):
            pair=t.latest
            if pair:
                img,hint=pair
                t.latest=None
                v=self.views[i]
                v.setPixmap(G.QPixmap.fromImage(img).scaled(v.size(),C.Qt.KeepAspectRatio,C.Qt.SmoothTransformation))
                self.notes[i].setText(hint)

    def guide(self):
        doc=HERE.parent/'docs/autolab.md'
        G.QDesktopServices.openUrl(C.QUrl.fromLocalFile(str(doc if doc.exists() else HERE.parent/'START-HERE.md')))

    def directory(self):
        path=Path(C.QStandardPaths.writableLocation(C.QStandardPaths.DocumentsLocation))/'WarpU'
        path.mkdir(parents=True,exist_ok=True)
        return path

    def folder(self):
        G.QDesktopServices.openUrl(C.QUrl.fromLocalFile(str(self.directory())))

    def decoder_file(self):
        path,_=W.QFileDialog.getOpenFileName(self,'WarpU Decoder Lab','','CSV (decoder-*.csv *.CSV)')
        if not path:
            return
        from decoder_report import save
        try:
            prefix=self.directory()/datetime.now().strftime('Decoder-%Y%m%d-%H%M%S-%f')
            page=save(path,prefix)
            G.QDesktopServices.openUrl(C.QUrl.fromLocalFile(str(page)))
            self.status.setText(str(page))
        except (ValueError,OSError) as exc:
            self.status.setText('Ошибка CSV · '+str(exc))

    def movie_file(self):
        path,_=W.QFileDialog.getOpenFileName(self,'Запись камеры','','Видео (*.mov *.MOV *.mp4 *.MP4 *.mkv)')
        if path:
            self.launch(dict(mode='movie',path=path))

    def trial(self):
        mode=self.mode.currentData()
        try:
            ip=private_ip(self.ip.text().strip())
            key=bytes.fromhex(self.key.text().replace('-',''))
            if len(key)!=16:
                raise ValueError
            a,b=self.selection() if mode=='optimize' else (None,None)
        except Exception:
            self.status.setText('Проверьте локальный IPv4, код Live и выбор камер для автоподбора.')
            return
        self.launch(dict(mode=mode,ip=ip,key=key.hex(),primary=a,secondary=b))

    def launch(self,req):
        if self.job:
            return
        mode=req['mode']
        if mode!='target' and not self.stop_preview():
            return
        self.key.clear()
        try:
            self.output=self.directory()/(mode+'-'+datetime.now().strftime('%Y%m%d-%H%M%S-%f'))
        except OSError:
            self.status.setText('Нет доступа к папке документов.')
            return
        req['out']=str(self.output)
        self.busy(True)
        self.job=C.QProcess(self)
        self.job.finished.connect(lambda code,status:self.finish(code))
        self.job.errorOccurred.connect(lambda e:self.finish(-1) if e==C.QProcess.FailedToStart else None)
        self.status.setText('Выполняется… Для выхода из полноэкранного теста нажмите Esc.')
        self.job.start(sys.executable,[str(HERE/'lab_worker.py')])
        if self.job:
            self.job.write(json.dumps(req).encode()+b'\n')
            self.job.closeWriteChannel()

    def finish(self,code):
        if not self.job:
            return
        result=bytes(self.job.readAllStandardOutput()).decode('utf8','replace').strip().splitlines()
        last=result[-1] if result else ''
        self.job.deleteLater()
        self.job=None
        self.busy(False)
        if self.threads:
            for w in [self.refresh,*self.pickers,*self.urls]:
                w.setEnabled(False)
        if code!=0:
            self.status.setText('Тест прерван. Проверьте Live и камеры. '+(last[5:] if last.startswith('FAIL ') else ''))
            return
        self.status.setText('Недостаточно данных. Открываю частичный отчёт.' if last=='RESULT PARTIAL'
                            else 'Готово. '+(last[7:] if last.startswith('RESULT ') else ''))
        html=self.output.with_suffix('.html')
        if html.exists():
            G.QDesktopServices.openUrl(C.QUrl.fromLocalFile(str(html)))

    def closeEvent(self,event):
        if self.job or not self.stop_preview():
            self.status.setText('Завершите тест перед закрытием.')
            event.ignore()
        else:
            event.accept()


if __name__=='__main__':
    app=W.QApplication(sys.argv)
    window=Studio()
    window.show()
    sys.exit(app.exec())
