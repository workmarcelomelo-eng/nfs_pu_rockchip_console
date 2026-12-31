#!/bin/bash
# out/nfs5-rg52mini.zip (ROCKNIX and dArkOS): what goes into the console's ports folder. Runs in WSL/Linux, needs aarch64-linux-gnu-gcc/g++ and arm64 libsdl2-dev, libgles-dev.
#   package/pack.sh                    packs the build that is there
#   package/pack.sh path/Porsche.exe   everything from the game's EXE (v3.5, English); PY = a python with requirements.txt
#   out/pt-BR (python tools/ptbr.py <game folder> out/pt-BR) goes in as nfs5/idioma: the menus in Portuguese
#   SERVER=host:port                           the online server a new installation starts with
# The zip has code made from the game's EXE: for its owner only, never published. No game data, no saves, no nfs5.cfg in it.
set -e; cd "$(dirname "$0")/.."
if [ -n "$1" ]; then linux/gen.sh "$1"; linux/build_gen.sh; linux/build.sh; fi
for f in out/arm64/nfs5.aarch64 out/PORSCHE.EXE; do [ -s "$f" ] || { echo "no $f: give the game's Porsche.exe"; exit 1; }; done
SERVER="$SERVER" python3 - <<'PY'
import os, re, zipfile, hashlib
out = 'out/nfs5-rg52mini.zip'; files = [('NFS PU.sh', 'package/NFS PU.sh', 0o755), ('nfs5/nfs5.aarch64', 'out/arm64/nfs5.aarch64', 0o755), ('nfs5/PORSCHE.EXE', 'out/PORSCHE.EXE', 0o644),
    ('nfs5/LEIA-ME.txt', 'package/LEIA-ME.txt', 0o644), ('nfs5/nfs5.cfg.exemplo', 'package/nfs5.cfg.exemplo', 0o644), ('nfs5/licencas/nfs5-web.txt', 'LICENSE', 0o644)]
files += [('nfs5/licencas/' + f, 'licenses/' + f, 0o644) for f in sorted(os.listdir('licenses')) if f.endswith('.txt')]
files += [('nfs5/idioma/' + os.path.relpath(os.path.join(d, f), 'out/pt-BR').replace(os.sep, '/'), os.path.join(d, f), 0o644) for d, _, fs in sorted(os.walk('out/pt-BR')) for f in sorted(fs)]
if not os.path.isdir('out/pt-BR'): print('no out/pt-BR (tools/ptbr.py): the package is in English')
server = os.environ.get('SERVER', '')
if server and not re.fullmatch(r'[A-Za-z0-9.-]+(:[0-9]{1,5})?', server): raise SystemExit('SERVER: host or host:port')
with zipfile.ZipFile(out + '.tmp', 'w', zipfile.ZIP_DEFLATED) as z:
    for name, src, mode in files:
        data = open(src, 'rb').read()
        if name.endswith('.exemplo') and server: data = re.sub(rb'(?m)^#NFS5_SERVER=.*$', b'NFS5_SERVER=' + server.encode(), data)
        i = zipfile.ZipInfo(name, (2026, 1, 1, 0, 0, 0)); i.external_attr = (0o100000 | mode) << 16; i.create_system = 3; i.compress_type = zipfile.ZIP_DEFLATED
        z.writestr(i, data); print(f'{len(data):>10}  {name}')
os.replace(out + '.tmp', out); print(out, os.path.getsize(out), 'bytes, sha256', hashlib.sha256(open(out, 'rb').read()).hexdigest()[:16])
PY
