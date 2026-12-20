#!/usr/bin/env python3
"""Payload ADT adapter: generate odin ADT with upstream generic make-adt.py from DTB/profile."""
import argparse, subprocess
p=argparse.ArgumentParser()
p.add_argument('--output', required=True)
p.add_argument('--unique-chip-id')
a,_p=p.parse_known_args()
cmd=['python3','/tmp/unixnu-official/scripts/make-adt.py','--dtb','/tmp/odin.dtb','--os-profile','/tmp/unixnu-official/profiles/os/ipados-17.7.11-21H461/profile.toml','--board','/tmp/odin-board.toml','--output',a.output]
if a.unique_chip_id: cmd += ['--unique-chip-id',a.unique_chip_id]
subprocess.run(cmd,check=True)
