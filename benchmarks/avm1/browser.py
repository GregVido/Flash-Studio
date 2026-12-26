"""Exercise browser-only AVM1 features without installing any page providers."""
import argparse
from hashlib import sha256
import json
from pathlib import Path
import posixpath
import subprocess
from tempfile import TemporaryDirectory
import xml.etree.ElementTree as ET
import zipfile

from probes import array, discard, make
from swf import concat, function, get, method, movie, op, path, put, setprop, var


# A passing catalogue lookup is insufficient. Every optional service needs
# evidence from a SWF running without a page provider.
REQUIRED = {
    '_global.AssetCache': {'cacheHit','cacheReload'},
    'AssetCache.getDiskUsage': {'cacheHit','privateBypass'},
    'AssetCache.purge': {'scopedPurge'},
    '_global.RemoteLSOUsage': {'scopedStorage'},
    'RemoteLSOUsage.getURLPageSupport': {'scopedStorage'},
    'Mouse.setTrailer': {'pointerOffset'},
    'Mouse.setTrailerMode': {'pointerOffset','pointerStop'},
    'Mouse.setTrailerPosition': {'pointerOffset'},
    'MovieClip.prototype.beginMeshFill': {'texturePixel'},
    'System.security.escapeDomain': {'domain'},
    'System.security.chooseLocalSwfPath': {'pickerName','pickerReject'},
    'flash.net.FileReference.prototype.convertToPPT': {'imageDeck'},
    'flash.net.FileReference.prototype.deleteConvertedPPT': {'restoreOriginal'},
}


def verified_checks(report):
    checks = report['js']
    if (checks != report['wasm'] or len(checks) != len(set(checks)) or
            report['swf'] != sha256(fixture()).hexdigest() or
            set(checks) != {'requestMethods'}.union(*REQUIRED.values())):
        raise ValueError('Missing or inconsistent browser evidence')
    return checks


def fixture():
    root, actor, file = var('_root'), var('trailer'), var('photo')
    bridge = path('flash.external.ExternalInterface')
    actions = [op(7),
               put('trailer',method(root,'createEmptyMovieClip','trailer',18)),
               put('tile',method(root,'createEmptyMovieClip','tile',19)),
               put('box',method(root,'createEmptyMovieClip','box',20)),
               put('photo',make('flash.net.FileReference')),
               put('loader',make('MovieClipLoader')),
               put('texture',make('flash.display.BitmapData',4,4,True,0xff4589ed))]

    def expose(name,expr,setup=b'',params=()):
        code = function('',setup+expr+op(0x3e),params)
        actions.append(discard(method(bridge,'addCallback',name,root,code)))

    expose('usage',method(var('AssetCache'),'getDiskUsage'))
    expose('purge',method(var('AssetCache'),'purge'))
    expose('storage',method(var('RemoteLSOUsage'),'getURLPageSupport'))
    expose('domain',method(path('System.security'),'escapeDomain',var('host')),params=['host'])
    expose('choose',method(path('System.security'),'chooseLocalSwfPath',
                            function('',put('pickedName',var('picked')),['picked'])))
    expose('chosen',var('pickedName'))
    expose('attach',method(var('Mouse'),'setTrailer',actor))
    expose('enable',method(var('Mouse'),'setTrailerMode',var('mode')),params=['mode'])
    expose('offset',method(var('Mouse'),'setTrailerPosition',12,-3))
    expose('coords',concat(get(actor,'_x'),',',get(actor,'_y')))
    expose('pointer',concat(get(root,'_xmouse'),',',get(root,'_ymouse')))
    expose('mesh',method(var('box'),'beginMeshFill',var('texture'),array(0,0,50,0,0,50),
                         array(0,1,2),array(0,0,1,0,0,1)))
    expose('loadTile',method(var('loader'),'loadClip',var('assetUrl'),var('tile')),params=['assetUrl'])
    actions.append(setprop(var('loader'),'onLoadInit',function('',put('loaded',var('loaded')+op(0x50)))))
    actions.append(put('loaded',0))
    expose('tiles',var('loaded'))
    expose('variables',method(var('tile'),'loadVariables','/submit',var('verb')),
           setprop(var('tile'),'marker','sent'),['verb'])
    for key in ['browse','convertToPPT','deleteConvertedPPT','load']:
        expose(key,method(file,key))
    expose('selected',get(file,'name'))
    expose('bytes',get(file,'data'))
    return movie([actions])


def validate_deck(path):
    with zipfile.ZipFile(path) as deck:
        assert deck.testzip() is None
        files = set(deck.namelist())
        assert {'[Content_Types].xml','ppt/presentation.xml','ppt/slides/slide1.xml',
                'ppt/slideMasters/slideMaster1.xml','ppt/slideLayouts/slideLayout1.xml'} <= files
        for key in files:
            if key.endswith(('.xml','.rels')):
                xml = ET.fromstring(deck.read(key))
                if key.endswith('.rels'):
                    for rel in xml:
                        target = posixpath.join(posixpath.dirname(posixpath.dirname(key)),rel.attrib['Target'])
                        assert posixpath.normpath(target) in files
        assert deck.read('ppt/media/image1.png') == path.with_suffix('.png').read_bytes()


def run(cli, out):
    out.mkdir(parents=True,exist_ok=True)
    data = fixture()
    report = {'swf':sha256(data).hexdigest()}
    with TemporaryDirectory(dir=out) as temp:
        base = Path(temp)
        source = base/'Browser.swf'
        source.write_bytes(data)
        config = {'avm1':{'browserServices':True}}
        source.with_suffix('.network.json').write_text(json.dumps(config),encoding='utf-8')
        for engine in ('js','wasm'):
            target = base/engine
            subprocess.run([cli,'--owner','export-html5',source,target,'--'+engine],check=True)
            if (target/'export-html5.log').exists(): raise RuntimeError('Incomplete browser fixture')
            settings = target/'__flashstudio'/'network.json'
            if json.loads(settings.read_text(encoding="utf-8-sig")) != config:
                raise RuntimeError('Missing browser services in export settings')
            subprocess.run(['node',Path(__file__).with_suffix('.cjs'),target],check=True)
            deck = target/'result.pptx'
            validate_deck(deck)
            (out/(engine+'-image.pptx')).write_bytes(deck.read_bytes())
            report[engine] = json.loads((target/'checks.json').read_text(encoding='utf-8'))
    verified_checks(report)
    (out/'browser.json').write_text(json.dumps(report,indent=2)+'\n',encoding='utf-8')
    print(len(report['js']), 'browser checks passed in JS and WASM')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--cli',type=Path,required=True)
    parser.add_argument('--out',type=Path,default=Path('artifacts/avm1-lab'))
    opts = parser.parse_args()
    run(opts.cli,opts.out)
