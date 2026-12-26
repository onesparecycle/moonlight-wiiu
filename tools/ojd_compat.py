#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Review or opt in to an experimental, revision-specific OJD wire update."""
import argparse
from pathlib import Path
import subprocess

FORK='99df5220ad9defc92b0243d2e879304379a80fd8'
OLD='openjoystickdriver/v1alpha2'
NEW='openjoystickdriver/v1alpha7'


def prepare(root,apply=False):
    root=root.resolve(strict=True)
    head=subprocess.check_output(['git','-C',root,'rev-parse','HEAD'],text=True).strip()
    if head!=FORK:
        raise ValueError('Expected sunshine-macos-gamepads revision '+FORK)
    patch=Path(__file__).with_name('ojd-0.9.3.patch').resolve()
    for name in ('include/nexus/ojd/protocol.hpp','include/nexus/ojd/reply.hpp',
                 'tests/ojd_client_test.cpp','src/reply.cpp','src/feed_client.cpp'):
        relative='third-party/nexus-ojd/'+name
        p=root/relative
        if p.resolve()!=p or subprocess.check_output(['git','-C',root,'show','HEAD:'+relative])!=p.read_bytes():
            raise ValueError('Use an unmodified source tree')
    cmd=['git','-C',root,'apply']
    subprocess.run(cmd+['--check',patch],check=True)
    if apply:
        subprocess.run(cmd+[patch],check=True)
    print('Applied' if apply else 'Ready to apply',OLD,'->',NEW,'for OJD 0.9.3. Rebuild and test on macOS.')


if __name__=='__main__':
    parser=argparse.ArgumentParser()
    parser.add_argument('checkout',type=Path)
    parser.add_argument('--apply',action='store_true')
    options=parser.parse_args()
    prepare(options.checkout,options.apply)
