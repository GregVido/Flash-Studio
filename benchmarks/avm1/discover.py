"""Regenerate the public AS2 name inventory by enumerating a clean local player."""
import argparse
import json
from pathlib import Path
from struct import pack

from host import run
from swf import call, concat, get, method, movie, op, path, push, put, send, skip_if, var


def describe(name):
    target = path(name)
    code = put('obj', target) + put('keys', '')
    code += call('ASSetPropFlags', var('obj'), None, 0, 1) + op(0x17)
    code += var('obj') + op(0x55)
    check = op(0x87, b'\0') + push(None) + op(0x49)
    key = op(0x96, b'\4\0')
    step = put('keys', concat(var('keys'), key, ',', get(var('obj'), key) + op(0x44), ';'))
    if name != '_global':
        step = skip_if(method(var('obj'), 'hasOwnProperty', key) + op(0x12), step)
    code += skip_if(check, step + op(0x99, pack('<h', -len(check) - 10 - len(step))))
    return code + send(concat('api|', name, '|', target + op(0x44), '|', var('keys')))


def inspect(names, args):
    blocks = [op(7) + send('ready|player'), *(describe(name) for name in sorted(names)), send('done|1|ok')]
    (args.out / 'Inspect.swf').write_bytes(movie([blocks]))
    rows = run('flash', 'Inspect', args.out, args.out, args.electron, args.plugin)
    result = {}
    for line in rows:
        if line.startswith('api|'):
            _, key, kind, entries = line.split('|')
            result[key] = {k:v for k,v in (s.split(',') for s in entries.split(';') if s)
                           if not k.startswith('__') and k not in ('constructor','prototype')}
    if set(names) != set(result):
        raise RuntimeError('Incomplete discovery')
    return result


def discover(args):
    args.out.mkdir(parents=True, exist_ok=True)
    names = {'_global', 'flash', 'System', 'TextField.StyleSheet', 'TextField.StyleSheet.prototype'}
    inventory = {}
    while names:
        current = inspect(names, args)
        inventory.update(current)
        names = set()
        for owner, fields in current.items():
            if owner.endswith('.prototype'):
                continue
            for key, kind in fields.items():
                target = key if owner == '_global' else owner + '.' + key
                if kind == 'function' and key[0].isupper() and not key.startswith('AS'):
                    names.update([target, target + '.prototype'])
                if kind == 'object' and key[0].isalpha() and owner.count('.') < 2:
                    names.add(target)
        names.difference_update(inventory)
    return inventory


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--electron', required=True, type=Path)
    parser.add_argument('--plugin', required=True, type=Path)
    parser.add_argument('--out', default=Path('artifacts/avm1-lab'), type=Path)
    args = parser.parse_args()
    inventory = discover(args)
    (args.out / 'inventory.json').write_text(json.dumps(inventory, indent=2, sort_keys=True) + '\n', encoding='utf-8')
    names = {k: sorted(v) for k,v in sorted(inventory.items()) if v}
    (args.out / 'api.json').write_text(json.dumps(names, indent=2) + '\n', encoding='utf-8')
    print(len(names), sum(map(len, names.values())))
