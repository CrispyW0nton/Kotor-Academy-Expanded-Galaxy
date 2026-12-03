"""Bounded adapter for MODSCAN01's scan(root, state_dir) -> dict interface."""
import importlib
from pathlib import Path
import sys
import time

from installer.common_v1 import read_json, write_json


def worker(root, state_dir, output):
    start = time.monotonic()
    try:
        scanner = importlib.import_module('installer.modscan_v1')
    except ModuleNotFoundError as e:
        if e.name != 'installer.modscan_v1':
            raise
        report = dict(status='NOTICE', findings=['Mod compatibility scanner is not installed; compatibility is unknown.'])
    else:
        report = scanner.scan(Path(root), Path(state_dir))
    if not isinstance(report, dict) or report.get('status') not in ('CLEAN', 'NOTICE', 'REPAIR_SUGGESTED', 'REPAIR_NEEDED'):
        raise ValueError('Invalid MODSCAN01 response')
    report['seconds'] = time.monotonic() - start
    write_json(output, report)


def scan(root, state_dir, session, host, progress, timeout=1.5):
    output = session / 'modscan.json'
    cmd = [sys.executable]
    if not getattr(sys, 'frozen', False):
        cmd += ['-B', '-m', 'installer.setup_v1']
    cmd += ['_modscan-worker', '--game', str(root), '--state', str(state_dir), '--output', str(output)]
    job = host.job()
    try:
        child = job.spawn(cmd, Path(__file__).resolve().parents[1])
        end = time.monotonic() + timeout
        while child.poll() is None and time.monotonic() < end:
            progress.check()
            time.sleep(.02)
        if child.poll() is None:
            return dict(status='NOTICE', findings=['Mod scan exceeded the Play budget; compatibility is unknown. Run Verify Files for a complete check.'], seconds=timeout)
        if child.poll() != 0:
            return dict(status='NOTICE', findings=['Mod scan could not finish; compatibility is unknown.'], seconds=timeout)
        return read_json(output, 2 * 1024 * 1024)
    finally:
        job.close()
