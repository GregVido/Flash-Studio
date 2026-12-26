"""Independent AVM1 instruction and AS2 behaviour probes."""
from struct import pack

from swf import (call, concat, function, get, method, op, path, push, put,
                 setprop, skip_if, stack, string, u16, var)


def make(name, *args):
    if '.' not in name:
        return call(name, *args, new=True)
    owner, key = name.rsplit('.', 1)
    return method(path(owner), key, *args, new=True)


def attempt(code, catch, name='fault'):
    code += op(0x99, u16(len(catch)))
    return op(0x8f, b'\x01' + u16(len(code)) + u16(len(catch)) + u16(0) + string(name)) + code + catch


def array(*args):
    return stack(*reversed(args), len(args)) + op(0x42)


def obj(key='n', value=42):
    return stack(key, value, 1) + op(0x43)


def discard(expr):
    return expr + op(0x17)


def probes():
    # Results come from the player, never from an opcode implementation table.
    examples = {
        0x0a:(30,12), 0x0b:(52,10), 0x0c:(6,7), 0x0d:(84,2), 0x0e:(7,7),
        0x0f:(2,3), 0x10:(True,False), 0x11:(False,True), 0x12:(False,),
        0x13:('az','az'), 0x14:('café',), 0x15:('abcdef',2,3), 0x18:(-2.75,),
        0x21:('4',2), 0x29:('aa','bb'), 0x30:(1,), 0x31:('éclair',),
        0x32:('a',), 0x33:(65,), 0x35:('étude',2,3), 0x36:('Ω',), 0x37:(937,),
        0x3f:(23,5), 0x44:(None,), 0x47:('x',7), 0x48:('9','10'), 0x49:(2,'2'),
        0x4a:('42',), 0x4b:(17,), 0x50:(4,), 0x51:(4,), 0x60:(31,10),
        0x61:(16,5), 0x62:(63,21), 0x63:(21,1), 0x64:(-64,2), 0x65:(-1,4),
        0x66:(2,'2'), 0x67:(8,3), 0x68:('b','a')
    }
    for code, args in examples.items():
        yield f'op.{code:02X}', b'', stack(*args) + op(code)
    yield 'timer', b'', op(0x34) + push(0) + op(0x0f) + op(0x12)
    yield 'push.pop', b'', stack(42,1) + op(0x17)
    yield 'stack.duplicate', b'', push(21) + op(0x4c) + op(0x0a)
    yield 'stack.swap', b'', stack(9,51) + op(0x4d) + op(0x0b)
    yield 'register', b'', discard(push(42) + op(0x87,b'\x01')) + op(0x96,b'\4\1')
    yield 'constants', op(0x88,u16(2)+string('alpha')+string('beta')), op(0x96,b'\x08\x01')
    yield 'numbers.double', b'', op(0x96,b'\6' + pack('<II', 0x40450000, 0))
    yield 'local', stack('aa',42) + op(0x3c), var('aa')
    yield 'undefined', push('emptyLocal') + op(0x41), var('emptyLocal') + op(0x44)
    yield 'variable.delete', put('toDrop',7), push('toDrop') + op(0x3b)
    yield 'member.delete', put('pair',obj()), stack(var('pair'),'n') + op(0x3a)
    yield 'member.write', setprop(var('pair'),'n',42), get(var('pair'),'n')
    yield 'array', b'', method(array('a','b','c'),'join','-')
    yield 'enumerate', put('pair',obj()), push('pair') + op(0x46) + op(0x4d) + op(0x17)
    yield 'enumerate2', b'', obj() + op(0x55) + op(0x4d) + op(0x17)
    yield 'function', function('twice', var('x')+push(2)+op(0x0c)+op(0x3e), ['x']), call('twice',21)
    body = op(0x96,b'\x04\x01') + op(0x50) + op(0x3e)
    header = string('plus') + u16(1) + b'\x02\0\0\x01' + string('x') + u16(len(body))
    yield 'function2', op(0x8e,header) + body, call('plus',41)
    branch = put('branch',1)
    yield 'if', put('branch',42)+skip_if(push(True),branch), var('branch')
    yield 'jump', put('branch',42)+op(0x99,u16(len(branch)))+branch, var('branch')
    yield 'wait', op(0x8a,u16(0)+b'\1') + put('readyFrame',42), var('readyFrame')
    yield 'wait2', push(1) + op(0x8d,b'\1') + put('readyFrame2',42), var('readyFrame2')
    body = put('inScope',var('n'))
    yield 'with', obj() + op(0x94,u16(len(body))) + body, var('inScope')
    yield 'catch', attempt(push(42)+op(0x2a),put('caught',var('fault'))), var('caught')
    yield 'strict', op(0x89,b'\0') + put('defined',42), var('defined')
    yield 'instanceof', b'', stack(make('Array'),var('Array')) + op(0x54)
    yield 'cast', b'', get(stack(var('Array'),array(42)) + op(0x2b),0)
    classes = function('Base',b'') + function('Derived',b'') + function('Contract',b'')
    yield 'extends', classes + stack(var('Derived'),var('Base')) + op(0x69), stack(make('Derived'),var('Base')) + op(0x54)
    yield 'implements', stack(var('Contract'),1,var('Derived')) + op(0x2c), stack(make('Derived'),var('Contract')) + op(0x54)
    yield 'trace', push('AVM1 Lab')+op(0x26), push('returned')
    yield 'frame.control', op(6)+op(7)+op(9), var('_currentframe')
    yield 'quality', op(8)+op(8), var('_quality') + op(0x44)
    yield 'clip.create', put('sprite',method(var('_root'),'createEmptyMovieClip','actor',17)), var('sprite')+op(0x44)
    yield 'clip.property', stack('actor',0,42)+op(0x23), stack('actor',0)+op(0x22)
    yield 'clip.path', b'', var('sprite')+op(0x45)
    yield 'clip.target', op(0x8b,string('actor'))+put('foo',42)+op(0x8b,b'\0'), path('sprite.foo')
    yield 'clip.target2', push('actor')+op(0x20)+put('bar',43)+push('')+op(0x20), path('sprite.bar')
    yield 'clip.drag', stack(False,False,'actor')+op(0x27)+op(0x28), path('sprite._x')
    yield 'clip.clone', stack('actor','duplicate',16384+19)+op(0x24), var('duplicate') + op(0x44)
    yield 'clip.remove', push('duplicate')+op(0x25), var('duplicate')+op(0x44)
    yield 'frame.next', op(0x8b,string('actor'))+op(4)+op(5)+op(0x8b,b'\0'), path('sprite._currentframe')
    yield 'frame.goto', op(0x8b,string('actor')) + op(0x81,u16(0)) + push(1)+op(0x9f,b'\0')+op(0x8b,b'\0'), path('sprite._currentframe')
    yield 'frame.label', op(0x8c,string('frame1'))+op(7), var('_currentframe')
    yield 'frame.call', push(2)+op(0x9e), var('calledFrame')
    # Also check decoding of host action records nested in a function.
    for name, body in [('url',op(0x83,b'\0\0')),('url2',stack('','')+op(0x9a,b'\0')),
                       ('host',stack('noop',1)+op(0x2d))]:
        yield 'compile.'+name, function('isolated',body), var('isolated') + op(0x44)
    yield from api_probes()


