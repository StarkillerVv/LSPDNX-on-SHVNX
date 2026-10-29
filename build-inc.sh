#!/usr/bin/env bash
# PHASE 3 PROTOTYPE - incremental build for lspdnx.nro (SCRATCH ONLY).
# Identical recipe to build.sh (audits, FLAGS, UNITS order, link args,
# --build-id=sha1 omission, ModuleId stamp, post-build validation are
# preserved verbatim). The ONLY change: per-TU objects are cached in
# build-inc/obj with compiler-generated .d dependency files; a TU is
# recompiled only when stale, and the link runs only when an input
# changed. "build-inc.sh clean" wipes build-inc/ = the clean path.
# Fix-run 2026-10-26 (StarkillerVv review): .needs-stamp lifecycle
# (Finding A) - created before conversion in build-inc.py, removed
# here only after stamp/validate succeeds.
# Fix-run 2: dual-hash provenance (Finding E) - build-inc.py records
# {elf, produced-NRO} hashes in .nro-state at conversion and
# verifies both before this block may run; the block below SEALS
# the record (stage=stamped, stamped-NRO hash) only after the full
# stamp/validate succeeds, and the marker is removed only after
# that. A validation failure aborts before both, so the next run
# re-verifies and re-stamps - it can never silently accept.
set -euo pipefail

DKP="${DEVKITPRO:-$HOME/workspace/tools/dkp-20240827/root/opt/devkitpro}"
SHVNX="${SHVNX:-$HOME/workspace/ScriptHookV-NX}"
ROOT="$(cd "$(dirname "$0")" && pwd)"
OUT="$ROOT/build-inc"
# CXX / ELF2NRO may be overridden from the environment (gate harnesses
# point them at logging shims / copied tools); defaults are build.sh's.
CXX="${CXX:-$DKP/devkitA64/bin/aarch64-none-elf-g++}"
ELF2NRO="${ELF2NRO:-$DKP/tools/bin/elf2nro}"
export DKP SHVNX ROOT OUT CXX ELF2NRO

if [[ "${1:-}" == "clean" ]]; then rm -rf "$OUT"; fi
mkdir -p "$OUT/obj"

python3 - "$ROOT/src/dls_mem.cpp" \
  "$SHVNX/targets/6e3e9b3af5746e74b615bd981080c9271bc226620/bindings.hpp" \
  "$HOME/workspace/game_nx/elf_main.elf" <<'EOF'
import re, struct, sys
def parse_table(path):
    t = open(path).read(); out = {}
    for m in re.finditer(r'\{(0x[0-9a-f]+),\s*\{([^}]*)\}\}', t):
        bs = [int(x, 16) for x in re.findall(r'0x([0-9a-f]+)', m.group(2))]
        if len(bs) == 16: out[int(m.group(1), 16)] = bs
    return out
src, prof = parse_table(sys.argv[1]), parse_table(sys.argv[2])
want = [o for o in src if o in prof]
assert len(want) == 5, f'audit: expected 5 shared fingerprints, got {len(want)}'
f = open(sys.argv[3], 'rb'); e = f.read(64)
assert e[:4] == b'\x7fELF'
phoff = struct.unpack('<Q', e[32:40])[0]; ps = struct.unpack('<H', e[54:56])[0]
pn = struct.unpack('<H', e[56:58])[0]; segs = []
for i in range(pn):
    f.seek(phoff + i * ps)
    t, fl, off, va, pa, fsz, msz, al = struct.unpack('<IIQQQQQQ', f.read(56))
    if t == 1: segs.append((va, off, fsz))
def elf_bytes(rva, n):
    va = 0x7100000000 + rva
    for v, o, s in segs:
        if v <= va < v + s:
            f.seek(o + (va - v)); return list(f.read(n))
    raise AssertionError(f'audit: offset {rva:#x} not in any LOAD segment')
