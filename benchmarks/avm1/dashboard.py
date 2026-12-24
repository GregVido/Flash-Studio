"""AS2 dashboard. The movie itself draws the controls and handles input."""
from struct import pack

from probes import array, discard, make
from swf import call, concat, function, get, method, op, push, put, setprop, skip_if, stack, var

ROOT = var('_root')
MINT, WHITE, MUTED, BLUE = 0x54E6CF, 0xF2F6FF, 0xA1B5D2, 0x91ACFF
DARK, PANEL, SUB = 0x0B1220, 0x142238, 0x1C304B
ROWS = 7


def binary(a, code, b):
    return stack(a, b) + op(code)


def invoke(receiver, name, *args):
    return discard(method(receiver, name, *args))


def rect(target, x, y, w, h, color, r=8):
    program = invoke(target, 'beginFill', color, 100)
    for name, *points in [('moveTo',x+r,y), ('lineTo',x+w-r,y), ('curveTo',x+w,y,x+w,y+r),
                          ('lineTo',x+w,y+h-r), ('curveTo',x+w,y+h,x+w-r,y+h),
                          ('lineTo',x+r,y+h), ('curveTo',x,y+h,x,y+h-r),
                          ('lineTo',x,y+r), ('curveTo',x,y,x+r,y)]:
        program += invoke(target, name, *points)
    return program + invoke(target, 'endFill')


def clip(name, depth, x, y):
    return (invoke(ROOT,'createEmptyMovieClip',name,depth) +
            setprop(var(name),'_x',x) + setprop(var(name),'_y',y))


def label(name, depth, x, y, width, size, color, text='', bold=False, parent=ROOT):
    field = get(parent, name)
    return (invoke(parent,'createTextField',name,depth,x,y,width,size+14) +
            setprop(field,'selectable',False) +
            invoke(field,'setNewTextFormat',make('TextFormat','Arial',size,color,bold)) +
            setprop(field,'text',text))


def button(index, x, width, title, action):
    target = var('button'+str(index))
    return (clip('button'+str(index),800+index,x,477) + rect(target,0,0,width,37,SUB) +
            label('textLabel',1,12,8,width-13,14,WHITE,title,True,target) +
            setprop(target,'onRelease',function('',action)) +
            setprop(target,'onRollOver',function('',setprop(var('this'),'_alpha',75))) +
            setprop(target,'onRollOut',function('',setprop(var('this'),'_alpha',100))))


def row(section, name, reading, reference):
    entry = array(name,reading,reference)
    code = invoke(var(section),'push',entry)
    if section != 'instructions':
        code += skip_if(binary(reading,0x13,reference),invoke(var('differences'),'push',entry))
    return code


def start():
    return b''.join(put(key,array()) for key in ('checks','inventory','instructions','differences')) + put('passed',0)


def record(name, reference):
    result = concat('',var('answer'))
    # The display compares a reading only after the scenario has produced it.
    return (row('checks',name,result,reference) +
            skip_if(binary(result,0x13,reference)+op(0x12),put('passed',var('passed')+op(0x50))))


def workload():
    body = (put('sumValue',binary(var('sumValue'),0x0a,binary(var('counter'),0x0c,7))) +
            put('counter',var('counter')+op(0x51)) + binary(var('counter'),0x67,0))
    return (put('counter',4096) + put('sumValue',0) + put('tickStart',op(0x34)) +
            body + op(0x9d,pack('<h',-len(body)-5)) + put('tickTime',binary(op(0x34),0x0b,var('tickStart'))))


