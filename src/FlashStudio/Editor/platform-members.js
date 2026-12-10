// The core ActionScript API is available before an SDK has been installed.
const define = (base, instance, statics = []) => ({
    base,
    members: [instance, statics].flatMap((signatures, index) => signatures.map(detail => ({
        label: /^[\w$]+/.exec(detail)[0],
        detail,
        type: /^[\w$]+\(/.test(detail) ? "method" : "property",
        isPublic: true,
        isStatic: index === 1
    })))
});

const numeric = [
    "toExponential(fractionDigits:uint):String", "toFixed(fractionDigits:uint = 0):String",
    "toPrecision(precision:uint):String", "toString(radix:uint = 10):String", "toLocaleString():String"
];
const sequences = [
    "length:uint", "every(callback:Function, thisObject:* = null):Boolean",
    "filter(callback:Function, thisObject:* = null)", "forEach(callback:Function, thisObject:* = null):void",
    "join(separator:String = ','):String", "map(callback:Function, thisObject:* = null)",
    "push(...items):uint", "some(callback:Function, thisObject:* = null):Boolean"
];
const arrays = [
    ...sequences.map(signature => /^(?:map|filter)\(/.test(signature) ? signature + ":Array" : signature),
    "concat(...items):Array", "indexOf(searchElement:*, fromIndex:int = 0):int",
    "lastIndexOf(searchElement:*, fromIndex:int = 0x7fffffff):int",
    "pop():*", "reverse():Array", "shift():*", "slice(startIndex:int = 0, endIndex:int = 0x7fffffff):Array",
    "sort(...args):Array", "sortOn(fieldName:Object, options:Object = null):Array",
    "splice(startIndex:int, deleteCount:uint, ...items):Array", "unshift(...items):uint"
];
const vectors = [
    ...sequences.map(signature => /^(?:map|filter)\(/.test(signature) ? signature + ":Vector.<T>" : signature),
    "fixed:Boolean", "concat(...items):Vector.<T>", "indexOf(searchElement:T, fromIndex:int = 0):int",
    "lastIndexOf(searchElement:T, fromIndex:int = 0x7fffffff):int", "pop():T", "reverse():Vector.<T>",
    "shift():T", "slice(startIndex:int = 0, endIndex:int = 0x7fffffff):Vector.<T>",
    "sort(compareFunction:Function):Vector.<T>", "splice(startIndex:int, deleteCount:uint, ...items):Vector.<T>",
    "unshift(...items):uint", "insertAt(index:int, element:T):void", "removeAt(index:int):T"
];
const xml = [
    "attribute(attributeName:*):XMLList", "attributes():XMLList", "child(propertyName:Object):XMLList", "children():XMLList",
    "comments():XMLList", "contains(value:XML):Boolean", "copy():XML", "descendants(name:Object = '*'):XMLList",
    "elements(name:Object = '*'):XMLList", "hasComplexContent():Boolean", "hasSimpleContent():Boolean", "length():int",
    "localName():Object", "name():Object", "normalize():XML", "parent():*", "processingInstructions(name:String = '*'):XMLList",
    "text():XMLList", "toXMLString():String"
];

export default {
    Object: define("", ["constructor:Object", "hasOwnProperty(name:String):Boolean", "isPrototypeOf(theClass:Object):Boolean",
        "propertyIsEnumerable(name:String):Boolean", "setPropertyIsEnumerable(name:String, isEnum:Boolean = true):void",
        "toString():String", "toLocaleString():String", "valueOf():Object"], ["prototype:Object"]),
    String: define("Object", [
        "length:int", "charAt(index:Number = 0):String", "charCodeAt(index:Number = 0):Number", "concat(...args):String",
        "indexOf(val:String, startIndex:Number = 0):int", "lastIndexOf(val:String, startIndex:Number = 0x7fffffff):int",
        "localeCompare(other:String):int", "match(pattern:*):Array", "replace(pattern:*, replacement:Object):String",
        "search(pattern:*):int", "slice(startIndex:Number = 0, endIndex:Number = 0x7fffffff):String",
        "split(delimiter:*, limit:Number = 0x7fffffff):Array", "substr(startIndex:Number = 0, len:Number = 0x7fffffff):String",
        "substring(startIndex:Number = 0, endIndex:Number = 0x7fffffff):String",
        "toLowerCase():String", "toUpperCase():String", "toLocaleLowerCase():String", "toLocaleUpperCase():String",
        "valueOf():String"
    ], ["fromCharCode(...charCodes):String"]),
    Number: define("Object", [...numeric, "valueOf():Number"], ["MAX_VALUE:Number", "MIN_VALUE:Number", "NaN:Number",
        "NEGATIVE_INFINITY:Number", "POSITIVE_INFINITY:Number"]),
    int: define("Object", [...numeric, "valueOf():int"], ["MAX_VALUE:int", "MIN_VALUE:int"]),
    uint: define("Object", [...numeric, "valueOf():uint"], ["MAX_VALUE:uint", "MIN_VALUE:uint"]),
    Boolean: define("Object", ["valueOf():Boolean"]),
    Array: define("Object", arrays, ["CASEINSENSITIVE:uint", "DESCENDING:uint", "NUMERIC:uint", "RETURNINDEXEDARRAY:uint", "UNIQUESORT:uint"]),
    Vector: define("Object", vectors),
    Class: define("Object", ["prototype:Object"]),
    Function: define("Object", ["length:int", "prototype:Object", "apply(thisArg:* = null, argArray:* = null):*",
        "call(thisArg:* = null, ...args):*"]),
    Date: define("Object", ["time:Number", "fullYear:Number", "month:Number", "date:Number",
        "hours:Number", "minutes:Number", "seconds:Number", "getTime():Number", "getFullYear():Number",
        "setTime(time:Number):Number", "valueOf():Number"], ["parse(date:String):Number", "UTC(year:Number, month:Number, ...args):Number"]),
    Error: define("Object", ["errorID:int", "message:String", "name:String", "getStackTrace():String"]),
    RegExp: define("Object", ["source:String", "global:Boolean", "ignoreCase:Boolean", "multiline:Boolean", "dotall:Boolean",
        "extended:Boolean", "lastIndex:Number", "exec(str:String):Object", "test(str:String):Boolean"]),
    Namespace: define("Object", ["prefix:*", "uri:String"]),
    QName: define("Object", ["localName:String", "uri:String"]),
    XML: define("Object", [...xml, "appendChild(child:Object):XML", "prependChild(child:Object):XML",
        "replace(propertyName:Object, value:XML):XML", "setChildren(value:Object):XML"],
        ["ignoreComments:Boolean", "ignoreProcessingInstructions:Boolean", "ignoreWhitespace:Boolean", "prettyPrinting:Boolean", "prettyIndent:int"]),
    XMLList: define("Object", xml.map(signature => /^(?:copy|normalize)\(/.test(signature) ? signature + "List" : signature)),
    Math: define("", [], [
        ...["E", "LN10", "LN2", "LOG10E", "LOG2E", "PI", "SQRT1_2", "SQRT2"].map(label => label + ":Number"),
        ...["abs", "acos", "asin", "atan", "ceil", "cos", "exp", "floor", "log", "round", "sin", "sqrt", "tan"]
            .map(label => label + "(x:Number):Number"),
        "atan2(y:Number, x:Number):Number", "max(x:Number = -Infinity, y:Number = -Infinity, ...rest):Number",
        "min(x:Number = Infinity, y:Number = Infinity, ...rest):Number", "pow(x:Number, y:Number):Number", "random():Number"
    ]),
    JSON: define("", [], ["parse(text:String, reviver:Function = null):Object",
        "stringify(value:Object, replacer:* = null, space:* = null):String"]),
    "flash.events.EventDispatcher": define("Object", [
        "addEventListener(type:String, listener:Function, useCapture:Boolean = false, priority:int = 0, useWeakReference:Boolean = false):void",
        "dispatchEvent(event:flash.events.Event):Boolean", "hasEventListener(type:String):Boolean",
        "removeEventListener(type:String, listener:Function, useCapture:Boolean = false):void", "willTrigger(type:String):Boolean"
    ]),
    "flash.display.DisplayObject": define("flash.events.EventDispatcher", [
        "alpha:Number", "height:Number", "name:String", "parent:flash.display.DisplayObjectContainer", "rotation:Number",
        "scaleX:Number", "scaleY:Number", "stage:flash.display.Stage", "visible:Boolean", "width:Number", "x:Number", "y:Number",
        "localToGlobal(point:flash.geom.Point):flash.geom.Point", "globalToLocal(point:flash.geom.Point):flash.geom.Point"
    ]),
    "flash.display.InteractiveObject": define("flash.display.DisplayObject", ["mouseEnabled:Boolean"]),
    "flash.display.DisplayObjectContainer": define("flash.display.InteractiveObject", [
        "mouseChildren:Boolean", "numChildren:int", "addChild(child:flash.display.DisplayObject):flash.display.DisplayObject",
        "getChildAt(index:int):flash.display.DisplayObject", "getChildByName(name:String):flash.display.DisplayObject",
        "removeChild(child:flash.display.DisplayObject):flash.display.DisplayObject"
    ]),
    "flash.display.Sprite": define("flash.display.DisplayObjectContainer", ["buttonMode:Boolean", "graphics:flash.display.Graphics"]),
    "flash.display.MovieClip": define("flash.display.Sprite", ["currentFrame:int", "currentLabel:String", "totalFrames:int",
        "gotoAndPlay(frame:Object, scene:String = null):void", "gotoAndStop(frame:Object, scene:String = null):void",
        "nextFrame():void", "play():void", "prevFrame():void", "stop():void"]),
    "flash.utils.ByteArray": define("Object", ["bytesAvailable:uint", "endian:String", "length:uint", "position:uint",
        "clear():void", "readByte():int", "readBoolean():Boolean", "readDouble():Number", "readInt():int", "readUnsignedInt():uint",
        "readUTF():String", "readUTFBytes(length:uint):String", "writeByte(value:int):void", "writeBoolean(value:Boolean):void",
        "writeDouble(value:Number):void", "writeInt(value:int):void", "writeUnsignedInt(value:uint):void", "writeUTF(value:String):void",
        "writeUTFBytes(value:String):void"])
};