for o in sorted(want):
    assert src[o] == prof[o], f'audit: fp at {o:#x} differs src vs profile'
    assert src[o] == elf_bytes(o, 16), f'audit: fp at {o:#x} differs src vs game binary'
print('fingerprint audit: 5/5 sites equal in source, profile and game binary')
EOF

python3 - "$ROOT/src/dls_mem.cpp" "$ROOT/src/dls.cpp" <<'EOF'
import re, sys

scan = open(sys.argv[1]).read()
plug = open(sys.argv[2]).read()

# mask constants must be the ones the audit implements
for const in ('0x9E3779B1u', '0x85EBCA6Bu'):
    assert const in scan, f'sig audit: mask constant {const} not in src'

def sigmask(s, i):
    m = ((s * 20 + i + 1) * 0x9E3779B1) & 0xFFFFFFFF
    m ^= m >> 15
    m = (m * 0x85EBCA6B) & 0xFFFFFFFF
    m ^= m >> 13
    return m

# model -> setting id, from the provenance comment above kDlsFleet
# (the block between the carvariations line and "Every stock
# setting"; entries are `name id` pairs, two per comment line)
blk = plug.split('sirenSettings id:')[1].split('Every stock setting')[0]
cmap = {}
for name, sid in re.findall(r'([a-z][a-z0-9/]*)\s+(\d+)\b', blk):
    if '/' in name:
        for n in name.split('/'):
            cmap[n] = int(sid)
    else:
        cmap[name] = int(sid)
for pair in ('police 13', 'police2 1', 'police3 2', 'police4 1',
             'sheriff 13', 'sheriff2 1', 'pranger 1', 'fbi/fbi2 12',
             'ambulance 4', 'firetruk 7', 'policet 5', 'policeb 6',
             'policeold1 5', 'policeold2 8', 'riot 1'):
    name, sid = pair.split()
    if '/' in name:
        for n in name.split('/'):
            assert cmap.get(n) == int(sid), f'sig audit: comment map {n}'
    else:
        assert cmap.get(name) == int(sid), f'sig audit: comment map {name}'

# kDlsModelSettings (the backend's addressing table) == comment map
mtbl = re.search(r'kDlsModelSettings\[\] = \{(.*?)\n\};', plug, re.S).group(1)
mpairs = re.findall(r'\{\s*"(\w+)",\s*(\d+)\s*\}', mtbl)
assert len(mpairs) == 16, f'sig audit: kDlsModelSettings has {len(mpairs)} entries'
for name, sid in mpairs:
    assert cmap.get(name) == int(sid), \
        f'sig audit: kDlsModelSettings {name}={sid} != comment map {cmap.get(name)}'

# kDlsFleet per-model color tables -> per-setting tables
fleet = {}
blocks = re.findall(r'\{\s*"(\w+)",\s*\{([^}]*)\}', plug)
assert len(blocks) == 16, f'sig audit: expected 16 fleet models, got {len(blocks)}'
for name, body in blocks:
    words = [int(x, 16) for x in re.findall(r'0x([0-9A-Fa-f]+)u', body)]
    assert len(words) == 20, f'sig audit: {name} has {len(words)} colors'
    sid = cmap[name]
    if sid in fleet:
        assert fleet[sid] == words, f'sig audit: setting {sid} differs between models'
    fleet[sid] = words
assert sorted(fleet) == [1, 2, 4, 5, 6, 7, 8, 12, 13], \
    f'sig audit: fleet setting ids {sorted(fleet)}'

# the masked table in the same file: id order + masked rows
ids = [int(x) for x in re.search(
    r'kSigIds\[kSigSettings\] = \{([^}]*)\}', scan).group(1).split(',')]
assert ids == sorted(fleet), f'sig audit: kSigIds {ids} != fleet ids'
tbl = re.search(r'kSigMasked\[kSigSettings\]\[kSigLights\] = \{(.*?)\n\};',
                scan, re.S).group(1)