def dashboard(api, opcodes, tests):
    blocks = [push('actor')+op(0x25), put('section',0), put('pageIndex',0)]
    for code, action in opcodes.items():
        state = 'Compile only' if code in ('83','9A','2D') else 'Emitted'
        blocks.append(row('instructions','0x'+code+'    '+action,state,''))
    blocks.extend([
        put('sections',array(var('checks'),var('inventory'),var('instructions'),var('differences'))),
        put('headings',array('Functional tests','API catalogue','Action records',concat('Differences    /    ',get(var('differences'),'length')))),
        rect(ROOT,0,0,960,540,DARK,0),
        label('brand',550,94,22,510,25,WHITE,'Flash Studio    /    AVM1 Lab',True),
        label('versionTag',551,96,55,480,13,MUTED,'SWF 8     •     ActionScript 2     /     Runtime diagnostics'),
        label('perf',552,702,38,235,14,MINT,concat('4 096 iterations    ',var('tickTime'),' ms'),True),
        clip('bot',553,28,21),
    ])
    bot = var('bot')
    blocks.append(rect(bot,2,7,48,38,MINT,12) + rect(bot,8,14,36,22,DARK,7)
                  + rect(bot,16,19,4,11,MINT,2) + rect(bot,32,19,4,11,MINT,2)
                  + rect(bot,24,0,4,9,MINT,2) + rect(bot,21,-3,10,7,BLUE,3))
    bob = binary(21,0x0a,binary(method(var('Math'),'sin',binary(op(0x34),0x0d,450)),0x0c,3))
    blocks.append(setprop(bot,'onEnterFrame',function('',setprop(var('this'),'_y',bob))))
    for i,(title,value,color) in enumerate([
        ('Matching checks',concat(var('passed'),' / ',len(tests)),MINT),
        ('API member reads',sum(map(len,api.values())),BLUE),('Actions in movie',len(opcodes),WHITE)
    ]):
        x = 28+i*305
        blocks.extend([rect(ROOT,x,90,294,75,PANEL),rect(ROOT,x+13,103,4,49,color,2),
                       label('metric'+str(i),560+i,x+29,97,253,13,MUTED,title,True),
                       label('value'+str(i),570+i,x+28,116,253,26,color,value,True)])
    blocks.extend([rect(ROOT,28,180,904,285,PANEL),label('heading',601,42,188,525,17,WHITE,'',True),
                   label('col1',602,592,191,155,13,MUTED,'OBSERVED',True),
                   label('col2',603,752,191,160,13,MUTED,'PLAYER',True),
                   label('pageNo',604,555,485,153,14,MUTED)])
    code = put('itemsNow',get(var('sections'),var('section')))
    code += setprop(var('heading'),'text',get(var('headings'),var('section')))
    code += put('limitPage',method(var('Math'),'max',1,method(var('Math'),'ceil',binary(get(var('itemsNow'),'length'),0x0d,ROWS))))
    code += put('pageIndex',method(var('Math'),'max',0,method(var('Math'),'min',var('pageIndex'),var('limitPage')+op(0x51))))
    code += setprop(var('pageNo'),'text',concat('Page  ',var('pageIndex')+op(0x50),'  /  ',var('limitPage')))
    for i in range(ROWS):
        y = 225+i*33
        if not i%2:
            blocks.append(rect(ROOT,38,y-4,884,30,SUB,5))
        index = binary(binary(var('pageIndex'),0x0c,ROWS),0x0a,i)
        code += put('itemNow',get(var('itemsNow'),index))
        for column,(x,width,color) in enumerate([(45,540,WHITE),(592,154,MINT),(752,160,MUTED)]):
            key = 'cell'+str(i)+'_'+str(column)
            blocks.append(label(key,610+3*i+column,x,y,width,14,color))
            code += setprop(var(key),'text','')
            code += skip_if(var('itemNow')+op(0x12),setprop(var(key),'text',get(var('itemNow'),column)))
    blocks.append(function('refreshLab',code))
    reload = discard(call('refreshLab'))
    events = b''
    for index,(x,w,title,key) in enumerate([(28,105,'1    Tests',49),(143,130,'2    Catalogue',50),
                                           (283,120,'3    Bytecode',51),(413,132,'4    Differences',52),(705,105,'Previous',37),(821,111,'Next',39)]):
        action = (put('section',index)+put('pageIndex',0) if index < 4 else
                  put('pageIndex',var('pageIndex')+op(0x51 if index==4 else 0x50))) + reload
        blocks.append(button(index,x,w,title,action))
        events += skip_if(binary(method(var('Key'),'getCode'),0x49,key)+op(0x12),action)
    blocks.extend([function('onKeyDown',events),invoke(var('Key'),'addListener',ROOT),reload])
    return blocks
