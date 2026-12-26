"""Exercise late AVM1 APIs and state-dependent properties on the same player."""
import argparse
import json
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory

from host import run
from probes import array, attempt, discard, make
from swf import call, concat, function, get, method, movie, op, path, put, send, setprop, stack, string, tag, u16, var

VERSIONS = {8:'Eight', 9:'Nine', 10:'Ten', 16:'Sixteen'}


# These desktop extension points are inert in the standalone Pepper host.
# Compare the unconfigured profile here. extensions.cjs exercises callbacks
# separately, because an embedding page is not part of the Flash reference.
SERVICES = {
    'AssetCache': [('getDiskUsage', ()), ('purge', ())],
    'RemoteLSOUsage': [('getURLPageSupport', ('local',))],
    'Mouse': [('setTrailer', (var('actor'),)), ('setTrailerMode', (True,)), ('setTrailerPosition', (12,34))],
    'System.security': [('escapeDomain', ('example.invalid',)), ('chooseLocalSwfPath', ())],
    'flash.net.FileReference.prototype': [('convertToPPT', ()), ('deleteConvertedPPT', ())],
    'MovieClip.prototype': [('beginMeshFill', ()), ('meth', ())]
}


def extensions():
    for owner, calls in SERVICES.items():
        receiver = {'MovieClip.prototype':var('actor'), 'flash.net.FileReference.prototype':var('file')}.get(owner,path(owner))
        for name, args in calls:
            yield 'host:'+owner+'.'+name, b'', method(receiver,name,*args)


def property_checks():
    # Probe the same flags on every extension. Read the instance before
    # and after changing its prototype, then clear the AVM1 flags.
    own = path('Object.prototype.hasOwnProperty')
    enum = path('Object.prototype.isPropertyEnumerable')
    for owner,calls in [*SERVICES.items(), ('_global',[('AssetCache',()),('RemoteLSOUsage',())])]:
        target = path(owner)
        instance = {'MovieClip.prototype':var('actor'), 'flash.net.FileReference.prototype':var('file')}.get(owner,target)
        for key,_ in calls:
            name = owner+'.'+key
            fn = get(target,key)
            yield 'flags:'+name, put('original',fn), concat(
                method(own,'call',target,key),',',method(enum,'call',target,key),',',
                method(own,'call',instance,key),',',get(fn,'prototype')+op(0x44))
            yield 'change:'+name, setprop(target,key,42), concat(
                fn+op(0x44),',',get(instance,key)+op(0x44),',',stack(target,key)+op(0x3a))
            clear = discard(call('ASSetPropFlags',target,key,0,7))
            yield 'clear:'+name, clear+setprop(target,key,'value'), concat(
                fn+op(0x44),',',method(enum,'call',target,key),',',stack(target,key)+op(0x3a))
            yield 'restore:'+name, setprop(target,key,var('original')), get(instance,key)+op(0x44)