def api_probes():
    yield 'string.substr', b'', method(push('studio'),'substr',-3,2)
    yield 'string.fromCharCode', b'', method(var('String'),'fromCharCode',65,86,77)
    yield 'math.pow', b'', method(var('Math'),'pow',2,10)
    yield 'date.utc', b'', method(var('Date'),'UTC',2001,3,7)
    yield 'array.numeric', put('items',array(20,1,3)), method(method(var('items'),'sort',path('Array.NUMERIC')),'join',',')
    yield 'array.sortOn', put('items',array(obj('n',21),obj('n',3))), get(get(method(var('items'),'sortOn','n',16),0),'n')
    yield 'array.index', b'', method(method(array(20,1,3),'sort',24),'join',',')
    yield 'array.unique', b'', method(array(4,4),'sort',4)
    yield 'escape', b'', call('escape','a +/b?')
    yield 'unescape', b'', call('unescape','Hello%20world')
    point = make('flash.geom.Point',3,4)
    yield 'point.length', b'', get(point,'length')
    yield 'point.distance', b'', method(path('flash.geom.Point'),'distance',point,make('flash.geom.Point',0,0))
    yield 'matrix.translate', put('m',make('flash.geom.Matrix'))+discard(method(var('m'),'translate',5,4)), get(method(var('m'),'transformPoint',point),'x')
    yield 'rectangle.contains', b'', method(make('flash.geom.Rectangle',2,3,10,10),'containsPoint',point)
    yield 'filter.clone', b'', get(method(make('flash.filters.BlurFilter',9,3,2),'clone'),'blurX')
    yield 'bitmap.rgb', put('bmp',make('flash.display.BitmapData',8,8,True,0xff123456)), method(var('bmp'),'getPixel',4,5)
    yield 'bitmap.write', discard(method(var('bmp'),'setPixel',2,4,0x3487ab)), method(var('bmp'),'getPixel',2,4)
    yield 'bitmap.dispose', discard(method(var('bmp'),'dispose')), get(var('bmp'),'width')
    yield 'loadvars', put('params',make('LoadVars'))+discard(method(var('params'),'decode','value=one+two')), path('params.value')
    yield 'xml', put('doc',make('XML','<r id="a"><item>word</item></r>')), path('doc.firstChild.firstChild.firstChild.nodeValue')
    yield 'xml.attribute', b'', path('doc.firstChild.attributes.id')
    yield 'color.rgb', put('ink',make('Color',var('sprite')))+discard(method(var('ink'),'setRGB',0x123456)), method(var('ink'),'getRGB')
    yield 'sound.volume', put('snd',make('Sound',var('sprite')))+discard(method(var('snd'),'setVolume',37)), method(var('snd'),'getVolume')
    yield 'key.left', b'', path('Key.LEFT')
    yield 'stage.size', b'', concat(path('Stage.width'),'x',path('Stage.height'))
    yield 'clip.depth', b'', method(var('_root'),'getNextHighestDepth')
    yield 'clip.version', b'', method(var('_root'),'getSWFVersion')
    yield 'clip.line', discard(method(var('sprite'),'moveTo',0,0))+discard(method(var('sprite'),'lineStyle',2,0xffffff))+discard(method(var('sprite'),'lineTo',10,10)), path('sprite._width')
    # Instance semantics and callbacks, including mutations by the handler.
    callback = function('', stack(var('newValue'), var('extra'))+op(0x0a)+op(0x3e),
                        ['key','oldValue','newValue','extra'])
    yield 'object.watch', put('watched',obj())+discard(method(var('watched'),'watch','n',callback,2))+setprop(var('watched'),'n',40), path('watched.n')
    yield 'object.unwatch', discard(method(var('watched'),'unwatch','n'))+setprop(var('watched'),'n',39), path('watched.n')
    yield 'object.enumerable', b'', method(var('watched'),'isPropertyEnumerable','n')
    yield 'array.sortOn.mutation', put('records',array(obj('n',21),obj('n',4)))+discard(method(var('records'),'sortOn','n',16)), get(get(var('records'),0),'n')
    listener = obj('receive',function('',setprop(var('this'),'value',var('msg')),['msg']))
    yield 'broadcaster', (put('signal',obj())+discard(method(var('AsBroadcaster'),'initialize',var('signal')))+
                          put('observer',listener)+discard(method(var('signal'),'addListener',var('observer')))+
                          discard(method(var('signal'),'broadcastMessage','receive',42))), path('observer.value')
    yield 'date.year', b'', method(make('Date',0),'getUTCYear')
    yield 'xmlnode', put('element',make('XMLNode',1,'root')), path('element.nodeName')
    yield 'xml.append', discard(method(var('element'),'appendChild',make('XMLNode',3,'ok'))), method(var('element'),'toString')
    yield 'bitmap.channels', b'', concat(path('flash.display.BitmapData.RED_CHANNEL'),path('flash.display.BitmapData.GREEN_CHANNEL'),path('flash.display.BitmapData.BLUE_CHANNEL'),path('flash.display.BitmapData.ALPHA_CHANNEL'))
    yield 'rectangle.nested', b'', method(make('flash.geom.Rectangle',0,0,8,7),'containsRectangle',make('flash.geom.Rectangle',1,1,2,2))
    yield 'transform.translation', put('xf',make('flash.geom.Transform',var('sprite'))), path('xf.matrix.tx')
    yield 'transform.rgb', put('shade',make('flash.geom.ColorTransform'))+setprop(var('shade'),'rgb',0x654321), path('shade.redOffset')
    yield 'menu.copy', (put('menuCheck',make('ContextMenu'))+put('option',make('ContextMenuItem','Copy',function('',b'')))+
                        discard(method(path('menuCheck.customItems'),'push',var('option')))+
                        put('dupe',method(var('menuCheck'),'copy'))+setprop(var('option'),'caption','Changed')), get(get(path('dupe.customItems'),0),'caption')
    yield 'menu.hide', discard(method(var('menuCheck'),'hideBuiltInItems')), path('menuCheck.builtInItems.zoom')
    yield 'stage.scale', b'', path('Stage.scaleMode')
    yield 'stage.align', b'', path('Stage.align')
    yield 'text.create', discard(method(var('_root'),'createTextField','textProbe',77,0,0,100,24))+setprop(var('textProbe'),'text','Studio'), path('textProbe.length')
    yield 'text.replace', discard(method(var('textProbe'),'replaceText',0,3,'Au')), path('textProbe.text')
    yield 'text.remove', discard(method(var('textProbe'),'removeTextField')), var('textProbe')+op(0x44)
    yield 'sound.pan', discard(method(var('snd'),'setPan',25)), get(method(var('snd'),'getTransform'),'ll')
    yield 'sound.matrix', discard(method(var('snd'),'setTransform',obj('lr',15))), get(method(var('snd'),'getTransform'),'lr')
    yield 'local.domain', b'', method(make('LocalConnection'),'domain')+op(0x44)
    yield 'ime.mode', b'', path('System.IME.JAPANESE_HIRAGANA')
    yield 'ime.alphabet', b'', path('System.IME.ALPHANUMERIC_FULL')
    yield 'codec.nelly', b'', path('SoundCodec.NELLYMOSER')
    yield 'codec.speex', b'', path('SoundCodec.SPEEX')
    # These use an inert, unregistered host command, never an external URL.
    yield 'host.url', op(0x83, string('FSCommand:avm1Probe')+string('direct')), push('returned')
    yield 'host.url2', stack('FSCommand:avm1Probe','stack')+op(0x9a,b'\0'), push('returned')
    yield 'host.command', stack('invoked','avm1Probe',2)+op(0x2d), push('returned')
    yield 'xmlsocket.timeout', put('socketProbe',make('XMLSocket')) + discard(method(var('socketProbe'),'setTimeout',3000)), method(var('socketProbe'),'getTimeout')
    yield 'stream.pause', put('streamProbe',make('NetStream',make('NetConnection'))) + discard(method(var('streamProbe'),'pause')), var('streamProbe')+op(0x44)
    yield 'stream.buffer', discard(method(var('streamProbe'),'setBufferTime',5)), path('streamProbe.bufferTime')
    yield 'shared.local', put('localStore',method(var('SharedObject'),'getLocal','avm1Lab')), method(var('localStore'),'getSize')
    yield 'menu.item', put('optionCopy',method(var('option'),'copy')), path('optionCopy.caption')
    yield 'style.parse', put('style',make('TextField.StyleSheet')), method(var('style'),'parseCSS','.sample { color: #123456; font-size: 15px; }')
    yield 'style.names', b'', method(method(var('style'),'getStyleNames'),'join',',')
    yield 'style.read', put('rule',method(var('style'),'getStyle','.sample')), path('rule.fontSize')
    yield 'style.transform', b'', get(method(var('style'),'transform',var('rule')),'color')
    yield 'style.copy', setprop(var('rule'),'color','changed'), get(method(var('style'),'getStyle','.sample'),'color')
    yield 'style.clear', discard(method(var('style'),'clear')), get(method(var('style'),'getStyleNames'),'length')
    yield 'loader.listener', put('mcl',make('MovieClipLoader')), method(var('mcl'),'addListener',var('observer'))
    yield 'loader.broadcast', discard(method(var('mcl'),'broadcastMessage','receive',73)), path('observer.value')
    yield 'loader.remove', b'', method(var('mcl'),'removeListener',var('observer'))
    yield 'bitmap.attach', (put('canvasClip',method(var('_root'),'createEmptyMovieClip','bitmapOwner',33))+
                            put('pixels',make('flash.display.BitmapData',32,12,True,0xff123456))+
                            discard(method(var('canvasClip'),'attachBitmap',var('pixels'),1,'auto',False))),path('canvasClip._width')
    yield 'bitmap.depth', b'', method(var('canvasClip'),'getNextHighestDepth')
    yield 'bitmap.remove', discard(method(var('canvasClip'),'removeMovieClip')) + discard(method(var('pixels'),'dispose')), var('bitmapOwner')+op(0x44)
    yield 'bitmap.missing', b'', method(path('flash.display.BitmapData'),'loadBitmap','absent')+op(0x44)
    yield 'text.renderer', b'', path('flash.text.TextRenderer.maxLevel')
    yield 'watch.filter', (put('watched',obj('n',21))+discard(method(var('watched'),'watch','n',
                             function('',stack(var('prior'),var('next'))+op(0x0a)+op(0x3e),['key','prior','next'])))+
                             setprop(var('watched'),'n',5)), path('watched.n')
    yield 'transform.write', setprop(var('xf'),'matrix',make('flash.geom.Matrix',1,0,0,1,18,8)), path('sprite._x')
    yield 'clip.lockroot', b'', path('sprite._lockroot')
    # AVM1 declares these APIs on prototypes even in hosts without an automation bridge.
    yield 'automation.device', b'', method(make('flash.automation.Configuration'),'getDeviceConfiguration') + op(0x44)
    yield 'automation.config', b'', method(make('flash.automation.Configuration'),'getTestAutomationConfiguration') + op(0x44)
    yield 'automation.capture', b'', method(make('flash.automation.StageCapture'),'getFileNameBase') + op(0x44)
    yield 'automation.generate', b'', method(make('flash.automation.ActionGenerator'),'generateActions',array()) + op(0x44)
    yield 'product.installed', b'', method(make('System.Product','lab-demo'),'isInstalled')
    yield 'product.running', b'', method(make('System.Product','lab-demo'),'isRunning')
    yield 'product.version', b'', method(make('System.Product','lab-demo'),'installedVersion') + op(0x44)
    yield 'filter.base', b'', stack(make('flash.filters.GlowFilter'),path('flash.filters.BitmapFilter')) + op(0x54)
    yield 'filter.mapPoint', put('warp',make('flash.filters.DisplacementMapFilter')), concat(path('warp.mapPoint.x'),',',path('warp.mapPoint.y'))
    yield 'filter.mapBitmap', b'', path('warp.mapBitmap') + op(0x44)
    yield 'filter.channel', b'', get(make('flash.filters.DisplacementMapFilter',None,make('flash.geom.Point',1,5),4,2),'componentX')
    yield 'filter.position', b'', get(get(make('flash.filters.DisplacementMapFilter',None,make('flash.geom.Point',1,5)),'mapPoint'),'y')
    # Compare lengths for escaped text. Pepper decodes XML entities again when
    # transporting a string from ExternalInterface into the benchmark host.
    external = path('flash.external.ExternalInterface')
    def marshal(name, *args):
        return method(external, '_'+name, *args)
    yield 'bridge.escape', b'', get(marshal('escapeXML','<>&"\''),'length')
    yield 'bridge.unescape', b'', get(marshal('unescapeXML','&lt;&gt;&amp;&quot;&apos;'),'length')
    yield 'bridge.quote', b'', get(marshal('jsQuoteString','a"b'),'length')
    yield 'bridge.arguments', b'', marshal('argumentsToXML',array('fn',42,'value',False))
    yield 'bridge.array', b'', marshal('arrayToXML',array('value',False,3))
    yield 'bridge.object', b'', marshal('objectToXML',obj('k',42))
    yield 'bridge.nested', b'', marshal('toXML',obj('nested',array(1,True,None)))
    yield 'bridge.js.array', b'', marshal('arrayToJS',array(1,'ok',False,None))
    yield 'bridge.js.object', b'', marshal('objectToJS',obj('k',17))
    yield 'bridge.js.nested', b'', marshal('toJS',array(obj('k',17),array(1,'hello')))
    def root(text):
        return get(make('XML',text),'firstChild')
    yield 'bridge.decode', b'', marshal('toAS',root('<number>42</number>'))
    yield 'bridge.decodeObject', b'', get(marshal('objectToAS',root('<object><property id="k"><number>27</number></property></object>')),'k')
    yield 'bridge.decodeArray', b'', get(marshal('arrayToAS',root('<array><property id="1"><string>word</string></property></array>')),1)
    yield 'bridge.decodeArguments', b'', method(marshal('argumentsToAS',root('<arguments><string>x</string><false/><number>17</number></arguments>')),'join',',')
    yield 'bridge.roundtrip', b'', get(get(marshal('toAS',root(marshal('toXML',obj('v',array(1,7,3))))),'v'),1)
    # AVM1 native entry points. Bind different names than the built-in ones.
    yield 'native.absolute', put('absolute',call('ASnative',200,0)), call('absolute',-42)
    yield 'native.call', put('slicePart',call('ASnative',251,10)), method(var('slicePart'),'call','abcdef',-2,5)
    binding = put('table',obj()) + discard(call('ASSetNative',var('table'),200,'absolute,lower,higher'))
    yield 'native.table', binding, method(var('table'),'higher',21,42)
    yield 'native.offset', discard(call('ASSetNative',var('table'),200,'power',17)), method(var('table'),'power',2,5)
    yield 'native.version', discard(call('ASSetNative',var('table'),200,'8early,9late')), concat(path('table.early')+op(0x44),',',path('table.late')+op(0x44))
    yield 'native.accessor', discard(call('ASSetNativeAccessor',var('table'),200,'value')), path('table.value')
    yield 'native.construct', put('listConstructor',call('ASconstructor',252,0)), make('listConstructor',1,2)+op(0x44)
    yield 'native.array', put('appendItem',call('ASnative',252,1))+put('values',array(1,2))+discard(method(var('appendItem'),'call',var('values'),3)), method(var('values'),'join',',')
    yield 'native.unknown', b'', call('ASnative',99999,0)+op(0x44)
    yield 'native.constructorMissing', b'', call('ASconstructor',99999,0)+op(0x44)
    yield 'filter.mapImage', put('texture',make('flash.display.BitmapData',2,2,True,0xff444444)), get(get(make('flash.filters.DisplacementMapFilter',var('texture')),'mapBitmap'),'width')
    yield 'filter.dispose', discard(method(var('texture'),'dispose')), path('texture.width')
    yield 'requests.header', b'', call('addRequestHeader','X-AVM1','alpha')
    yield 'requests.clear', b'', call('clearRequestHeaders')
    stream = put('sourceStream',make('NetStream',make('NetConnection')))
    yield 'clip.attachVideo', stream, method(var('_root'),'attachVideo',var('sourceStream'))
    yield 'clip.detachVideo', b'', method(var('_root'),'attachVideo',None)
    yield 'clip.attachAudio', b'', method(var('_root'),'attachAudio',var('sourceStream'))
    yield 'clip.detachAudio', b'', method(var('_root'),'attachAudio',None)
    setup = put('localSession',make('NetConnection')) + discard(method(var('localSession'),'connect',None))
    yield 'network.local', setup, path('localSession.isConnected')
    yield 'network.protocol', b'', path('localSession.protocol')
    yield 'network.localIDs', b'', concat(path('localSession.nearNonce.length'),',',path('localSession.farNonce.length'))
    yield 'network.streamPolicy', (put('localStream',make('NetStream',var('localSession'))) +
                                   setprop(var('localStream'),'checkPolicyFile',True)), path('localStream.checkPolicyFile')
    yield 'network.closed', discard(method(var('localSession'),'close')), path('localSession.isConnected')
    yield 'network.closedProtocol', b'', path('localSession.protocol')+op(0x44)
    resolver = 'System.security.PolicyFileResolver'
    yield 'policy.listener', put('resolver',make(resolver))+put('watcher',listener), method(var('resolver'),'addListener',var('watcher'))
    yield 'policy.shared', b'', get(get(make(resolver),'_listeners'),'length')
    yield 'policy.broadcast', discard(method(make(resolver),'broadcastMessage','receive',81)), path('watcher.value')
    yield 'policy.remove', b'', method(var('resolver'),'removeListener',var('watcher'))
    yield 'policy.empty', b'', method(var('resolver'),'resolve')
    yield 'bridge.install', b'', method(path('flash.external.ExternalInterface'),'_initJS')
    receiver = obj('scale',7)
    multiply = function('',stack(get(var('this'),'scale'),var('value'))+op(0x0c)+op(0x3e),['value'])
    yield 'bridge.register', b'', method(path('flash.external.ExternalInterface'),'addCallback','scaled',receiver,multiply)
    # The host returns strings only, including for conversions of numeric results.
    for name,expr in [('text',"'abc'"),('number','7+5'),('convert','String(7+5*3)'),
                      ('array','window.String([1,null,true])'),('negative','String(-3.5)'),
                      ('nested','JSON.stringify([{id:4,active:true},false])'),('escape',r'"a\u0042c"'),
                      ('concat',"'prefix' + 5"), ('blank','String()')]:
        setup = put('bridgeValue',marshal('evalJS',expr))
        yield 'bridge.expression.'+name, setup, concat(var('bridgeValue')+op(0x44),'=',var('bridgeValue'))
    yield 'error.default', b'', get(make('Error'),'message')
    yield 'error.defaultOwn', b'', method(make('Error'),'hasOwnProperty','message')
    yield 'error.inheritedName', b'', get(make('Error','example'),'name')
    for label,value in [('string','example'),('null',None),('number',12),('flag',False)]:
        # Include typeof before serializing. A string "12" would otherwise
        # be indistinguishable from the original numeric message.
        setup = put('errorValue',method(make('Error',value),'toString'))
        yield 'error.value.'+label, setup, concat(var('errorValue')+op(0x44),'=',var('errorValue'))
    yield 'error.call', put('receiver',obj())+discard(method(var('Error'),'call',var('receiver'),'kept')), path('receiver.message')
    yield 'error.setup', setprop(path('Error.prototype'),'name','Changed')+discard(call('AsSetupError')), get(make('Error'),'name')
    yield 'error.restore', setprop(path('Error.prototype'),'name','Error'), get(make('Error'),'name')
    yield 'error.instance', b'', stack(make('Error'),var('Error'))+op(0x54)
    yield 'error.enumerable', b'', method(path('Error.prototype'),'isPropertyEnumerable','toString')
    yield 'capabilities.word', b'', path('System.capabilities._internal')
    yield 'capabilities.readOnly', setprop(path('System.capabilities'),'_internal',0), path('System.capabilities._internal')
    yield 'capabilities.delete', b'', stack(path('System.capabilities'),'_internal')+op(0x3a)
    # MovieClip.meth dispatches through the argument's toLowerCase method.
    for label,verb in [('get','get'),('post','POST'),('mixed','PoSt'),('other','put'),
                       ('padded',' get '),('null',None),('numeric',1)]:
        yield 'request.'+label, b'', method(var('_root'),'meth',verb)
    for result in ('get','POST','post'):
        receiver = obj('toLowerCase',function('',push(result)+op(0x3e)))
        yield 'request.custom.'+result, b'', method(path('MovieClip.prototype.meth'),'call',None,receiver)
