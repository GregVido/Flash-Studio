"""Build the portable AVM1 Lab, using the checked-in player inventory."""
import argparse
import json
from pathlib import Path
from struct import unpack_from
import zlib

from host import HERE
from dashboard import dashboard, record, row, start, workload
from probes import attempt, discard, make, probes
from swf import concat, get, method, movie, op, path, push, put, send, var

NAME = 'AvmLab'
API = json.loads((HERE / 'api.json').read_text())
OPCODES = json.loads((HERE / 'opcodes.json').read_text())


def emitted(swf):
    """Scan actual DoAction records, including nested function, try and with bodies."""
    result = set()

    def scan(data):
        i = 0
        while i < len(data):
            code = data[i]
            result.add(f'{code:02X}')
            i += 1
            if code < 128:
                continue
            n = unpack_from('<H', data, i)[0]
            args = data[i+2:i+2+n]
            i += 2+n
            if code in (0x8e, 0x9b, 0x94, 0x8f):
                sizes = (unpack_from('<HHH', args, 1) if code == 0x8f
                         else (unpack_from('<H', args, len(args)-2)[0],))
                for size in sizes:
                    scan(data[i:i+size])
                    i += size
        if i != len(data):
            raise ValueError('Malformed action length')

    data = zlib.decompress(swf[8:])
    i = (5 + 4*(data[0] >> 3) + 7)//8 + 4
    while i < len(data):
        tag = unpack_from('<H', data, i)[0]
        i += 2
        n = tag & 63
        if n == 63:
            n = unpack_from('<I', data, i)[0]
            i += 4
        if tag >> 6 == 12:
            scan(data[i:i+n])
        i += n
    return result


def subject(name):
    if not name.endswith('.prototype'):
        return path(name)
    cls = name[:-10]
    if cls == 'MovieClip':
        return var('_root')
    if cls == 'NetStream':
        return make(cls, make('NetConnection'))
    if cls == 'SharedObject':
        return method(var(cls), 'getLocal', 'avm1Lab')
    if cls == 'XMLNode':
        return make(cls, 1, 'sample')
    if cls == 'TextSnapshot':
        return method(var('_root'), 'getTextSnapshot')
    if cls == 'TextField':
        return var('caption')
    if cls == 'Color':
        return var('ink')
    if cls == 'Sound':
        return var('snd')
    if cls == 'flash.display.BitmapData':
        return make(cls, 2, 2)
    if cls == 'flash.geom.Transform':
        return make(cls, var('sprite'))
    if cls.startswith(('flash.geom.', 'flash.filters.')) or cls in {
        'Object', 'TextFormat', 'TextField.StyleSheet', 'ContextMenu', 'ContextMenuItem',
        'LoadVars', 'XML', 'flash.net.FileReference', 'flash.net.FileReferenceList', 'XMLSocket', 'LocalConnection', 'MovieClipLoader',
        'NetConnection', 'Error', 'PrintJob'
    }:
        return make(cls)
    return path(name)


def build():
    expected = json.loads((HERE / 'reference.json').read_text(encoding='utf-8'))
    blocks = [start(), op(7) + send('ready|avm1')]
    cases = list(probes())
    if len(set(name for name, _, _ in cases)) != len(cases):
        raise ValueError('Scenario names must be unique')
    for name, setup, expr in cases:
        block = attempt(setup + put('answer', expr), put('answer', '!exception'))
        blocks.append(block + send(concat('test|' + name + '|', var('answer'))) + record((name+'    '+OPCODES[name[3:]]) if name.startswith('op.') else name,
                                                                          expected['tests'].get(name,'?')))
    blocks.append(workload() + put('answer', var('sumValue')) + send(concat('test|workload|', var('answer'))) +
                  record('workload',expected['tests'].get('workload','?')))
    blocks.append(discard(method(var('_root'), 'createTextField', 'caption', 501, 36, 36, 880, 54)))
    for owner, members in API.items():
        # Read each member independently, including properties which may throw on a prototype.
        code = attempt(put('subject', subject(owner)), put('subject', None)) + put('row', '')
        for key in members:
            prop = get(var('subject'), key)
            code += attempt(put('kind', prop + op(0x44)), put('kind', '!exception'))
            code += row('inventory',owner+'.'+key,var('kind'),expected['members'][owner+'.'+key])
            code += put('row', concat(var('row'), var('kind'), ','))
        blocks.append(code + send(concat('api|' + owner + '|', var('row'))))
    blocks.extend(dashboard(API, OPCODES, cases + ['workload']))
    blocks.append(send(concat('done|', var('tickTime'), '|avm1')))
    swf = movie([blocks, [put('calledFrame',42)+op(7)]])
    codes = emitted(swf)
    if codes != set(OPCODES):
        raise ValueError(f'Opcode mismatch {codes ^ set(OPCODES)}')
    return swf


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--out', type=Path, default=HERE)
    args = parser.parse_args()
    args.out.mkdir(parents=True, exist_ok=True)
    data = build()
    (args.out / (NAME + '.swf')).write_bytes(data)
    print(f'{len(emitted(data))} actions, {sum(map(len,API.values()))} member reads, {len(list(probes()))+1} scenarios')
