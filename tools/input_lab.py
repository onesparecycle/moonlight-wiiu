#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""One controlled Desktop trial. Responses are driven exclusively by SDL X."""
import argparse
from concurrent.futures import ThreadPoolExecutor
import json
from pathlib import Path
import socket
import time

import pygame as pg
from pygame._sdl2 import controller
from lab_target import target
from warpu_qa import Client, Driver, Failure, PORT, private_ip, read_key


def pump():
    for event in pg.event.get():
        if event.type==pg.QUIT or (event.type==pg.KEYDOWN and event.key==pg.K_ESCAPE):
            raise KeyboardInterrupt
    if not pg.key.get_focused():
        raise Failure('Test lost focus. Check the console.')


def wait_pad():
    end = time.monotonic()+6
    while time.monotonic()<end:
        pump()
        if controller.get_count()==1 and controller.is_controller(0):
            return controller.Controller(0)
        pg.time.wait(20)
    raise Failure('Need exactly one SDL gamepad. Disconnect other pads and check Sunshine virtual controller.')


def sweep(driver,screen,pad):
    rows = []
    def button():
        pump()
        if not pad.attached() or controller.get_count()!=1:
            raise Failure('Controller changed during measurement.')
        return pad.get_button(pg.CONTROLLER_BUTTON_X)
    with ThreadPoolExecutor(max_workers=1) as pool:
        for i in range(1,13):
            until = time.perf_counter()+.75+.023*(i%4)
            while time.perf_counter()<until:
                if button():
                    raise Failure('Unexpected X input. Leave the pad idle.')
                pg.time.wait(2)
            start = time.perf_counter()
            # Do not let a network acknowledgement delay the SDL response.
            ack = pool.submit(driver.ask,'tap')
            while not button():
                if ack.done():
                    ack.result()
                if time.perf_counter()-start>1.5:
                    raise Failure('No SDL X press. Check virtual pad, pairing and ZL permission.')
                pg.time.wait(1)
            received = time.perf_counter()
            screen(i)
            shown = time.perf_counter()
            while button():
                if time.perf_counter()-received>.45:
                    raise Failure('Missing X release. Stop the test on the GamePad.')
                pg.time.wait(1)
            snap = ack.result()
            if snap.get('owned')!=1 or snap.get('run')!=driver.run or snap['screen']!='stream':
                raise Failure('Trial changed.')
            rows.append(dict(event=i,api_to_sdl_ms=round((received-start)*1000,3),
                             sdl_to_flip_return_ms=round((shown-received)*1000,3)))
    return rows


def manual(screen,pad):
    rows = []
    end = time.monotonic()+65
    last = False
    while len(rows)<12:
        pump()
        if not pad.attached() or controller.get_count()!=1 or time.monotonic()>end:
            raise Failure('Need 12 physical X presses in 65 seconds on one controller.')
        down = pad.get_button(pg.CONTROLLER_BUTTON_X)
        if down and not last:
            received = time.perf_counter()
            screen(len(rows)+1)
            rows.append(dict(event=len(rows)+1,sdl_to_flip_return_ms=round((time.perf_counter()-received)*1000,3)))
        last=down
        pg.time.wait(1)
    return rows


def run(driver,physical=False):
    pg.display.init()
    controller.init()
    try:
        display = pg.display.set_mode((0,0),pg.FULLSCREEN)
        pg.mouse.set_visible(False)
        frames = [pg.transform.scale(pg.image.frombytes(target(event=64+i)[:,:,::-1].tobytes(),
                  (1280,720),'RGB'),display.get_size()) for i in range(13)]
        pg.font.init()
        font=pg.font.Font(None,max(18,display.get_height()//24))
        for i,frame in enumerate(frames):
            label=('Press X once per second' if physical else 'Automatic X test') if i<12 else 'Done'
            text=font.render(f'{label}   {i} / 12',True,'white','black')
            frame.blit(text,text.get_rect(center=(frame.get_width()//2,frame.get_height()*11//12)))
        def show(i):
            display.blit(frames[i],(0,0))
            pg.display.flip()
        display.fill('black')
        pg.display.flip()
        if driver.ready()['ms']>460000:
            raise Failure('Start a fresh session.')
        driver.profile='response'
        driver.ask('response')
        driver.ask('start')
        driver.wait(30,lambda s:s['screen']=='stream' and s.get('owned')==1 and
                    s.get('run')==driver.run and s.get('kbps')==3500 and
                    s.get('target_fps')==60 and s.get('fps',0)>0,'No active test.')
        driver.ask('physical' if physical else 'padlab')
        pad = wait_pad()
        show(0)
        rows = manual(show,pad) if physical else sweep(driver,show,pad)
        pg.time.wait(900)
        driver.ask('normal')
        driver.stop()
        return rows
    finally:
        try:
            driver.cleanup()
        finally:
            pg.quit()


if __name__=='__main__':
    parser = argparse.ArgumentParser()
    parser.add_argument('ip',type=private_ip)
    parser.add_argument('--log',default='WarpU-input.json',type=Path)
    parser.add_argument('--physical',action='store_true')
    opt = parser.parse_args()
    key = read_key(None)
    with socket.socket(socket.AF_INET,socket.SOCK_DGRAM) as sock:
        sock.connect((opt.ip,PORT))
        rows = run(Driver(Client(sock,key),lambda r:None),opt.physical)
        opt.log.write_text(json.dumps(rows,indent=2))
        print('12 presses recorded.',opt.log)
