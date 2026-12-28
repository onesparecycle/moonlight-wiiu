# SPDX-License-Identifier: GPL-3.0-or-later
"""Headless field workflows with synthetic devices and local-only fake results."""
import json
import os
from pathlib import Path
import sys
import tempfile
import time
import unittest
from unittest.mock import Mock, patch

os.environ['QT_QPA_PLATFORM']='offscreen'
sys.path.insert(0,str(Path(__file__).resolve().parents[2]/'tools'))
import studio
import decoder_report


class StudioField(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.app=studio.W.QApplication.instance() or studio.W.QApplication([])

    def setUp(self):
        self.tmp=tempfile.TemporaryDirectory()
        self.addCleanup(self.tmp.cleanup)
        self.s=studio.Studio([('USB',0),('Second',1)])
        self.s.directory=lambda:Path(self.tmp.name)
        self.s.show()
        self.addCleanup(self.s.close)
        self.app.processEvents()

    def mode(self,key):
        self.s.mode.setCurrentIndex(self.s.mode.findData(key))
        self.app.processEvents()

    def test_single_default_and_controls(self):
        s=self.s
        self.assertEqual(s.mode.currentData(),'field')
        self.assertEqual(s.selection(),[0,None])
        self.assertGreater(s.views[0].width(),500)
        self.assertGreater(s.views[0].height(),250)
        self.assertFalse(s.views[1].isVisible())
        self.assertFalse(s.pickers[1].isVisible())
        self.assertEqual(s.key.echoMode(),studio.W.QLineEdit.Password)
        self.assertIn('Full WarpU test',s.steps.text())
        self.assertIn('дважды',s.hide_code.text())
        self.assertIn('пять',s.hint.text())
        self.assertIn('A',s.steps.text())
        self.assertEqual(s.grab().size(),studio.C.QSize(1100,720))
        if os.environ.get('WARPU_STUDIO_PREVIEW'):
            self.assertTrue(s.grab().save(os.environ['WARPU_STUDIO_PREVIEW']))
        s.resize(1000,680)
        for key in studio.MODES:
            self.mode(key)
            self.assertTrue(s.start.isVisible())
            self.assertEqual(s.pickers[1].isVisible(),key=='optimize')
            self.assertFalse(s.views[1].isVisible())
            self.assertFalse(s.urls[1].isVisible())
            self.assertIn('ZL' if key=='tap' else 'A',s.steps.text())
            self.assertEqual(s.size(),studio.C.QSize(1000,680))
            self.assertTrue(s.rect().contains(s.start.mapTo(s,s.start.rect().bottomRight())))

    def test_demo_without_source_or_auth(self):
        s=self.s
        s.devices=[]
        s.scan()
        s.launch=Mock()
        s.start.click()
        s.launch.assert_not_called()
        s.demo.click()
        s.launch.assert_called_once_with({'mode':'demo'})

    def test_demo_worker_roundtrip(self):
        s=self.s
        s.key.setText('ea'*16)
        with patch.object(studio.G,'QDesktopServices') as browser:
            s.demo.click()
            self.assertFalse(s.key.text())
            end=time.monotonic()+60
            while s.job and time.monotonic()<end:
                self.app.processEvents()
                time.sleep(.02)
            self.assertIsNone(s.job)
            self.assertTrue(s.output.with_suffix('.html').is_file(),s.status.text())
            result=s.output.with_suffix('.json').read_text(encoding='utf8')
            self.assertTrue(json.loads(result)['simulated'])
            self.assertNotIn('ea'*16,result)
            browser.openUrl.assert_called_once()

    def test_single_camera_and_optional_confirmation(self):
        s=self.s
        s.launch=Mock()
        s.ip.setText('192.168.10.3')
        s.key.setText('aa'*16)
        s.start.click()
        req=dict(ip=s.ip.text(),key=s.key.text(),primary=0)
        s.launch.assert_called_once_with(dict(mode='field',**req))
        self.mode('optimize')
        s.start.click()
        s.launch.assert_called_with(dict(mode='optimize',secondary=None,**req))
        s.pickers[1].setCurrentIndex(2)
        self.app.processEvents()
        self.assertTrue(s.views[1].isVisible())
        self.assertLess(abs(s.views[0].width()-s.views[1].width()),2)
        s.start.click()
        s.launch.assert_called_with(dict(mode='optimize',secondary=1,**req))
        s.pickers[1].setCurrentIndex(s.pickers[1].findData('url'))
        s.urls[1].setText('http://127.0.0.1:8080/video')
        self.assertTrue(s.urls[1].isVisible())
        self.mode('field')
        self.assertEqual(s.selection(),[0,None])
        self.assertFalse(s.urls[1].isVisible())
        self.assertFalse(s.urls[1].text())
        s.start.click()
        s.launch.assert_called_with(dict(mode='field',**req))

    def test_reject_bad_inputs_and_duplicate_device(self):
        s=self.s
        s.launch=Mock()
        s.ip.setText('8.8.8.8')
        s.key.setText('aa'*16)
        s.start.click()
        s.ip.setText('192.168.0.2')
        s.pickers[0].setCurrentIndex(0)
        s.start.click()
        self.mode('optimize')
        for p in s.pickers:
            p.setCurrentIndex(1)
        s.start.click()
        s.launch.assert_not_called()

    def test_rotating_key_and_partial_report(self):
        s=self.s
        s.ip.setText('192.168.10.5')
        s.key.setText('bc'*16)
        with patch.object(studio.C,'QProcess') as proc, patch.object(studio.G,'QDesktopServices') as browser:
            child=proc.return_value
            s.start.click()
            self.assertFalse(s.key.text())
            self.assertFalse(s.demo.isEnabled())
            self.assertNotIn('bc'*16,str(child.start.call_args))
            self.assertIn('bc'*16,child.write.call_args.args[0].decode())
            page=s.output.with_suffix('.html')
            page.write_text('partial')
            child.readAllStandardOutput.return_value=b'RESULT PARTIAL\n'
            s.finish(0)
            browser.openUrl.assert_called_once_with(studio.C.QUrl.fromLocalFile(str(page)))
            self.assertIn('частичный',s.status.text())
            self.assertTrue(s.demo.isEnabled())

    def test_csv_dialog(self):
        s=self.s
        with (patch.object(studio.W,'QFileDialog') as dialog,
              patch.object(studio.G,'QDesktopServices') as browser,
              patch.object(decoder_report,'save',return_value='one.html') as single,
              patch.object(decoder_report,'save_comparison',return_value='three.html') as many):
            files=['a.csv','b.csv','c.csv']
            for count in (0,2,1,3):
                dialog.getOpenFileNames.return_value=(files[:count],'')
                s.decoder.click()
                if count==2:
                    self.assertIn('три',s.status.text())
                    single.assert_not_called()
                    many.assert_not_called()
            self.assertEqual(single.call_args.args[0],files[0])
            self.assertEqual(many.call_args.args[0],files)
            self.assertEqual(browser.openUrl.call_count,2)


if __name__=='__main__':
    unittest.main()
