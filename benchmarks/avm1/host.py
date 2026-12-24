"""Local Flash Player and web harness shared with the performance benchmarks."""
from pathlib import Path
import os
import shutil
import subprocess
import tempfile

HERE = Path(__file__).resolve().parent
HOST = HERE.parent / "performance" / "launch.cjs"


def run(engine, name, directory, output, electron=None, plugin=None):
    command = electron if engine == 'flash' else shutil.which('node')
    if not command:
        raise ValueError(f'Missing host for {engine}')
    env = dict(os.environ)
    if plugin:
        env['FLASHSTUDIO_TEST_PPAPI'] = str(Path(plugin).resolve())
    with tempfile.TemporaryDirectory(dir=output, ignore_cleanup_errors=True) as profile:
        args = [command, HOST, engine, name, Path(directory).resolve(), Path(profile).resolve()]
        with tempfile.TemporaryFile() as logs:
            p = subprocess.run(args, stdout=logs, stderr=logs, env=env, timeout=55,
                               creationflags=getattr(subprocess, 'CREATE_NO_WINDOW', 0))
            logs.seek(0)
            raw = logs.read().decode('utf-8','replace')
    (output / (name + '-' + engine + '.log')).write_text(raw, encoding='utf-8')
    data = [line.split(' ', 2)[2] for line in raw.splitlines() if line.startswith('BENCH ')]
    if p.returncode or not data or not data[-1].startswith('done|'):
        raise RuntimeError(f'{name} / {engine} missing results ({p.returncode})\n{raw[-650:]}')
    return data
