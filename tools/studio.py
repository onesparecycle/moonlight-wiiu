#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""WarpU desktop lab. Only explicit user actions open cameras or the network."""
from datetime import datetime
import json
from pathlib import Path
import sys
import time
from PySide6 import QtCore as C, QtGui as G, QtWidgets as W
from PySide6.QtSvg import QSvgRenderer
from lab_camera import inspect,open_camera,sources,endpoint
from warpu_live import private_ip

HERE=Path(__file__).resolve().parent
MODES={
    'field':('Проверка GamePad','Цвет, пять однотонных полей и резкость. Нужна одна камера. Видео не сохраняется.'),
    'run':('Цвет и задержка','Снимайте оба экрана в 120 или 240 fps. Монитор слева, GamePad справа.'),
    'cadence':('Равномерность кадров','Снимайте оба экрана в 240 fps. Быстро меняющиеся контрастные полосы.'),
    'spatial':('Резкость и текст','Снимайте GamePad крупно. Зафиксируйте фокус, достаточно 60 fps.'),
    'optimize':('Автоподбор цвета','Снимайте GamePad. Вторая камера по желанию. При расхождении сохраняется исходный режим.'),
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


# Draw at the widget scale to stay crisp on Retina and high DPI displays.
def glyph(path, color='#24617a', size=18):
    svg=f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 24 24"><path d="{path}" fill="none" stroke="{color}" stroke-width="1.8" stroke-linecap="round" stroke-linejoin="round"/></svg>'
    pix=G.QPixmap(size*2,size*2)
    pix.fill(C.Qt.transparent)
    paint=G.QPainter(pix)
    QSvgRenderer(svg.encode()).render(paint)
    paint.end()
    pix.setDevicePixelRatio(2)
    return G.QIcon(pix)


PAD= b"""
<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 336 180">
<path d="M37 9H19Q9 9 9 19V37 M299 9H317Q327 9 327 19V37 M37 171H19Q9 171 9 161V143 M299 171H317Q327 171 327 161V143" fill="none" stroke="#52b7b4" stroke-linecap="round" stroke-width="4"/>
<ellipse cx="168" cy="152" rx="114" ry="7" fill="#c6dfe7"/>
<rect x="34" y="21" width="268" height="128" rx="32" fill="#154361"/>
<rect x="38" y="23" width="260" height="120" rx="29" fill="#245876"/>
<rect x="74" y="32" width="188" height="106" rx="8" fill="#082c47"/>
<rect x="82" y="40" width="172" height="90" rx="3" fill="#f3fbff"/>
<path d="M93 51H123V105H93Z" fill="#f57b6b"/>
<path d="M123 51H153V105H123Z" fill="#ffcc5d"/>
<path d="M153 51H183V105H153Z" fill="#42ccae"/>
<path d="M183 51H213V105H183Z" fill="#3ba5e9"/>
<path d="M213 51H243V105H213Z" fill="#8478d8"/>
<path d="M93 109H143V119H93Z" fill="#233654"/>
<path d="M143 109H193V119H143Z" fill="#7f93a5"/>
<path d="M193 109H243V119H193Z" fill="#c7dce5"/>
<g fill="#9cc8d9" stroke="#123b55" stroke-width="3">
<circle cx="56" cy="57" r="11"/><circle cx="280" cy="57" r="11"/></g>
<path d="M48 98H64 M56 90V106" stroke-linecap="round" stroke="#c5e1ed" stroke-width="6"/>
<g fill="#c5e1ed"><circle cx="280" cy="88" r="4"/><circle cx="280" cy="108" r="4"/><circle cx="270" cy="98" r="4"/><circle cx="290" cy="98" r="4"/></g>
</svg>"""


class Picker(W.QComboBox):
    def __init__(self):
        super().__init__()
        self.arrow=glyph('M6 9L12 15L18 9')

    def paintEvent(self,event):
        super().paintEvent(event)
        painter=G.QPainter(self)
        self.arrow.paint(painter,self.width()-26,(self.height()-16)//2,16,16)
        painter.end()


class View(W.QLabel):
    def __init__(self):
        super().__init__()
        self.art=QSvgRenderer(PAD)
        self.setMinimumSize(178,132)
        self.setAlignment(C.Qt.AlignCenter)
        self.setSizePolicy(W.QSizePolicy.Ignored,W.QSizePolicy.Ignored)
        self.setObjectName('view')

    def paintEvent(self,event):
        super().paintEvent(event)
        if self.pixmap().isNull():
            painter=G.QPainter(self)
            scale=min(1.,(self.width()-28)/336,(self.height()-28)/180)
            w,h=336*scale,180*scale
            self.art.render(painter,C.QRectF((self.width()-w)/2,(self.height()-h)/2,w,h))
            painter.end()


class Studio(W.QWidget):
    def __init__(self,devices=None):
        super().__init__()
        self.setWindowTitle('WarpU Studio · Field Lab')
        self.resize(1100,720)
        self.threads=[]
        self.job=None
        self.output=None
        self.devices=devices
        self.setStyleSheet("""
        QWidget{color:#14374e;font:14px "Segoe UI","Helvetica Neue","Inter","DejaVu Sans"}
        Studio{background:#edf5f8}
        QFrame#card{background:white;border:1px solid #d5e5ea;border-radius:20px}
        QLabel#brand{background:#007c83;color:white;border-radius:13px;font-size:23px;font-weight:800}
        QLabel#title{font-size:24px;font-weight:750;color:#12364b}
        QLabel#section{font-size:17px;font-weight:700}
        QLabel#view{background:#e2f2f6;border-radius:14px}
        QLabel#note{color:#476476;font-size:14px}
        QLabel#step{background:#daf5f0;color:#006e72;border-radius:12px;font-weight:700}
        QLineEdit,QComboBox,QPushButton{background:white;border:1px solid #c2d7df;border-radius:10px;padding:9px}
        QComboBox{padding-right:26px}
        QComboBox::drop-down{border:none;background:transparent;width:27px}
        QComboBox::down-arrow{image:none}
        QComboBox#mode{font-size:15px;font-weight:600;background:#eff8fa;border-color:#accfd7}
        QComboBox QAbstractItemView{background:white;selection-background-color:#ddf4f4;selection-color:#14374e}
        QLineEdit:focus,QComboBox:focus,QPushButton:focus{border:1px solid #009b9e}
        QPushButton{font-weight:600;padding:9px 13px}
        QPushButton#link{border-color:transparent;background:transparent;color:#24617a;padding:8px}
        QPushButton:hover,QPushButton#link:hover{background:#def1f5}
        QPushButton#go{background:#00777d;color:white;padding:11px 15px;border-color:#00777d}
        QPushButton#go:hover{background:#006166}
        QPushButton:disabled,QPushButton#go:disabled{background:#dee7eb;color:#69828d}
        """)
        root=W.QVBoxLayout(self)
        root.setContentsMargins(25,18,25,15)
        root.setSpacing(14)

        def row(parent=root):
            layout=W.QHBoxLayout()
            layout.setSpacing(10)
            parent.addLayout(layout)
            return layout

        def card(layout,stretch):
            frame=W.QFrame()
            frame.setObjectName('card')
            col=W.QVBoxLayout(frame)
            col.setContentsMargins(20,18,20,18)
            col.setSpacing(12)
            layout.addWidget(frame,stretch)
            return col

        def button(layout,text,fn,icon=None,style='link',stretch=0):
            b=W.QPushButton(text)
            b.setObjectName(style)
            if icon:
                b.setIcon(glyph(icon))
                b.setIconSize(C.QSize(18,18))
            b.clicked.connect(fn)
            layout.addWidget(b,stretch)
            return b

        def label(layout,text,style='note',stretch=0):
            l=W.QLabel(text)
            l.setObjectName(style)
            l.setTextFormat(C.Qt.PlainText)
            l.setWordWrap(style=='note')
            layout.addWidget(l,stretch)
            return l

        def instruction(number,text):
            step=row(right)
            n=label(step,str(number),'step')
            n.setFixedSize(24,24)
            n.setAlignment(C.Qt.AlignCenter)
            step.setAlignment(n,C.Qt.AlignTop)
            return label(step,text,stretch=1)

        top=row()
        mark=label(top,'W','brand')
        mark.setFixedSize(43,43)
        mark.setAlignment(C.Qt.AlignCenter)
        label(top,'WarpU Studio','title')
        top.addStretch()
        self.movie=button(top,'Открыть MOV / MP4',self.movie_file,'M3 5H16V19H3Z M16 10L21 7V17L16 14Z')
        self.decoder=button(top,'Декодер CSV',self.decoder_file,'M3 3V21H21 M8 16V10 M13 16V5 M18 16V8')
        self.decoder.setToolTip('Один CSV для просмотра или три и более для сравнения')
        self.results=button(top,'Результаты',self.folder,'M2 5H9L12 8H22V19H2Z')
        button(top,'Инструкция',self.guide,'M12 21A9 9 0 1 1 12 3A9 9 0 1 1 12 21 M9 9A3 3 0 1 1 12 12V13 M12 16V16.2')
        body=row()
        body.setSpacing(18)
        root.setStretch(1,1)
        left=card(body,5)
        right=card(body,3)
        head=row(left)
        label(head,'Камера','section')
        head.addStretch()
        self.refresh=button(head,'Найти камеры',self.scan,'M20 5V11H14 M20 11A8 8 0 1 0 19 16')
        self.target=button(head,'Показать мишень',lambda:self.launch({'mode':'target'}),'M3 8V3H8 M16 3H21V8 M21 16V21H16 M8 21H3V16 M8 12H16 M12 8V16')
        self.target.setToolTip('Чтобы закрыть мишень, нажмите Esc')
        pick=row(left)
        address=row(left)
        panes=row(left)
        left.setStretch(3,1)
        feedback=row(left)
        self.pickers=[]
        self.views=[]
        self.notes=[]
        self.urls=[]
        for i in range(2):
            picker=Picker()
            picker.setAccessibleName('Основная камера' if not i else 'Дополнительная камера')
            picker.setMinimumContentsLength(8)
            picker.setSizeAdjustPolicy(W.QComboBox.AdjustToMinimumContentsLengthWithIcon)
            pick.addWidget(picker,1)
            self.pickers.append(picker)
            url=W.QLineEdit()
            url.setPlaceholderText('http://192.168.1.30:8080/video')
            address.addWidget(url,1)
            self.urls.append(url)
            picker.currentIndexChanged.connect(self.camera_layout)
            view=View()
            panes.addWidget(view,1)
            self.views.append(view)
            note=label(feedback,'',stretch=1)
            note.setMinimumHeight(44)
            self.notes.append(note)
        self.preview=button(pick,'Предпросмотр',self.toggle,style='preview')
        label(right,'Сценарий','section')
        self.mode=Picker()
        self.mode.setObjectName('mode')
        for key,(title,_) in MODES.items():
            self.mode.addItem(title,key)
        right.addWidget(self.mode)
        self.hint=label(right,'')
        right.addSpacing(2)
        label(right,'Подключение Wii U','section')
        self.steps=instruction(1,'')
        instruction(2,'Введите адрес консоли и временный код Live. Код не сохраняется.')
        self.ip=W.QLineEdit()
        self.ip.setPlaceholderText('IPv4 консоли')
        self.ip.setAccessibleName('IPv4 консоли')
        right.addWidget(self.ip)
        self.key=W.QLineEdit()
        self.key.setPlaceholderText('Код Live')
        self.key.setEchoMode(W.QLineEdit.Password)
        self.key.setAccessibleName('Код Live')
        self.key.setMaxLength(48)
        right.addWidget(self.key)
        self.hide_code=instruction(3,'')
        right.addStretch()
        buttons=row(right)
        self.demo=button(buttons,'Репетиция',lambda:self.launch(dict(mode='demo')),style='demo',stretch=2)
        self.demo.setToolTip('Пример отчёта без консоли, камеры и кода Live')
        self.start=button(buttons,'Запустить',self.trial,style='go',stretch=3)
        self.status=label(root,'')
        self.status.setMinimumHeight(24)
        self.mode.currentIndexChanged.connect(self.help_mode)
        self.tick=C.QTimer(self)
        self.tick.timeout.connect(self.update_views)
        self.tick.start(120)
        self.scan()
        self.help_mode()

    def camera_layout(self):
        dual=self.mode.currentData()=='optimize'
        self.pickers[1].setVisible(dual)
        show=dual and self.pickers[1].currentData() is not None
        self.views[1].setVisible(show)
        self.notes[1].setVisible(show)
        for i,p in enumerate(self.pickers):
            self.urls[i].setVisible((not i or dual) and p.currentData()=='url')

    def help_mode(self):
        mode=self.mode.currentData()
        if mode!='optimize':
            self.pickers[1].setCurrentIndex(0)
            self.urls[1].clear()
        self.camera_layout()
        self.hint.setText(MODES[mode][1])
        confirm='ZL' if mode=='tap' else 'A'
        self.steps.setText(f'Выберите Desktop, затем на главном экране ↓ → ZR → Full WarpU test. Нажмите X, сверьте адрес ПК и нажмите {confirm}.')
        film='' if mode in ('field','optimize') else ' Запустите отдельную запись на телефоне.'
        self.hide_code.setText('Скройте код на GamePad, дважды нажав B.'+film)
        if not self.threads:
            self.notes[0].setText('Поставьте монитор слева от GamePad. Оба экрана должны быть видны целиком.'
                                  if mode in ('run','cadence') else
                                  'Снимайте GamePad крупно. В кадре должны быть видны все четыре угла экрана.')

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
        self.status.setText('Проверьте кадр в предпросмотре. Для репетиции камера и Wii U не нужны.' if dev else
                            'Камеры не найдены. Подключите устройство, выберите MJPEG или запустите репетицию без оборудования.')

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
        for w in [self.mode,self.ip,self.key,self.movie,self.demo,self.decoder,self.start,self.target,self.preview,self.refresh,*self.pickers,*self.urls]:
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
        for widget in [self.mode,self.refresh,*self.pickers,*self.urls]:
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
            v.clear()
            self.notes[i].clear()
        self.help_mode()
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
        paths,_=W.QFileDialog.getOpenFileNames(self,'Декодер · один CSV или от трёх для сравнения','','CSV (*.csv *.CSV)')
        if not paths:
            return
        if len(paths)==2:
            self.status.setText('Для сравнения выберите три или больше разных CSV. Для просмотра выберите один.')
            return
        from decoder_report import save,save_comparison
        try:
            prefix=self.directory()/datetime.now().strftime('Decoder-%Y%m%d-%H%M%S-%f')
            page=save(paths[0],prefix) if len(paths)==1 else save_comparison(paths,prefix)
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
        except Exception:
            self.status.setText('Проверьте локальный IPv4 консоли и временный код Live.')
            return
        req=dict(mode=mode,ip=ip,key=key.hex())
        if mode in ('field','optimize'):
            try:
                a,b=self.selection()
            except ValueError:
                self.status.setText('Выберите камеру. Проверьте адрес MJPEG или отключите дубликат устройства.')
                return
            req['primary']=a
            if mode=='optimize':
                req['secondary']=b
        elif mode in ('spatial','cadence'):
            req.update(primary=None,secondary=None)
        self.launch(req)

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
        self.status.setText('Готовлю демонстрационный отчёт без оборудования…' if mode=='demo' else
                            'Анализирую запись…' if mode=='movie' else
                            'Выполняется… Для выхода из полноэкранного теста нажмите Esc.')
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
            for w in [self.mode,self.refresh,*self.pickers,*self.urls]:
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
