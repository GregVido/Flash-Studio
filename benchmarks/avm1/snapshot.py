"""Build the public AVM1 report from a live three-engine capture."""
import argparse
from hashlib import sha256
import json
from pathlib import Path

from build import HERE, NAME, build, emitted
from verify import collect, compare
from versions import VERSIONS, generate, expected_names


def load(path):
    return json.loads(path.read_text(encoding="utf-8"))


def summarize(out):
    swf = (HERE / (NAME + '.swf')).read_bytes()
    reference = load(HERE / 'reference.json')
    if swf != build() or reference != load(out / 'reference.json') or reference['swf'] != sha256(swf).hexdigest():
        raise ValueError('Rebuild and capture the current SWF in Flash Player first')
    native = {k:reference[k] for k in ('tests','members')}
    reports = load(out / 'report.json')
    for engine in ('flash','js','wasm'):
        lines = (out / f'{NAME}-{engine}.log').read_text(encoding='utf-8').splitlines()
        readings = collect([line.split(' ',2)[2] for line in lines if line.startswith('BENCH ')])
        if engine == 'flash':
            if readings != native:
                raise ValueError('Native log differs from the checked-in reference')
        elif compare(native,readings) != reports[engine]:
            raise ValueError(f'Stale {engine} report')
    report = reports['js']
    if report != reports['wasm'] or report['tests']['differences']:
        raise ValueError('Resolve engine or scenario differences before publishing')
    member = report['members']
    available = {}
    versions = load(out / 'versions' / 'report.json')
    keys = expected_names()
    for version, label in VERSIONS.items():
        data = versions[str(version)]
        movie = out / 'versions' / f'Legacy{label}.swf'
        if movie.read_bytes() != generate(version) or set(data['flash']) != keys:
            raise ValueError(f'Stale SWF {version} fixture')
        if not data['js'] == data['flash'] == data['wasm']:
            raise ValueError(f'SWF {version} differs across hosts')
        for key, value in data['flash'].items():
            mode, _, name = key.rpartition(':')
            # Writing an arbitrary dynamic property does not prove a native API exists.
            if mode == 'set' or value in ('undefined','!exception') or name not in member['inconclusive']:
                continue
            if mode == 'connected' and data['flash'].get('set:'+name) == value:
                continue
            available.setdefault(name,[]).append(version)
    return dict(swf=reference['swf'], engines=['Flash Player','JavaScript','WebAssembly'],
                scenarios=report['tests']['matches'], actions=len(emitted(swf)),
                versions=list(VERSIONS), versionChecks=len(VERSIONS)*len(keys),
                members=len(native['members']), initialMatches=member['matches'],
                additional=dict(sorted(available.items())),
                differences=member['differences'],
                unresolved=sorted(set(member['inconclusive']) - available.keys()))


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--out',type=Path,default=Path('artifacts/avm1-lab'))
    data = summarize(parser.parse_args().out)
    (HERE / 'results.json').write_text(json.dumps(data,indent=2,ensure_ascii=False)+'\n',encoding='utf-8',newline='\n')
    print(data['initialMatches'], 'initial matches,',len(data['additional']), 'additional readings,',
          len(data['differences']), 'differences,',len(data['unresolved']), 'unresolved')