def measurements():
    yield from extensions()
    yield from property_checks()
    yield 'capabilities.word', b'', path('System.capabilities._internal')
    for key in ('Stage.fullScreenWidth','Stage.fullScreenHeight','Stage.fullScreenSourceRect',
                'Stage.wmodeGPU','_global.showRedrawRegions'):
        yield key, b'', path(key)+op(0x44)
    # Read the descriptor before any writes. A missing slot and a write-only
    # property both return undefined. Only the latter is present on its owner.
    for owner, name in [('_global','showRedrawRegions'), ('_global','o'),
                        ('MovieClip.prototype','forceSmoothing')]:
        obj, member = path(owner), owner+'.'+name
        own = path('Object.prototype.hasOwnProperty')
        enumerable = path('Object.prototype.isPropertyEnumerable')
        yield 'own:'+member, b'', method(own,'call',obj,name)
        yield 'enum:'+member, b'', method(enumerable,'call',obj,name)
        yield 'missing:'+member, b'', method(own,'call',obj,'__missing_property__')
        yield 'write:'+member, setprop(obj,name,42), get(obj,name)
        yield 'delete:'+member, b'', stack(obj,name)+op(0x3a)
        yield 'retained:'+member, b'', method(own,'call',obj,name)
    yield 'deleteMissing', b'', stack(var('_global'),'__missing_property__')+op(0x3a)
    for cls, keys in [('Microphone','setCodec setEncodeQuality setFramesPerPacket'),
                      ('Sound','areSoundsInaccessible'), ('NetStream','getInfo checkPolicyFile backBufferTime maxPauseBufferTime'),
                      ('LocalConnection','isPerUser')]:
        instance = (path('Microphone.prototype') if cls == 'Microphone' else
                    make('NetStream',make('NetConnection')) if cls == 'NetStream' else make(cls))
        for key in keys.split():
            yield cls+'.prototype.'+key, b'', get(instance,key)+op(0x44)
    # Read a populated filter. The empty constructor has no bitmap.
    yield 'flash.filters.DisplacementMapFilter.prototype.mapBitmap', b'', get(
        get(make('flash.filters.DisplacementMapFilter',make('flash.display.BitmapData',2,2)), 'mapBitmap'), 'width')
    for key in ('backBufferTime','maxPauseBufferTime','checkPolicyFile'):
        setup = put('stream',make('NetStream',make('NetConnection'))) + setprop(var('stream'),key,15)
        yield 'set:NetStream.prototype.' + key, setup, get(var('stream'),key)
    connect = put('connection',make('NetConnection')) + discard(method(var('connection'),'connect',None))
    for key in ('nearNonce','farNonce','protocol'):
        yield 'NetConnection.prototype.' + key, connect if key == 'nearNonce' else b'', path('connection.'+key)
    for key in ('backBufferTime','maxPauseBufferTime','checkPolicyFile'):
        setup = put('stream',make('NetStream',var('connection'))) + setprop(var('stream'),key,15)
        yield 'connected:NetStream.prototype.' + key, setup, get(var('stream'),key)
    for key in ('xmlDecl','docTypeDecl','loaded'):
        xml = '<?xml version="1.0"?><!DOCTYPE sample><sample/>'
        yield 'XML.prototype.'+key, put('doc',make('XML'))+discard(method(var('doc'),'onData',xml)), path('doc.'+key)
    for cls, target in [('MovieClip','actor'),('Button','btn')]:
        receiver = var(target)
        for key, value in [('blendMode','multiply'),('cacheAsBitmap',True),
                           ('filters',array(make('flash.filters.BlurFilter',4,4))),
                           ('scale9Grid',make('flash.geom.Rectangle',1,1,1,1)),
                           ('opaqueBackground',0x771133),('scrollRect',make('flash.geom.Rectangle',0,0,20,20)),
                           ('tabIndex',7),('forceSmoothing',True)]:
            if cls == 'Button' and key not in ('blendMode','cacheAsBitmap','filters','scale9Grid'):
                continue
            expr = get(receiver,key)
            if key in ('scale9Grid','scrollRect'): expr = get(expr,'width')
            if key == 'filters': expr = get(get(expr,0),'blurX')
            yield cls+'.prototype.'+key, setprop(receiver,key,value), expr


def bitmap_measurements():
    for state in (True,False):
        yield ('smooth' if state else 'sharp')+':MovieClip.prototype.forceSmoothing', state


REQUESTS = ('gEt','Post','put')


def expected_names():
    return ({key for key,_,_ in measurements()} |
            {key for key,_ in bitmap_measurements()} | {'bitmapWidth'} | {'http:'+v for v in REQUESTS})


