# SPDX-License-Identifier: GPL-3.0-only
"""Install an explicitly pinned release or verify and unpack it offline."""
import argparse
import hashlib
from io import BytesIO
import json
from pathlib import Path
import platform
import re
from tempfile import NamedTemporaryFile
from zipfile import ZipFile

ROOT = Path(__file__).resolve().parents[1]
VENDOR = ROOT/'vendor'
LOCK = VENDOR/'dot_keyboard.lock'
FILES = ('CMakeLists.txt','include/dot_keyboard.h','include/dot_packs.h',
         'include/dot_pack_store.h','pack_store.c',
         'source/examples/settings/typing.h','source/examples/settings/typing.c','lib/esp32p4/libdot_keyboard.a',
         'lib/linux-x86_64/libdot_keyboard.a','LICENSE','NOTICE.md','manifest.json')


def sha(data):
    return hashlib.sha256(data).hexdigest()


def write(path,data):
    if path.is_file() and path.read_bytes()==data:
        return
    path.parent.mkdir(parents=True,exist_ok=True)
    with NamedTemporaryFile(dir=path.parent,delete=False) as tmp:
        tmp.write(data)
    Path(tmp.name).chmod(0o644)
    Path(tmp.name).replace(path)


def prepare(args):
    if args.pin:
        if not args.sha256:
            raise SystemExit('Pass --sha256 with the reviewed digest')
        archive,expected=args.pin,args.sha256
    else:
        expected,name=LOCK.read_text().split()
        archive=VENDOR/name
    if not re.fullmatch(r'dot_keyboard-\d+\.\d+\.\d+\.zip',archive.name):
        raise SystemExit('Expected dot_keyboard-X.Y.Z.zip')
    data=archive.read_bytes()
    if sha(data)!=expected:
        raise SystemExit('Dot Keyboard release checksum mismatch')
    with ZipFile(BytesIO(data)) as z:
        names=FILES
        if args.simulator:
            names+=('source/dictionaries/en.dkw','source/dictionaries/es.dkw',
                    'source/dictionaries/en.meta','source/dictionaries/es.meta',
                    'source/examples/settings/sim_store.c','source/tests/mock/kode.h',
                    'source/tests/mock/psa/crypto.h')
        files={name:z.read('dot_keyboard/'+name) for name in names}
    info=json.loads(files['manifest.json'])
    if archive.name!='dot_keyboard-'+info['version']+'.zip' or info['abi']!='ilp32f':
        raise SystemExit('Unexpected Dot Keyboard version or ABI')
    for name,content in files.items():
        if name!='manifest.json' and sha(content)!=info['sha256'][name]:
            raise SystemExit('Invalid Dot Keyboard file '+name)
    if args.simulator:
        if (platform.system(),platform.machine())!=('Linux','x86_64'):
            raise SystemExit('The packaged simulator requires Linux x86-64')
        header=ROOT/'managed_components/kodediy__kui/multitap/include/kui_multitap.h'
        if sha(header.read_bytes())!=info['kui_header']:
            raise SystemExit('The pinned keyboard requires a matching KUI header')
    if args.pin:
        write(VENDOR/archive.name,data)
        write(LOCK,f'{expected}  {archive.name}\n'.encode())
    dest=args.output/'dot_keyboard'
    for name,content in files.items():
        write(dest/name,content)


if __name__=='__main__':
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--pin',type=Path)
    parser.add_argument('--sha256')
    parser.add_argument('--simulator',action='store_true')
    parser.add_argument('--output',type=Path,default=ROOT/'build/keyboard')
    prepare(parser.parse_args())
