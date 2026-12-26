# SPDX-License-Identifier: GPL-3.0-or-later
"""Validate the actual fork's serialized lines against OJD 0.9.3, offline."""
import json
from pathlib import Path
import subprocess
import sys
import tempfile
from jsonschema import Draft202012Validator
from referencing import Registry, Resource

root,ojd=map(Path,sys.argv[1:])
bridge=root/'third-party/nexus-ojd'
schemas=ojd/'Resources/Schemas'
registry=Registry()
for name in ['endpoint','access-grants','cli-output','vocabulary']:
    doc=json.loads((schemas/(name+'.schema.json')).read_text())
    assert '/v1alpha7/' in doc['$id']
    registry=registry.with_resource(doc['$id'],Resource.from_contents(doc))
    if name=='endpoint':
        endpoint=doc
validator=Draft202012Validator(endpoint,registry=registry)
with tempfile.TemporaryDirectory() as d:
    binary=Path(d)/'lines'
    subprocess.run(['c++','-std=c++20','-I',bridge/'include',Path(__file__).with_name('lines.cpp'),
                    bridge/'src/protocol.cpp',bridge/'src/sha256.cpp','-o',binary],check=True)
    lines=list(map(json.loads,subprocess.check_output([binary],text=True).splitlines()))
assert len(lines)==8
for line in lines:
    validator.validate(line)
    assert not validator.is_valid(dict(line,apiVersion='openjoystickdriver/v1alpha2'))
assert lines[4]['buttons'][0]=='West' and 'buttons' not in lines[5]
print('OJD 0.9.3 accepts 8 serialized messages by schema and rejects 8 legacy variants')