def generate(version):
    actions = [op(7)+send('ready|versions')+put('actor',method(var('_root'),'createEmptyMovieClip','actor',17))]
    actions.append(put('file',make('flash.net.FileReference')))
    for key,setup,value in measurements():
        actions.append(attempt(setup+put('reading',value), put('reading','!exception'))+
                       send(concat('read|',key,'|',var('reading'))))
    loaded = send(concat('read|bitmapWidth|',get(var('asset'),'_width')))
    for key,state in bitmap_measurements():
        loaded += setprop(var('asset'),'forceSmoothing',state)
        loaded += send(concat('read|',key,'|',get(var('asset'),'forceSmoothing')))
    done = send('done|1|versions')
    # Use a new clip per request and run the next transfer after onData.
    # This tests the actual HTTP verb, the query/body and callback arity.
    for i,verb in reversed(list(enumerate(REQUESTS))):
        target = var('request'+str(i))
        result = concat('read|http:'+verb+'|',get(var('this'),'verb'),',',get(var('this'),'echo'),',',var('arg')+op(0x44))
        done = (put('request'+str(i),method(var('_root'),'createEmptyMovieClip','request'+str(i),31+i))+
                setprop(target,'marker','sent')+
                setprop(target,'onData',function('',send(result)+done,['arg']))+
                discard(method(target,'loadVariables','/__bench/variables',verb)))
    actions += [put('loader',make('MovieClipLoader')),
                setprop(var('loader'),'onLoadInit',function('',loaded+done,['asset'])),
                setprop(var('loader'),'onLoadError',function('',send('error|image')+done)),
                put('empty',method(var('_root'),'createEmptyMovieClip','empty',18)),
                discard(method(var('loader'),'loadClip','/__bench/pixel.png',var('empty')))]
    # Named, empty button on depth 4. No click action or external navigation.
    button = tag(34,u16(1)+bytes(4))
    place = tag(26,bytes([0x26])+u16(4)+u16(1)+bytes(1)+string('btn'))
    data = movie([actions],button+place)
    return data[:3]+bytes([version])+data[4:]


def readings(lines):
    pairs = [row.split('|',2)[1:] for row in lines if row.startswith('read|')]
    if set(dict(pairs)) != expected_names() or len(dict(pairs)) != len(pairs):
        raise RuntimeError('Incomplete or duplicate version measurements')
    if dict(pairs)['bitmapWidth'] != '1':
        raise RuntimeError('Loader did not expose the one-pixel image')
    return dict(pairs)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--cli',type=Path,required=True)
    parser.add_argument('--electron',type=Path,required=True)
    parser.add_argument('--plugin',type=Path,required=True)
    parser.add_argument('--out',type=Path,default=Path('artifacts/avm1-lab/versions'))
    options = parser.parse_args()
    options.out.mkdir(parents=True,exist_ok=True)
    results, failed = {}, False
    for version, label in VERSIONS.items():
        name = 'Legacy'+label
        source = options.out/(name+'.swf')
        source.write_bytes(generate(version))
        baseline = readings(run('flash',name,options.out,options.out,options.electron,options.plugin))
        if '!exception' in baseline.values(): raise RuntimeError(baseline)
        sample = results[version] = {'flash':baseline}
        for engine in ('js','wasm'):
            with TemporaryDirectory(dir=options.out) as temp:
                target = Path(temp)/name
                subprocess.run([options.cli,'--owner','export-html5',source,target,'--'+engine],check=True,
                               stdout=subprocess.DEVNULL)
                if (target/'export-html5.log').exists(): raise RuntimeError('Export reported unsupported features')
                web = sample[engine] = readings(run(engine,name,target,options.out))
                delta = {key:[ref,web[key]] for key,ref in baseline.items() if web[key]!=ref}
                print(version,engine,len(web)-len(delta),'/',len(web),delta)
                failed |= bool(delta)
                if version == 8:
                    subprocess.run(['node', Path(__file__).with_name('extensions.cjs'), target, name], check=True)
    (options.out/'report.json').write_text(json.dumps(results,indent=2)+'\n',encoding='utf-8')
    if failed: raise SystemExit(1)


if __name__ == '__main__':
    main()