rows = re.findall(r'\{\s*// setting (\d+)\n(.*?)\},', tbl, re.S)
assert len(rows) == 9, f'sig audit: expected 9 masked rows, got {len(rows)}'
for s, (sid_s, body) in enumerate(rows):
    sid = int(sid_s)
    assert sid == ids[s], f'sig audit: row {s} labeled setting {sid}, ids say {ids[s]}'
    words = [int(x, 16) for x in re.findall(r'0x([0-9a-f]+)u', body)]
    assert len(words) == 20, f'sig audit: masked row setting {sid} has {len(words)} words'
    plain = [w ^ sigmask(s, i) for i, w in enumerate(words)]
    assert plain == fleet[sid], f'sig audit: setting {sid} unmasked != kDlsFleet'
print('signature audit: 9 settings x 20 colors unmask exactly to kDlsFleet; '
      'model->setting map consistent (comment + kDlsModelSettings)')
EOF

python3 "$ROOT/build-inc.py"

# Finding A fix: .needs-stamp is created by build-inc.py BEFORE the
# link/conversion that can produce a new NRO. Here it is removed ONLY
# after the complete stamp/validate block below succeeds - if the
# Python fails, set -e aborts before the rm, the marker survives, and
# the next run must stamp/validate again instead of silently
# accepting an unvalidated artifact.
if [[ -f "$OUT/.needs-stamp" ]]; then
python3 - "$OUT/lspdnx.nro" "$OUT/plugin.elf" <<'EOF'
import hashlib, json, os, struct, sys
path = sys.argv[1]
data = bytearray(open(path, 'rb').read())
# Stamp the NRO ModuleId (header offset 0x40, 20 bytes) with the SHA1 of
# the file. elf2nro leaves it all-zero, and nn::ro keys loaded modules by
# ModuleId: a zero ID makes every plugin after the first fail with
# ResultNroAlreadyLoaded (root-caused on hardware 2026-10-17).
module_id = hashlib.sha1(bytes(data)).digest()
assert any(module_id), 'module id would be all-zero'
data[0x40:0x40 + 20] = module_id
open(path, 'wb').write(bytes(data))

data = open(path, 'rb').read()
assert data[0x10:0x14] == b'NRO0', 'bad magic'
size = struct.unpack_from('<I', data, 0x18)[0]
assert size == len(data) and size % 4096 == 0, f'size field {size} != file {len(data)}'
assert data[0x40:0x40 + 20] == module_id and any(data[0x40:0x40 + 20]), \
    'module id stamp missing'
mod = struct.unpack_from('<I', data, 4)[0]
dyn = mod + struct.unpack_from('<i', data, mod + 4)[0]
while True:
    tag, val = struct.unpack_from('<QQ', data, dyn); dyn += 16
    if not tag: break
    assert not (tag in (12, 13, 25, 26, 32) and val), f'ctor/dtor tag {tag}'
nro_hash = hashlib.sha256(data).hexdigest()
print(json.dumps({'nro': path, 'bytes': size,
                  'sha256': nro_hash,
                  'module_id': module_id.hex(),
                  'post_checks': 'PASS'}))
# Finding E sealing: stamp+validate have succeeded - record the
# sealed provenance (current ELF hash + stamped NRO hash) so later
# runs can verify both bindings before trusting the artifact. The
# marker is removed by the shell only after this block exits 0.
elf_hash = hashlib.sha256(open(sys.argv[2], 'rb').read()).hexdigest()
state = {'stage': 'stamped', 'elf_sha256': elf_hash,
         'nro_sha256': nro_hash}
tmp = os.path.join(os.path.dirname(path), '.nro-state.tmp')
with open(tmp, 'w') as fh:
    fh.write(json.dumps(state) + '\n')
os.replace(tmp, os.path.join(os.path.dirname(path), '.nro-state'))
print(json.dumps({'provenance_sealed': True, 'elf_sha256': elf_hash}))
EOF
  rm -f "$OUT/.needs-stamp"
fi
