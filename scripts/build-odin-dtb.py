#!/usr/bin/env python3
"""Build the boot image's device tree where board.toml [bootimg] dtb points.

docs/porting/packaging.md names this as the job of a firmware preflight script. The build driver
runs preflight entries with the build tree as the working directory, so the output path is read
from [bootimg] dtb and resolved there; the sources come from the device repository and from the
SoC feed named by feeds.toml and pinned in it. dtc is not quiet by default, so every diagnostic
counts and the exit status is checked.
"""
import os
import subprocess
import sys
import tomllib
from pathlib import Path

# The device repository, not the script's own directory: the build driver copies scripts/ into the
# build tree and runs them there, so the board's facts/, dts/ and proprietary-files.txt come from here.
ROOT = Path(os.environ.get('UNIXNU_DEVICE') or Path(__file__).resolve().parents[1])
board = tomllib.loads((Path(os.environ.get('UNIXNU_DEVICE') or ROOT) / 'board.toml').read_text())
spec = board.get('device_tree', {})
target = board.get('bootimg', {}).get('dtb')


def fail(message):
    print(f'build-odin-dtb: {message}')
    raise SystemExit(2)


if not target:
    fail('board.toml has no [bootimg] dtb')
if not spec.get('source'):
    fail('board.toml has no [device_tree] source')


def resolve(value, soc_root):
    """Resolve the same prefixes the build driver does, with the SoC feed found below."""
    prefix, separator, relative = value.partition(':')
    if separator and prefix == 'device':
        return ROOT / relative
    if separator and prefix == 'soc':
        if soc_root is None:
            fail(f'{value} needs the {board["board"]["soc_source"]} feed')
        return soc_root / relative
    path = Path(value)
    return path if path.is_absolute() else ROOT / path


def feed_root():
    """The fetched SoC checkout at exactly the commit feeds.toml pins.

    "unixnu fetch" keeps one directory per resolved pin, so the pin identifies the tree; a sibling
    clone is accepted too, which is how the repositories are laid out for development.
    """
    entry = next((s for s in tomllib.loads((ROOT / 'feeds.toml').read_text())['source']
                  if s.get('name') == board['board']['soc_source']), None)
    if entry is None:
        return None
    pin = entry.get('commit')
    name = Path(entry['git']).name
    unixnu = ROOT / board.get('package', {}).get('unixnu', '../UniXNU')
    for path in [*sorted((unixnu / 'out/feeds').glob(f'{name}-*')), ROOT.parent / name]:
        head = subprocess.run(['git', '-C', str(path), 'rev-parse', 'HEAD'],
                              capture_output=True, text=True)
        if head.returncode == 0 and head.stdout.strip() == pin:
            return path
    return None


soc = feed_root()
source = resolve(spec['source'], soc)
if not source.is_file():
    fail(f'{source} is missing')

command = ['dtc', '-I', 'dts', '-O', 'dtb']
for directory in spec.get('include_dirs', []):
    include = resolve(directory, soc)
    if not include.is_dir():
        fail(f'include dir {include} is missing (the {board["board"]["soc_source"]} feed at {soc})')
    command += ['-i', str(include)]

output = Path.cwd() / target
output.parent.mkdir(parents=True, exist_ok=True)
result = subprocess.run([*command, '-o', str(output), str(source)], capture_output=True, text=True)
sys.stderr.write(result.stderr)
if result.returncode != 0:
    fail(f'dtc exited {result.returncode}')
noise = [line for line in result.stderr.splitlines() if ': warning:' in line or ': error:' in line]
if noise:
    fail('dtc reported ' + '; '.join(noise[:4]))
if output.read_bytes()[:4] != b'\xd0\x0d\xfe\xed':
    fail(f'{output} is not a Flattened Device Tree blob')
print(f'build-odin-dtb: {output} ({output.stat().st_size} bytes) from {source.name}, '
      f'{len(spec.get("include_dirs", []))} include dir(s), tree at {soc}')
