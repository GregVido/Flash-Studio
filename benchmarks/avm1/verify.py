"""Compare a real AVM1 SWF in the Pepper Flash Player, JS and WebAssembly."""
import argparse
from hashlib import sha256
import json
from pathlib import Path
import subprocess
import tempfile

from build import API, NAME, build, emitted, probes
from host import HERE, run


def collect(lines):
    tests, types = {}, {}
    for line in lines:
        if line.startswith('test|'):
            _, key, value = line.split('|', 2)
            if key in tests:
                raise RuntimeError(f'Repeated scenario {key}')
            tests[key] = value
        elif line.startswith('api|'):
            _, owner, entries = line.split('|', 2)
            values = entries.removesuffix(',').split(',')
            if len(values) != len(API[owner]):
                raise RuntimeError(f'Incomplete inventory for {owner}')
            for key, value in zip(API[owner], values):
                member = owner + '.' + key
                if member in types:
                    raise RuntimeError(f'Duplicate {member}')
                types[member] = value
    if set(tests) != ({key for key, _, _ in probes()} | {"workload"}) or len(types) != sum(map(len, API.values())):
        raise RuntimeError('Incomplete results')
    return dict(tests=tests, members=types)


def compare(expected, actual):
    result = {}
    for group, items in expected.items():
        delta = {key: [ref, actual[group][key]] for key, ref in items.items() if ref != actual[group][key]}
        # A getter returning undefined in both players is inconclusive.
        unknown = [key for key, value in items.items() if group == 'members'
                   and value in ('undefined', '!exception') and key not in delta]
        result[group] = dict(matches=len(items)-len(delta)-len(unknown), differences=delta, inconclusive=unknown)
    return result


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--out', type=Path, default=Path('artifacts/avm1-lab'))
    parser.add_argument('--cli', required=True, type=Path)
    parser.add_argument('--electron', type=Path)
    parser.add_argument('--plugin', type=Path)
    parser.add_argument('--strict', action='store_true', help='Fail on any functional or member type mismatch')
    args = parser.parse_args()
    args.out.mkdir(parents=True, exist_ok=True)
    data = build()
    if data != (HERE / (NAME + '.swf')).read_bytes():
        raise RuntimeError('Rebuild the SWF with build.py')
    digest = sha256(data).hexdigest()
    reference = HERE / 'reference.json'
    if args.electron and args.plugin:
        native = collect(run('flash', NAME, HERE, args.out, args.electron, args.plugin))
        if '!exception' in native['tests'].values():
            raise RuntimeError('Native probe failed')
        (args.out / 'reference.json').write_text(json.dumps(dict(swf=digest, **native), indent=2,
            ensure_ascii=False) + '\n', encoding='utf-8')
    else:
        native = json.loads(reference.read_text(encoding='utf-8'))
        if native.pop('swf') != digest:
            raise RuntimeError('Capture a fresh reference with --electron and --plugin')
    reports = {}
    for engine in ('js', 'wasm'):
        with tempfile.TemporaryDirectory(dir=args.out) as temp:
            folder = Path(temp) / NAME
            # This tool only ever exports the SWF assembled above.
            subprocess.run([args.cli, '--owner', 'export-html5', HERE / (NAME + '.swf'),
                            folder, '--' + engine], check=True)
            if (folder / 'export-html5.log').exists():
                raise RuntimeError((folder / 'export-html5.log').read_text(encoding='utf-8')[:450])
            result = collect(run(engine, NAME, folder, args.out))
            diff = reports[engine] = compare(native, result)
            print(engine, len(emitted(data)), 'actions emitted')
            for group, report in diff.items():
                print(group, report['matches'], 'matches,', len(report['differences']), 'differences,',
                      len(report['inconclusive']), 'inconclusive')
    (args.out / 'report.json').write_text(json.dumps(reports, indent=2, ensure_ascii=False) + '\n', encoding='utf-8')
    if reports['js'] != reports['wasm']:
        raise RuntimeError('JS and WASM differ')
    if args.strict:
        for group, result in reports['js'].items():
            if result['differences']:
                raise RuntimeError(f'{group} differ from Flash Player. Inspect report.json')


if __name__ == '__main__':
    main()
