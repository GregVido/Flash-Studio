#include "WebExport.hpp"
#include "ActionScript.hpp"
#include "WebConstants.hpp"
#include "WebEvents.hpp"

#include <cctype>
#include <charconv>
#include <cmath>
#include <format>
#include <limits>

namespace flash::web
{
namespace
{
constexpr std::string_view loop_guard =
    "if ((++loopCount & 4095) === 0 && performance.now() > loopDeadline) throw new Error(\"ActionScript: boucle trop longue\");";

bool word_start(char c) { return std::isalpha(static_cast<unsigned char>(c)) || c == '_' || c == '$'; }
bool digit(char c) { return c >= '0' && c <= '9'; }
bool word_part(char c) { return word_start(c) || digit(c); }

bool in(std::string_view value, std::initializer_list<std::string_view> options)
{
    return std::ranges::find(options, value) != options.end();
}

bool browser_type(std::string_view name)
{
    return in(name, {"Sprite", "MovieClip", "Scene", "FrameLabel", "Shape", "SimpleButton", "Bitmap", "BitmapData", "GlowFilter", "BlurFilter",
        "GraphicsPath", "GraphicsTrianglePath", "GraphicsSolidFill", "GraphicsEndFill", "GraphicsBitmapFill", "GraphicsGradientFill", "GraphicsStroke",
        "DropShadowFilter", "BevelFilter", "GradientGlowFilter", "GradientBevelFilter", "DisplacementMapFilter", "ColorMatrixFilter", "ConvolutionFilter", "Timer", "Point", "Rectangle", "Matrix", "ColorTransform", "EventDispatcher",
        "TextField", "TextFormat", "TextRun", "TextLineMetrics", "StaticText", "TextSnapshot", "StyleSheet", "Font", "ByteArray", "LocalConnection", "URLRequest", "URLRequestHeader",
        "URLVariables", "URLLoader", "URLStream", "NetConnection", "NetStream", "NetStreamInfo", "NetStreamPlayOptions", "Responder",
        "GroupSpecifier", "NetGroup", "NetGroupInfo", "NetStreamMulticastInfo", "SecureSocket", "FileReferenceList",
        "X500DistinguishedName", "X509Certificate", "JPEGLoaderContext", "ApplicationInstaller", "AuthorizedFeatures",
        "AuthorizedFeaturesLoader", "SystemUpdater", "WorkerDomain", "Worker", "MessageChannel", "SecurityDomain",
        "Socket", "XMLSocket", "Sound", "SoundTransform", "SoundLoaderContext", "AVPlayState",
        "H264VideoStreamSettings", "VideoStreamSettings", "NetMonitor",
        "AVABRParameters", "AVABRProfileInfo", "AVCaptionStyle", "AVCuePoint", "AVInsertionResult", "AVNetworkingParams",
        "AVPeriodInfo", "AVResult", "AVTagData", "AVTimeline", "AVTrackInfo", "ID3Info", "MicrophoneEnhancedOptions",
        "TimeRange", "ReplaceTimeRange",
        "DRMContentData", "DRMDeviceGroup", "DRMManager", "DRMPlaybackTimeWindow", "DRMVoucher", "VoucherAccessInfo",
        "AVSource", "AVSegmentedSource", "AVStream", "AVURLLoader", "AVURLStream",
        "AudioDeviceManager", "StageVideo",
        "PSDKEvent", "PSDKEventDispatcher", "PSDKEventTargetInterface", "TimelineItem", "AdBreakPlaybackEvent", "AdClickEvent",
        "AdPlaybackEvent", "DRMMetadataInfoEvent", "LoadInformationEvent", "MediaPlayerItemEvent", "MediaPlayerStatusChangeEvent", "NotificationEvent",
        "PauseAtPeriodEnd", "PlaybackRateEvent", "ProfileEvent", "ReservationEvent", "SeekEvent", "SizeAvailableEvent", "TimeChangeEvent", "TimedMetadataEvent",
        "TimedEvent", "TimelineEvent", "Placement", "Reservation", "Opportunity", "Timeline", "ShimTimelineMarker", "TimelineMarker", "AdAsset", "Ad", "AdBreak",
        "AdBannerAsset", "AdTimelineItem", "AdBreakTimelineItem", "AdClick", "AdBreakPlacement", "DeleteRangeTimelineOperation", "TimelineOperation",
        "CustomAdHandlerClient", "ShimCustomAdHandler", "ShimContentFactory", "ShimContentTracker", "AdPolicyInfo", "ShimAdPolicySelector",
        "OpportunityGeneratorClient", "ShimOpportunityGenerator", "ContentResolverClient", "ShimContentResolver",
        "MediaResource", "ABRControlParameters", "BufferControlParameters", "CustomRangeMetadata", "BillingMetricsConfiguration",
        "MediaPlayerItemConfig", "Version", "Profile", "Track", "AudioTrack", "ClosedCaptionsTrack", "Metadata", "TimedMetadata",
        "AdvertisingMetadata", "AuditudeSettings", "Notification", "NetworkConfiguration", "TagDecoder",
        "TextExtent", "CSMSettings", "CompositionAttributeRange", "JPEGXREncoderOptions", "AVLoader",
        "Shader", "ShaderData", "ShaderJob", "ShaderParameter", "ShaderInput", "GraphicsShaderFill", "ShaderFilter",
        "ActionGenerator", "AutomationAction", "KeyboardAutomationAction", "MouseAutomationAction", "StageCapture", "Configuration",
        "ProductManager", "CustomActions", "XMLUI", "Mutex", "Condition", "Clipboard", "DRMManagerError", "PrintJob", "PrintJobOptions",
        "Telemetry", "StackFrame", "Sample", "NewObjectSample", "DeleteObjectSample", "Accelerometer", "Geolocation", "Trace",
        "Loader", "LoaderContext", "ApplicationDomain", "XML", "XMLList", "Dictionary", "FileReference", "Camera", "Microphone", "Video",
        "FileFilter", "JPEGEncoderOptions", "PNGEncoderOptions", "QName", "Namespace", "Matrix3D", "Vector3D", "PerspectiveProjection",
        "Stage3D", "Context3D", "VertexBuffer3D", "IndexBuffer3D", "Program3D", "IOError", "EOFError",
        "TextureBase", "Texture", "RectangleTexture", "CubeTexture", "VideoTexture",
        "XMLNode", "XMLDocument", "LocaleID", "StringTools", "Collator", "NumberFormatter", "NumberParseResult",
        "CurrencyFormatter", "CurrencyParseResult", "DateTimeFormatter",
        "FontDescription", "ElementFormat", "FontMetrics", "TextElement", "GroupElement", "GraphicElement", "TextBlock",
        "TabStop", "SpaceJustifier", "EastAsianJustifier", "ContextMenu", "ContextMenuItem", "ContextMenuBuiltInItems", "ContextMenuClipboardItems",
        "MouseCursorData", "GameInput", "GameInputDevice", "GameInputControl", "AccessibilityProperties", "AccessibilityImplementation"});
}

bool flash_event(std::string_view name)
{
    return flash_event_type(name);
}

bool flash_contract(std::string_view name)
{
    return in(name, {"DisplayObject", "InteractiveObject", "DisplayObjectContainer", "BitmapFilter",
        "IBitmapDrawable", "IDrawCommand", "Graphics", "IGraphicsData", "IGraphicsFill", "IGraphicsPath", "IGraphicsStroke", "Transform",
        "IEventDispatcher", "IDataInput", "IDataOutput", "IExternalizable", "ContentElement", "TextLine", "TextLineMirrorRegion", "TextJustifier",
        "IDynamicPropertyOutput", "IDynamicPropertyWriter",
        "UncaughtErrorEvents", "LoaderInfo", "ISimpleTextSelection", "ISearchableText", "IIMEClient", "NativeMenuItem", "AVM1Movie"});
}

bool language_error(std::string_view name)
{
    return in(name, {"Error", "EvalError", "RangeError", "ReferenceError", "SyntaxError", "TypeError", "URIError",
        "ArgumentError", "DefinitionError", "SecurityError", "UninitializedError", "VerifyError"});
}

std::vector<std::string_view> scan(std::string_view source)
{
    if (source.size() > 256 * 1024)
        throw std::runtime_error("Corps ActionScript trop long pour la conversion.");
    std::vector<std::string_view> tokens;
    for (std::size_t i = 0; i < source.size();)
    {
        const auto start = i;
        const auto first = source[i++];
        if (std::isspace(static_cast<unsigned char>(first)))
            continue;
        if (source.substr(start).starts_with("//"))
        {
            const auto end = source.find('\n', start);
            i = end == std::string_view::npos ? source.size() : end;
            continue;
        }
        if (first == '"' || first == '\'')
        {
            while (i < source.size() && source[i] != first)
            {
                if (source[i++] == '\\' && i < source.size())
                    ++i;
            }
            if (i == source.size())
                throw std::runtime_error("Chaîne ActionScript incomplète.");
            ++i;
        }
        else if (word_start(first))
        {
            while (i < source.size() && word_part(source[i]))
                ++i;
        }
        else if (digit(first) || (first == '.' && i < source.size() && digit(source[i])))
        {
            if (first == '0' && i < source.size() && (source[i] == 'x' || source[i] == 'X'))
            {
                ++i;
                while (i < source.size() && std::isxdigit(static_cast<unsigned char>(source[i])))
                    ++i;
            }
            else
            {
                while (i < source.size() && digit(source[i]))
                    ++i;
                if (first != '.' && i < source.size() && source[i] == '.')
                {
                    ++i;
                    while (i < source.size() && digit(source[i]))
                        ++i;
                }
                if (i < source.size() && (source[i] == 'e' || source[i] == 'E'))
                {
                    ++i;
                    if (i < source.size() && (source[i] == '+' || source[i] == '-'))
                        ++i;
                    while (i < source.size() && digit(source[i]))
                        ++i;
                }
            }
        }
        else
        {
            constexpr std::string_view operators[]{"===", "!==", ">>>", "<<", ">>", "==", "!=", "<=", ">=",
                "&&", "||", "++", "--", "+=", "-=", "*=", "/=", "%=", "|=", "&=", "^="};
            for (const auto op : operators)
                if (source.substr(start).starts_with(op))
                {
                    i = start + op.size();
                    break;
                }
        }
        tokens.push_back(source.substr(start, i - start));
    }
    return tokens;
}

std::string convert(std::string_view type, std::string value)
{
    if (type == "int") return "((" + value + ") | 0)";
    if (type == "uint") return "((" + value + ") >>> 0)";
    if (type == "String") return "clip.string(" + value + ')';
    if (type == "Number" || type == "Boolean") return std::string(type) + '(' + value + ')';
    return value;
}

std::string default_value(std::string_view type)
{
    if (type == "*") return "undefined";
    if (type == "Boolean") return "false";
    if (type == "Number") return "NaN";
    if (type == "int" || type == "uint") return "0";
    return "null";
}

unsigned precedence(std::string_view op)
{
    if (in(op, {"=", "+=", "-=", "*=", "/=", "%=", "|=", "&=", "^="})) return 1;
    if (op == "?") return 2;
    if (op == "||") return 3;
    if (op == "&&") return 4;
    if (op == "|") return 5;
    if (op == "^") return 6;
    if (op == "&") return 7;
    if (in(op, {"==", "!=", "===", "!=="})) return 8;
    if (in(op, {"<", "<=", ">", ">=", "as", "is", "in", "instanceof"})) return 9;
    if (in(op, {"<<", ">>", ">>>"})) return 10;
    if (op == "+" || op == "-") return 11;
    if (in(op, {"*", "/", "%"})) return 12;
    return 0;
}

struct Expression
{
    std::string text;
    std::string_view type;
    bool writable = false;
    std::string index_arguments;
};

class Compiler
{
    std::vector<std::string_view> tokens_;
    const WebScope& scope_;
    std::set<std::string, std::less<>> platform_types_;
    std::string platform_name(std::string_view name)
    {
        // Record only resolved platform bindings, never string constants,
        // local identifiers or user-defined classes with a matching name.
        if (scope_.wasm) platform_types_.emplace(name.substr(name.find_last_of('.') + 1));
        return json_string(name);
    }
    std::map<std::string_view, std::string_view> locals_;
    std::size_t cursor_{};
    unsigned depth_{}, loops_{}, switches_{}, indent_{};
    unsigned closures_{};
    bool called_super_{};
    bool sets_xml_namespace_{};
    std::string_view return_type_;
    std::string body_;

    struct Nest
    {
        unsigned& depth;
        explicit Nest(unsigned& depth) : depth(depth)
        {
            if (++depth > 64)
                throw std::runtime_error("Imbrication ActionScript trop profonde.");
        }
        ~Nest() { --depth; }
    };

    std::string_view peek(std::size_t offset = 0) const
    {
        return cursor_ + offset < tokens_.size() ? tokens_[cursor_ + offset] : std::string_view{};
    }
    std::string_view take() { const auto value = peek(); if (!value.empty()) ++cursor_; return value; }
    bool eat(std::string_view value) { if (peek() != value) return false; ++cursor_; return true; }
    [[noreturn]] void fail(std::string_view detail)
    {
        throw std::runtime_error(std::format("{} près de « {:.60} ».", detail, peek()));
    }
    void expect(std::string_view value) { if (!eat(value)) fail(std::format("Élément attendu : {}", value)); }
    std::string_view name(bool lexical = false)
    {
        const auto value = take();
        if (value.empty() || !word_start(value.front()) || (!lexical && in(value, {"constructor", "prototype", "__proto__"})))
            fail("Identifiant à porter");
        return value;
    }
    std::string_view type()
    {
        if (eat("*")) return "*";
        auto value = name();
        while (eat("."))
        {
            if (value == "Vector" && eat("<"))
            {
                vector_parameter();
                return "Vector";
            }
            value = name();
        }
        return value;
    }
    std::string vector_parameter()
    {
        std::string element;
        if (eat("*")) element = "*";
        else
        {
            element = name();
            while (eat("."))
            {
                if (in(element, {"Vector", "__AS3__.vec.Vector"}) && eat("<"))
                {
                    element = "Vector.<" + vector_parameter() + '>';
                    break;
                }
                element += '.' + std::string(name());
            }
        }
        if (peek() == ">>" || peek() == ">>>")
            tokens_[cursor_].remove_prefix(1);
        else expect(">");
        return element;
    }
    std::string qualified_class(std::string_view first)
    {
        std::string path(first), chosen;
        if (scope_.types.contains(path))
            chosen = path;
        if (!scope_.package.empty() && scope_.types.contains(scope_.package + '.' + path))
            chosen = scope_.package + '.' + path;
        if (first == std::string_view(scope_.owner).substr(scope_.owner.find_last_of('.') + 1))
            chosen = scope_.owner;
        std::size_t length = 0;
        for (std::size_t next = 0; peek(next) == "." && !peek(next + 1).empty() && word_start(peek(next + 1).front()); next += 2)
        {
            path += '.' + std::string(peek(next + 1));
            if (scope_.types.contains(path))
            {
                chosen = path;
                length = next + 2;
            }
        }
        cursor_ += length;
        if (chosen.empty() && !scope_.methods.contains(first) && !scope_.fields.contains(first) && !scope_.statics.contains(first))
            for (const auto& candidate : scope_.types)
                if (std::string_view(candidate).substr(candidate.find_last_of('.') + 1) == first)
                {
                    if (!chosen.empty()) return {};
                    chosen = candidate;
                }
        return chosen;
    }
    std::string new_native_name(std::string_view first)
    {
        std::string name(first);
        while (eat("."))
            name += '.' + std::string(this->name());
        return name;
    }
    void line(std::string_view value)
    {
        if (body_.size() > 131072) fail("Fonction JavaScript trop longue");
        body_ += std::string(indent_ * 4, ' ') + std::string(value) + '\n';
    }

    std::string arguments(std::string_view close)
    {
        std::string items;
        if (eat(close)) return items;
        do
        {
            if (!items.empty()) items += ", ";
            items += expression().text;
        } while (eat(","));
        expect(close);
        return items;
    }

    Expression primary()
    {
        const auto token = peek();
        if (eat("function")) return {closure()};
        if (eat("("))
        {
            auto value = expression();
            expect(")");
            value.text = '(' + value.text + ')';
            return value;
        }
        if (eat("[")) return {'[' + arguments("]") + ']'};
        if (eat("{"))
        {
            std::string literal = "({";
            if (!eat("}"))
            {
                do
                {
                    if (literal.size() > 2) literal += ", ";
                    const auto key = peek();
                    if (key.empty()) fail("Propriété d’objet attendue");
                    const auto quoted = key.front() == '"' || key.front() == '\'';
                    literal += '[' + (quoted ? std::string(take()) : json_string(name())) + "]: ";
                    expect(":");
                    literal += expression().text;
                } while (eat(","));
                expect("}");
            }
            return {literal + "})"};
        }
        if (eat("new"))
        {
            if (eat("("))
            {
                auto value = expression().text;
                expect(")");
                expect("(");
                auto args = arguments(")");
                return {"clip.construct(" + value + (args.empty() ? "" : ", " + args) + ')'};
            }
            const auto first = name(locals_.contains(peek()));
            if (first == "Vector" && eat("."))
            {
                expect("<");
                const auto element = vector_parameter();
                expect("(");
                const auto args = arguments(")");
                return {"clip.vector(" + json_string(element) + (args.empty() ? "" : ", " + args) + ')'};
            }
            const auto local = first == "this" || locals_.contains(first);
            const auto known_class = local ? std::string{} : qualified_class(first);
            if (local || (known_class.empty() && (scope_.fields.contains(first) || scope_.statics.contains(first))))
            {
                auto value = first == "this" ? std::string(closures_ ? "this" : "clip.view") : locals_.contains(first) ? "$" + std::string(first) :
                    (scope_.fields.contains(first) && !scope_.static_method ? "clip.view[" : "clip.staticView[") + json_string(first) + ']';
                for (;;)
                {
                    if (eat(".")) value += '[' + json_string(name()) + ']';
                    else if (eat("["))
                    {
                        value = "clip.getIndex(" + value + ", " + expression().text + ')';
                        expect("]");
                    }
                    else break;
                }
                expect("(");
                auto args = arguments(")");
                return {"clip.construct(" + value + (args.empty() ? "" : ", " + args) + ')'};
            }
            const auto type_name = known_class.empty() ? new_native_name(first) : known_class;
            expect("(");
            if (!known_class.empty())
            {
                auto args = arguments(")");
                return {"clip.create(" + json_string(type_name) + (args.empty() ? "" : ", " + args) + ')'};
            }
            if (flash_event(type_name))
            {
                const auto event = std::string_view(type_name).substr(type_name.find_last_of('.') + 1);
                auto args = arguments(")");
                return {"clip.event(" + json_string(event) + (args.empty() ? "" : ", " + args) + ')'};
            }
            if (type_name == "Object")
                return {"clip.object(" + arguments(")") + ')'};
            if (in(type_name, {"Array", "Date", "RegExp"}) || language_error(type_name))
                return {"new (clip.nativeSymbol(" + json_string(type_name) + "))(" + arguments(")") + ')'};
            if (std::string_view(type_name).starts_with("com.adobe.tvsdk."))
                return {"new (clip.nativeSymbol(" + json_string(type_name) + "))(" + arguments(")") + ')'};
            const auto native = std::string_view(type_name).substr(type_name.find_last_of('.') + 1);
            if (browser_type(native) && (native == type_name || std::string_view(type_name).starts_with("flash.") ||
                std::string_view(type_name).starts_with("adobe.utils.")))
            {
                auto args = arguments(")");
                return {"clip.native(" + platform_name(native) + (args.empty() ? "" : ", " + args) + ')'};
            }
            fail(std::format("Construction de {} à porter", type_name));
        }
        if (!token.empty() && (token.front() == '"' || token.front() == '\''))
            return {std::string(take())};
        if (!token.empty() && (digit(token.front()) || token.front() == '.'))
        {
            if (token.starts_with("0x") || token.starts_with("0X"))
            {
                if (token.size() == 2) fail("Nombre hexadécimal incomplet");
            }
            else
            {
                double value{};
                const auto end = token.data() + token.size();
                const auto read = std::from_chars(token.data(), end, value);
                if (read.ec != std::errc{} || read.ptr != end || (token.size() > 1 && token.front() == '0' && digit(token[1])))
                    fail("Nombre ActionScript à porter");
            }
            return {std::string(take())};
        }
        auto id = name(locals_.contains(peek()));
        if (id == "avm2" && peek() == "." && peek(1) == "intrinsics" && peek(2) == "." && peek(3) == "memory")
        {
            take(); take(); take(); take();
            expect(".");
            const auto operation = name();
            if (!in(operation, {"li8", "li16", "li32", "lf32", "lf64", "si8", "si16", "si32", "sf32", "sf64"}))
                fail("Instruction de mémoire du domaine non reconnue");
            return {"clip.memory[" + json_string(operation) + ']'};
        }
        if (id == "Vector" && eat("."))
        {
            expect("<");
            auto element = vector_parameter();
            return {"clip.vectorType(" + json_string(element) + ')'};
        }
        if (scope_.lowered_flow && id.starts_with("__flashstudio") && peek() == "(")
        {
            if (id == "__flashstudioEnumerationNext") return {"clip.enumerationNext"};
            if (id == "__flashstudioEnumerationValue") return {"clip.enumerationValue"};
            if (id == "__flashstudioPushWith") return {"clip.pushWith"};
            if (id == "__flashstudioWithObject") return {"clip.withObject"};
            if (id == "__flashstudioWithGet") return {"clip.withGet"};
            if (id == "__flashstudioCheckFilter") return {"clip.checkFilter"};
            if (id == "__flashstudioApplyType") return {"clip.applyType"};
        }
        if (id.starts_with("__flashstudio") && peek() == "(")
        {
            if (id == "__flashstudioMultiplyInt") return {"clip.multiplyInt"};
            if (id == "__flashstudioHasNext") return {"clip.hasNext"};
            if (id == "__flashstudioEscapeXml") return {"clip.escapeXml"};
            if (id == "__flashstudioCoerceString") return {"clip.string"};
            if (id == "__flashstudioCoerceObject") return {"clip.coerceObject"};
            if (id == "__flashstudioNonNull") return {"clip.nonNull"};
        }
        if (in(id, {"true", "false", "null", "undefined", "NaN", "Infinity"})) return {std::string(id)};
        if (id == "this") return {closures_ ? "this" : "clip.self"};
        if (id == "Vector" && scope_.lowered_flow) return {"clip.vectorBase"};
        if (id == "super") return {"clip.superView"};
        if (id == "trace") return {"console.log"};
        if (in(id, {"Array", "Date", "RegExp"}) || language_error(id) || (id == "Class" && peek() != "("))
            return {"clip.nativeSymbol(" + json_string(id) + ')'};
        if (id == "Number" && peek() != "(")
            return {"clip.nativeSymbol(\"Number\")"};
        if (in(id, {"Math", "parseInt", "parseFloat", "isNaN", "isFinite", "Boolean", "Number", "String",
            "encodeURI", "decodeURI", "encodeURIComponent", "decodeURIComponent", "escape", "unescape"}))
            return {std::string(id)};
        if (id == "Object" && !locals_.contains(id) && !scope_.fields.contains(id) && !scope_.statics.contains(id) &&
            qualified_class(id).empty())
            return {"clip.object"};
        if (id == "int" || id == "uint")
        {
            if (eat("."))
            {
                const auto field = name();
                if (field == "MIN_VALUE") return {id == "int" ? "-2147483648" : "0"};
                if (field == "MAX_VALUE") return {id == "int" ? "2147483647" : "4294967295"};
                fail("Constante entière à porter");
            }
            if (!eat("("))
                return {id == "int" ? "clip.int" : "clip.uint"};
            auto value = convert(id, expression().text);
            expect(")");
            return {std::move(value)};
        }
        if (const auto local = locals_.find(id); local != locals_.end())
            return {"$" + std::string(id), local->second, true};
        if (const auto known = qualified_class(id); !known.empty())
            return {"clip.type(" + json_string(known) + ')'};
        if (peek() == ".")
        {
            std::string qualified(id);
            for (std::size_t offset = 0; offset < 24 && peek(offset) == "." && !peek(offset + 1).empty();
                offset += 2)
            {
                qualified += '.';
                qualified += peek(offset + 1);
                if (qualified.starts_with("com.adobe.tvsdk.") && peek(offset + 1).front() >= 'A' && peek(offset + 1).front() <= 'Z')
                {
                    for (std::size_t i = 0; i < offset + 2; ++i) take();
                    return {"clip.nativeSymbol(" + json_string(qualified) + ')'};
                }
                if (const auto platform = flash_constant_type(qualified); !platform.empty())
                {
                    for (std::size_t i = 0; i < offset + 2; ++i) take();
                    return {"clip.nativeSymbol(" + platform_name(platform) + ')'};
                }
            }
        }
        if (id == "flash" || id == "adobe")
        {
            expect(".");
            const auto package = name();
            if (id == "adobe" ? package != "utils" : !in(package, {"events", "errors", "external", "net", "utils", "display", "display3D", "filters",
                "system", "media", "text", "geom", "ui", "xml", "globalization", "accessibility", "automation", "concurrent", "desktop",
                "printing", "profiler", "sampler", "sensors", "security", "trace"}))
                fail("Paquet Flash à porter");
            expect(".");
            id = name();
            if (((package == "text" && in(id, {"engine", "ime"})) || (package == "display3D" && id == "textures")) && eat("."))
            {
                id = name();
            }
        }
        if (flash_event(id) && eat("."))
            return {"clip.nativeClass(" + json_string(id) + ")[" + json_string(name()) + ']'};
        if (in(id, {"JSON", "ObjectEncoding", "GradientType", "URLRequestMethod", "URLLoaderDataFormat", "Endian", "SoundMixer", "Security", "IME",
            "StageScaleMode", "StageAlign", "StageQuality", "TextFieldType", "TextFieldAutoSize", "BlendMode", "Mouse", "Keyboard", "Multitouch", "navigateToURL", "getTimer",
            "setTimeout", "clearTimeout", "setInterval", "clearInterval", "registerClassAlias", "getClassByAlias",
            "startSampling", "pauseSampling", "stopSampling", "clearSamples", "getSamples", "getSampleCount",
            "BitmapFilterType", "DisplacementMapFilterMode", "CapsStyle", "JointStyle", "LineScaleMode", "TextFormatAlign",
            "ApplicationDomain", "getDefinitionByName", "getQualifiedClassName", "describeType", "System", "Capabilities", "ExternalInterface", "BitmapDataChannel",
            "Utils3D", "SharedObject", "Context3DRenderMode", "Context3DProfile", "Context3DClearMask",
            "Context3DTriangleFace", "Context3DVertexBufferFormat", "EventPhase", "Accessibility", "TextRenderer"}))
            return {"clip.nativeSymbol(" + platform_name(id) + ')'};
        if (id == "Function" && peek() != "(")
            return {"clip.nativeSymbol(\"Function\")"};
        if (in(id, {"XML", "XMLList"}) && peek() == "(")
        {
            expect("(");
            auto args = arguments(")");
            return {"clip.native(" + json_string(id) + (args.empty() ? "" : ", " + args) + ')'};
        }
        if ((browser_type(id) || flash_event(id) || flash_contract(id) ||
            in(id, {"Class", "Function", "SharedObject"})) && peek() == "(")
        {
            expect("(");
            auto value = expression().text;
            expect(")");
            return {"clip.cast(" + value + ", " + json_string(id) + ')'};
        }
        if (browser_type(id) || flash_event(id) || flash_contract(id))
            return {"clip.nativeClass(" + json_string(id) + ')'};
        if (scope_.static_method && scope_.statics.contains(id))
            return {"clip.staticView[" + json_string(id) + ']', {}, true};
        if (!scope_.static_method && (scope_.fields.contains(id) || scope_.methods.contains(id) ||
            in(id, {"stage", "parent", "root", "currentFrame", "totalFrames", "currentFrameLabel", "currentLabel", "currentLabels",
                "currentScene", "scenes", "framesLoaded", "isPlaying", "nextScene", "prevScene",
                "addEventListener", "removeEventListener", "dispatchEvent", "hasEventListener", "willTrigger",
                "play", "stop", "gotoAndPlay", "gotoAndStop", "nextFrame", "prevFrame", "addFrameScript", "loaderInfo", "tabChildren",
                "numChildren", "addChild", "addChildAt", "removeChild", "removeChildAt", "removeChildren",
                "getChildAt", "getChildByName", "getChildIndex", "getObjectsUnderPoint", "areInaccessibleObjectsUnderPoint", "stopAllMovieClips",
                "setChildIndex", "swapChildren", "swapChildrenAt", "contains", "graphics", "mouseX", "mouseY",
                "getBounds", "getRect", "hitTestPoint", "hitTestObject", "localToGlobal", "globalToLocal", "local3DToGlobal", "globalToLocal3D",
                "cacheAsBitmap", "contextMenu", "mouseEnabled", "mouseChildren", "buttonMode", "useHandCursor", "name", "x", "y", "alpha", "visible",
                "tabEnabled", "tabIndex", "focusRect", "doubleClickEnabled", "needsSoftKeyboard",
                "enabled", "trackAsMenu", "hitArea", "soundTransform", "scrollRect", "scale9Grid", "opaqueBackground",
                "softKeyboardInputAreaOfInterest", "requestSoftKeyboard",
                "width", "height", "scaleX", "scaleY", "rotation", "rotationZ", "filters", "blendMode", "transform",
                "setSelection", "caretIndex", "selectionBeginIndex", "selectionEndIndex",
                "appendText", "replaceText", "replaceSelectedText", "setTextFormat", "getTextFormat", "getTextRuns", "getRawText",
                "getXMLText", "insertXMLText", "defaultTextFormat", "restrict", "scrollH", "scrollV", "maxScrollH", "maxScrollV", "bottomScrollV",
                "connect", "close", "connected", "flush", "bytesAvailable", "bytesPending", "endian", "send"})))
            return {"clip.view[" + json_string(id) + ']', {}, true};
        if (scope_.statics.contains(id))
            return {"clip.staticView[" + json_string(id) + ']', {}, true};
        if (const auto platform = flash_constant_type(id); !platform.empty())
            return {"clip.nativeSymbol(" + platform_name(platform) + ')'};
        fail(std::format("Référence {} à porter", id));
    }

    Expression unary()
    {
        const Nest nest(depth_);
        if (in(peek(), {"!", "-", "+", "~", "typeof", "delete"}))
        {
            const auto op = take();
            const auto value = unary();
            if (op == "delete" && !value.index_arguments.empty())
                return {"clip.deleteIndex(" + value.index_arguments + ')'};
            if (op == "delete" && (!value.writable || !value.text.ends_with(']'))) fail("Propriété à supprimer attendue");
            return {"(" + std::string(op) + " " + value.text + ')'};
        }
        auto value = primary();
        for (;;)
        {
            if (eat("."))
            {
                if (eat("."))
                {
                    const auto key = eat("*") ? "*" : name();
                    value = {value.text + ".descendants(" + json_string(key) + ')'};
                    continue;
                }
                const auto attribute = eat("@");
                if (!attribute && eat("prototype"))
                {
                    value = {"clip.classPrototype(" + value.text + ')'};
                    continue;
                }
                const auto key = eat("*") ? "*" : name();
                if (value.text == "clip.self") value.text = "clip.view";
                if (!attribute && in(key, {"sort", "sortOn", "insertAt", "removeAt"}))
                {
                    auto operands = value.text + ", " + json_string(key);
                    value = {"clip.getIndex(" + operands + ')', {}, true, std::move(operands)};
                }
                else
                    value = {value.text + '[' + json_string((attribute ? "@" : "") + std::string(key)) + ']', {}, true};
            }
            else if (eat("["))
            {
                auto key = expression();
                expect("]");
                if ((value.type == "Array" && (in(key.type, {"int", "uint", "Number"}) ||
                    (!key.text.empty() && std::ranges::all_of(key.text, digit)))) ||
                    value.type == "String" || value.type == "flash.utils.ByteArray")
                    value = {value.text + '[' + key.text + ']', {}, true};
                else
                {
                    auto operands = value.text + ", " + key.text;
                    value = {"clip.getIndex(" + operands + ')', {}, true, std::move(operands)};
                }
            }
            else if (eat("("))
                value = {(value.index_arguments.empty() ? value.text : "clip.indexMethod(" + value.index_arguments + ')') +
                    '(' + arguments(")") + ')'};
            else if (in(peek(), {"++", "--"}))
            {
                if (!value.writable) fail("Incrément invalide");
                const auto op = take();
                if (!value.index_arguments.empty())
                    return {"(clip.indexRef(" + value.index_arguments + ").value" + std::string(op) + ')'};
                if (!in(value.type, {"int", "uint"}))
                    return {'(' + value.text + std::string(op) + ')'};
                const auto initial = "Number(previous)" + std::string(op == "++" ? " + 1" : " - 1");
                return {"((previous) => (" + value.text + " = " + convert(value.type, initial) + ", previous))(" + value.text + ')'};
            }
            else return value;
        }
    }

    Expression expression(unsigned minimum = 1)
    {
        const Nest nest(depth_);
        auto left = unary();
        while (const auto rank = precedence(peek()))
        {
            if (rank < minimum) break;
            const auto op = take();
            if (op == "as" || op == "is")
            {
                if (peek() == "(" || (peek() == "Class" && peek(1) == "("))
                {
                    left = {"clip.dynamicType(" + left.text + ", " + unary().text + ", " +
                        (op == "as" ? "true" : "false") + ')'};
                    continue;
                }
                const auto first = name(locals_.contains(peek()));
                if (first == "Vector" || (first == "__AS3__" && peek() == "." && peek(1) == "vec" &&
                    peek(2) == "." && peek(3) == "Vector"))
                {
                    if (first != "Vector") { take(); take(); take(); take(); }
                    expect(".");
                    expect("<");
                    auto element = vector_parameter();
                    left = {"clip.vectorTest(" + left.text + ", " + json_string(element) + ", " +
                        (op == "as" ? "true" : "false") + ')'};
                    continue;
                }
                if (locals_.contains(first))
                {
                    left = {"clip.dynamicType(" + left.text + ", $" + std::string(first) + ", " +
                        (op == "as" ? "true" : "false") + ')'};
                    continue;
                }
                const auto known = qualified_class(first);
                auto annotation = known.empty() ? new_native_name(first) : known;
                if (const auto dot = annotation.rfind('.'); dot != std::string::npos && known.empty())
                    annotation.erase(0, dot + 1);
                if (!in(annotation, {"Object", "Array", "Number", "String", "Boolean", "int", "uint",
                    "MovieClip", "Sprite", "SimpleButton",
                    "TextField", "Date", "RegExp", "Class", "Function", "SharedObject", "SoundChannel"}) &&
                    !browser_type(annotation) && !flash_event(annotation) && !flash_contract(annotation) &&
                    !language_error(annotation) && known.empty())
                    fail(std::format("Conversion de type {} à porter", annotation));
                left = {"clip." + std::string(op == "as" ? "asType" : "isType") + '(' + left.text + ", " + json_string(annotation) + ')'};
                continue;
            }
            if (rank == 2)
            {
                auto yes = expression().text;
                expect(":");
                left = {'(' + left.text + " ? " + yes + " : " + expression(rank).text + ')'};
                continue;
            }
            auto right = expression(rank == 1 ? rank : rank + 1);
            if (rank == 1)
            {
                if (!left.writable) fail("Affectation invalide");
                if (!left.type.empty() && op != "=" && left.index_arguments.empty())
                {
                    const auto calculation = '(' + left.text + " " + std::string(op.substr(0, op.size() - 1)) + " " + right.text + ')';
                    left = {'(' + left.text + " = " + convert(left.type, calculation) + ')'};
                    continue;
                }
                if (left.index_arguments.empty())
                    left = {'(' + left.text + " " + std::string(op) + " " + convert(left.type, std::move(right.text)) + ')'};
                else if (op == "=")
                    left = {"clip.setIndex(" + left.index_arguments + ", " + right.text + ')'};
                else
                    left = {"(clip.indexRef(" + left.index_arguments + ").value " + std::string(op) + " " + right.text + ')'};
            }
            else if (op == "in")
                left = {"clip.hasIndex(" + left.text + ", " + right.text + ')'};
            else
                left = {'(' + left.text + " " + std::string(op) + " " + right.text + ')'};
        }
        return left;
    }

    std::string local()
    {
        const auto key = name(true);
        const auto annotation = eat(":") ? type() : "*";
        locals_.insert_or_assign(key, annotation);
        return "$" + std::string(key) + " = " +
            (eat("=") ? convert(annotation, expression().text) : default_value(annotation));
    }

    void block(bool guarded = false)
    {
        const Nest nest(depth_);
        expect("{");
        line("{");
        ++indent_;
        if (guarded) line(std::string(loop_guard));
        while (!eat("}")) statement();
        --indent_;
        line("}");
    }

    void enumeration(std::string_view key, std::string_view annotation, const std::string& items, bool each)
    {
        const auto variable = "$" + std::string(key);
        line("for (const entry of clip.enumerable(" + items + (each ? ", true))" : ", false))"));
        expect("{");
        line("{");
        ++indent_;
        line(std::string(loop_guard));
        line("var " + variable + " = " + convert(annotation, "entry") + ';');
        ++loops_;
        while (!eat("}")) statement();
        --loops_;
        --indent_;
        line("}");
    }

    void statement()
    {
        const auto start = peek();
        if (start.empty()) fail("Bloc ActionScript incomplet");
        if (start == "{") { block(); return; }
        if (eat(";")) return;
        if (eat("var") || eat("const"))
        {
            auto vars = local();
            while (eat(",")) vars += ", " + local();
            expect(";");
            line("var " + vars + ';');
        }
        else if (eat("if") || eat("while"))
        {
            expect("(");
            line(std::string(start) + " (" + expression().text + ')');
            expect(")");
            const auto loop = start == "while";
            loops_ += loop;
            block(loop);
            loops_ -= loop;
            if (!loop && eat("else"))
            {
                line("else");
                if (peek() == "if") statement();
                else block();
            }
        }
        else if (eat("for"))
        {
            const auto each = eat("each");
            expect("(");
            const auto checkpoint = cursor_;
            const auto declared = eat("var");
            if (declared || (!peek().empty() && word_start(peek().front()) && peek(1) == "in"))
            {
                const auto key = name(true);
                const auto annotation = declared ? (eat(":") ? type() : "*") :
                    (locals_.contains(key) ? locals_.at(key) : std::string_view{});
                if (eat("in"))
                {
                    if (annotation.empty()) fail("Variable d’énumération à porter");
                    const auto items = expression().text;
                    expect(")");
                    locals_.insert_or_assign(key, annotation);
                    enumeration(key, annotation, items, each);
                    return;
                }
            }
            if (each) fail("Énumération ActionScript à porter");
            cursor_ = checkpoint;
            std::string initialization;
            if (eat("var"))
            {
                initialization = "var " + local();
                while (eat(",")) initialization += ", " + local();
            }
            else if (peek() != ";")
                initialization = expression().text;
            expect(";");
            const auto test = peek() == ";" ? std::string{} : expression().text;
            expect(";");
            const auto update = peek() == ")" ? std::string{} : expression().text;
            expect(")");
            line("for (" + initialization + "; " + test + "; " + update + ')');
            ++loops_;
            block(true);
            --loops_;
        }
        else if (eat("do"))
        {
            line("do");
            ++loops_;
            block(true);
            --loops_;
            expect("while");
            expect("(");
            line("while (" + expression().text + ");");
            expect(")");
            expect(";");
        }
        else if (eat("default"))
        {
            expect("xml");
            expect("namespace");
            expect("=");
            sets_xml_namespace_ = true;
            line("clip.xmlScope.uri = String(" + expression().text + ");");
            expect(";");
        }
        else if (eat("switch"))
        {
            expect("(");
            line("switch (" + expression().text + ')');
            expect(")");
            expect("{");
            line("{");
            ++indent_;
            ++switches_;
            while (!eat("}"))
            {
                if (eat("case")) { line("case " + expression().text + ':'); expect(":"); }
                else if (eat("default")) { line("default:"); expect(":"); }
                else statement();
            }
            --switches_;
            --indent_;
            line("}");
        }
        else if (eat("return"))
        {
            if (eat(";")) line("return;");
            else
            {
                line("return " + convert(return_type_, expression().text) + ';');
                expect(";");
            }
        }
        else if (eat("throw"))
        {
            line("throw " + expression().text + ';');
            expect(";");
        }
        else if (eat("try"))
        {
            line("try");
            block();
            if (eat("catch"))
            {
                line("catch (caught)");
                line("{");
                ++indent_;
                bool first = true, catches_all = false;
                do
                {
                    if (catches_all) fail("Gestionnaire ActionScript inaccessible");
                    expect("(");
                    const auto key = name(true);
                    std::string annotation = "*";
                    if (eat(":") && !eat("*"))
                    {
                        const auto first_name = name();
                        annotation = qualified_class(first_name);
                        if (annotation.empty()) annotation = new_native_name(first_name);
                    }
                    expect(")");
                    catches_all = annotation == "*" || annotation == "Object";
                    const auto header = first ? "if (" : "else if (";
                    line(header + (catches_all ? std::string("true") : "clip.isType(caught, " + json_string(annotation) + ')') + ')');
                    expect("{");
                    line("{");
                    ++indent_;
                    line("let $" + std::string(key) + " = caught;");
                    const auto found = locals_.find(key);
                    const auto previous = found == locals_.end() ? std::nullopt : std::optional{found->second};
                    locals_.insert_or_assign(key, "");
                    while (!eat("}")) statement();
                    if (previous) locals_.insert_or_assign(key, *previous);
                    else locals_.erase(key);
                    --indent_;
                    line("}");
                    first = false;
                } while (eat("catch"));
                if (!catches_all) line("else { throw caught; }");
                --indent_;
                line("}");
                if (eat("finally")) { line("finally"); block(); }
            }
            else
            {
                expect("finally");
                line("finally");
                block();
            }
        }
        else if (eat("break") || eat("continue"))
        {
            if (!loops_ && (start == "continue" || !switches_)) fail("Saut ActionScript sans cible");
            expect(";");
            line(std::string(start) + ';');
        }
        else if (start == "super" && peek(1) == "(")
        {
            if (!scope_.constructor || closures_) fail("Appel de constructeur hors du constructeur");
            take();
            expect("(");
            line("clip.superInit(" + arguments(")") + ");");
            expect(";");
            called_super_ = true;
        }
        else
        {
            line(expression().text + ';');
            expect(";");
        }
    }

    WebFunction function(bool method)
    {
        expect("(");
        std::string parameters, coercions;
        if (!eat(")"))
        {
            do
            {
                if (peek() == "." && peek(1) == "." && peek(2) == ".")
                {
                    take(); take(); take();
                    const auto key = name(true);
                    if (method || !parameters.empty()) parameters += ", ";
                    parameters += "...$" + std::string(key);
                    locals_.insert_or_assign(key, "Array");
                    break;
                }
                const auto key = name(true);
                const auto annotation = eat(":") ? type() : "*";
                if (method || !parameters.empty()) parameters += ", ";
                parameters += '$' + std::string(key);
                if (eat("=")) parameters += " = " + expression().text;
                locals_.insert_or_assign(key, annotation);
                const auto input = "$" + std::string(key);
                const auto converted = convert(annotation, input);
                if (input != converted)
                    coercions += input + " = " + converted + ";\n";
            } while (eat(","));
            expect(")");
        }
        return_type_ = eat(":") ? type() : "*";
        expect("{");
        while (!eat("}")) statement();
        if (body_.find("++loopCount") != std::string::npos)
            coercions += "let loopCount = 0;\nconst loopDeadline = performance.now() + 2500;\n";
        if (method && scope_.constructor && !called_super_) coercions += "clip.superInit();\n";
        // A default XML namespace is local to this invocation, including
        // exceptional exits. Methods without dxns need no scope management.
        if (sets_xml_namespace_)
            body_ = "const previousXmlURI = clip.xmlScope.uri;\ntry {\n" + body_ +
                "} finally { clip.xmlScope.uri = previousXmlURI; }\n";
        return {std::move(parameters), coercions + body_};
    }

    std::string closure()
    {
        const Nest nest(depth_);
        const auto identifier = peek() == "(" ? std::string{} : "$" + std::string(name(true));
        const auto surrounding_locals = locals_;
        auto surrounding_body = std::exchange(body_, {});
        const auto surrounding_return = return_type_;
        const auto surrounding_namespace = std::exchange(sets_xml_namespace_, false);
        const auto indent = std::exchange(indent_, 0u);
        const auto loops = std::exchange(loops_, 0u);
        const auto switches = std::exchange(switches_, 0u);
        if (!identifier.empty()) locals_.insert_or_assign(std::string_view(identifier).substr(1), "*");
        ++closures_;
        const auto compiled = function(false);
        --closures_;
        locals_ = surrounding_locals;
        body_ = std::move(surrounding_body);
        return_type_ = surrounding_return;
        sets_xml_namespace_ = surrounding_namespace;
        indent_ = indent;
        loops_ = loops;
        switches_ = switches;
        return "(function " + identifier + '(' + compiled.parameters + ") {\n" + compiled.body + "})";
    }

public:
    Compiler(std::string_view source, const WebScope& scope) : tokens_(scan(source)), scope_(scope) {}

    WebFunction run()
    {
        expect("function");
        name();
        auto compiled = function(true);
        if (!peek().empty()) fail("Source supplémentaire après la fonction");
        if (scope_.wasm) scope_.wasm->platform_types.merge(platform_types_);
        return compiled;
    }
};

// Specialize the JavaScript lowering, including its coercions. A method is eligible
// only when every path is proven to produce a Number and has no observable host calls.
class NumericCompiler
{
    struct Unsupported {};
    struct Nest
    {
        unsigned& depth;
        explicit Nest(unsigned& depth) : depth(depth) { if (++depth > 64) throw Unsupported{}; }
        ~Nest() { --depth; }
    };
    struct Operator { std::string_view text; unsigned priority; std::uint8_t opcode; };
    static constexpr Operator operators[]{
        {"|", 1, 0x72}, {"^", 2, 0x73}, {"&", 3, 0x71},
        {"==", 4, 0x61}, {"===", 4, 0x61}, {"!=", 4, 0x62}, {"!==", 4, 0x62},
        {"<", 5, 0x63}, {">", 5, 0x64}, {"<=", 5, 0x65}, {">=", 5, 0x66},
        {"<<", 6, 0x74}, {">>", 6, 0x75}, {">>>", 6, 0x76},
        {"+", 7, 0xa0}, {"-", 7, 0xa1}, {"*", 8, 0xa2}, {"/", 8, 0xa3}
    };
    std::vector<std::string_view> tokens_;
    std::size_t cursor_{};
    unsigned depth_{}, operations_{};
    WasmFunction function_;
    const WasmProgram* program_{};
    const std::map<std::string, WebMethod>* methods_{};
    std::set<unsigned> writes_, floating_writes_;
    std::map<unsigned, unsigned> integers_;
    std::size_t signed_end_{}, constant_end_{}, increment_end_{};
    double constant_{};
    std::map<std::string_view, unsigned, std::less<>> locals_;

    std::string_view peek(std::size_t ahead = 0) const
    {
        return cursor_ + ahead < tokens_.size() ? tokens_[cursor_ + ahead] : std::string_view{};
    }
    bool eat(std::string_view text)
    {
        if (peek() != text) return false;
        ++cursor_;
        return true;
    }
    void expect(std::string_view text) { if (!eat(text)) throw Unsupported{}; }
    std::string_view take() { if (peek().empty()) throw Unsupported{}; return tokens_[cursor_++]; }
    void emit(std::uint8_t instruction) { function_.code.push_back(instruction); }
    void local(std::uint8_t instruction, unsigned index)
    {
        emit(instruction);
        wasm_uint(function_.code, index);
    }
    void require_number(bool condition) { if (condition) throw Unsupported{}; }

    void signed_number()
    {
        emit(0xb7); // f64.convert_i32_s
        signed_end_ = function_.code.size();
    }

    void as_integer()
    {
        if (signed_end_ && signed_end_ == function_.code.size())
        {
            function_.code.pop_back(); // consume a known signed integer without a round trip
            signed_end_ = 0;
        }
        else if (increment_end_ && increment_end_ == function_.code.size())
        {
            // (signed i32 +/- small integer) is exact in f64. Once a bitwise
            // operation consumes it, wrap in i32 directly, including overflow.
            const auto operation = function_.code.back();
            function_.code.resize(function_.code.size() - 11); // convert, f64.const, add/sub
            emit(0x41); emit(static_cast<std::uint8_t>(static_cast<int>(constant_) & 127));
            emit(operation == 0xa0 ? 0x6a : 0x6b);
            increment_end_ = signed_end_ = constant_end_ = 0;
        }
        else emit(0xaa); // i32.trunc_f64_s
    }

    void read_local(unsigned index)
    {
        if (const auto it = integers_.find(index); it != integers_.end())
        {
            local(0x20, it->second);
            signed_number();
        }
        else local(0x20, index);
    }

    bool math()
    {
        std::string_view name;
        if (eat(".")) name = take();
        else
        {
            expect("[");
            auto quoted = take();
            if (quoted.size() < 2 || quoted.front() != '"' || quoted.back() != '"') throw Unsupported{};
            name = quoted.substr(1, quoted.size() - 2);
            expect("]");
        }
        struct Intrinsic { std::string_view name; std::uint8_t opcode; };
        constexpr Intrinsic supported[]{
            {"abs", 0x99}, {"ceil", 0x9b}, {"floor", 0x9c}, {"trunc", 0x9d},
            {"sqrt", 0x9f}, {"min", 0xa4}, {"max", 0xa5}
        };
        const auto operation = std::ranges::find(supported, name, &Intrinsic::name);
        if (operation == std::end(supported)) throw Unsupported{};
        expect("(");
        require_number(expression());
        if (operation->opcode >= 0xa4)
        {
            expect(",");
            require_number(expression());
        }
        expect(")");
        emit(operation->opcode);
        function_.math |= 1u << (operation - std::begin(supported));
        ++operations_;
        return false;
    }

    bool operand()
    {
        const Nest nest(depth_);
        if (eat("("))
        {
            const auto condition = expression();
            expect(")");
            return condition;
        }
        if (eat("-"))
        {
            require_number(operand());
            emit(0x9a); // f64.neg
            ++operations_;
            return false;
        }
        if (eat("!"))
        {
            if (!operand()) throw Unsupported{};
            emit(0x45); // i32.eqz
            ++operations_;
            return true;
        }
        if (eat("Number"))
        {
            expect("(");
            if (expression()) emit(0xb7); // f64.convert_i32_s
            expect(")");
            return false;
        }
        if (eat("Math")) return math();
        if (program_ && eat("clip"))
        {
            // Only lexical private methods have a fixed target across subclasses.
            expect("."); expect("view"); expect("[");
            const auto quoted = take();
            if (quoted.size() < 3 || quoted.front() != '"' || quoted.back() != '"' ||
                quoted.find('\\') != std::string_view::npos) throw Unsupported{};
            const auto found = methods_->find(std::string(quoted.substr(1, quoted.size() - 2)));
            if (found == methods_->end() || !found->second.private_access || !found->second.wasm)
                throw Unsupported{};
            const auto index = *found->second.wasm;
            const auto& callee = program_->functions.at(index);
            expect("]"); expect("(");
            for (unsigned i = 0; i < callee.parameters; ++i)
            {
                if (i) expect(",");
                require_number(expression());
            }
            expect(")");
            local(0x10, index); // Direct call to an already proven pure numeric leaf.
            function_.math |= callee.math;
            ++operations_;
            return false;
        }
        const auto token = take();
        if (const auto found = locals_.find(token); found != locals_.end())
        {
            if (eat("="))
            {
                require_number(expression());
                const auto index = found->second;
                writes_.insert(index);
                if (signed_end_ != function_.code.size()) floating_writes_.insert(index);
                if (const auto it = integers_.find(index); it != integers_.end())
                {
                    if (floating_writes_.contains(index)) throw Unsupported{};
                    as_integer();
                    local(0x22, it->second);
                    signed_number();
                }
                else local(0x22, index);
            }
            else read_local(found->second);
            return false;
        }
        double value{};
        if (token == "NaN") value = std::numeric_limits<double>::quiet_NaN();
        else if (token == "Infinity") value = std::numeric_limits<double>::infinity();
        else
        {
            const auto end = token.data() + token.size();
            const auto parsed = std::from_chars(token.data(), end, value);
            if (parsed.ec != std::errc{} || parsed.ptr != end) throw Unsupported{};
        }
        wasm_number(function_.code, value);
        constant_ = value;
        constant_end_ = function_.code.size();
        return false;
    }

    bool expression(unsigned priority = 0)
    {
        const Nest nest(depth_);
        bool condition = operand();
        for (;;)
        {
            const auto operation = std::ranges::find(operators, peek(), &Operator::text);
            if (operation == std::end(operators) || operation->priority < priority) break;
            require_number(condition);
            ++cursor_;
            const auto integer = operation->opcode >= 0x71 && operation->opcode <= 0x76;
            // Checked truncation traps outside the signed range. Only a pure batch
            // can be replayed by JS for the full ToInt32 wraparound semantics.
            if (integer && !program_) throw Unsupported{};
            if (integer) as_integer();
            const auto rhs = function_.code.size();
            require_number(expression(operation->priority + 1));
            if (integer) as_integer();
            auto opcode = operation->opcode;
            if (constant_end_ == function_.code.size() && constant_end_ == rhs + 9 && opcode == 0xa3)
            {
                // Division by a normal power of two and multiplication by its
                // exact normal reciprocal have identical IEEE-754 rounding.
                int exponent{};
                if (std::frexp(constant_, &exponent) == 0.5 && std::isnormal(constant_) &&
                    std::isnormal(1 / constant_))
                {
                    function_.code.resize(rhs);
                    wasm_number(function_.code, 1 / constant_);
                    opcode = 0xa2;
                }
            }
            const auto increment = (opcode == 0xa0 || opcode == 0xa1) && rhs == signed_end_ &&
                constant_end_ == function_.code.size() && constant_end_ == rhs + 9 &&
                constant_ >= -64 && constant_ < 64 && constant_ == std::trunc(constant_);
            emit(opcode);
            if (increment) increment_end_ = function_.code.size();
            if (integer)
            {
                if (opcode == 0x76) emit(0xb8);
                else signed_number();
            }
            ++operations_;
            condition = operation->opcode < 0x71;
        }
        if (priority != 0 || !eat("?")) return condition;
        if (!condition) throw Unsupported{};
        emit(0x04); // if
        const auto result_type = function_.code.size();
        emit(0x7c); // f64, updated below for two Boolean arms
        const auto yes = expression();
        expect(":");
        emit(0x05); // else
        if (expression() != yes) throw Unsupported{};
        if (yes) function_.code[result_type] = 0x7f; // i32
        emit(0x0b); // end
        ++operations_;
        return yes;
    }

    bool statement(bool nested)
    {
        const Nest nest(depth_);
        if (eat("{"))
        {
            bool returns = false;
            while (!eat("}")) returns = statement(true) || returns;
            return returns;
        }
        if (eat("return"))
        {
            require_number(expression());
            expect(";");
            emit(0x0f); // return
            return true;
        }
        if (eat("if"))
        {
            expect("(");
            if (!expression()) throw Unsupported{};
            expect(")");
            emit(0x04); // if
            emit(0x40); // void block type
            const auto yes = statement(true);
            bool no = false;
            if (eat("else"))
            {
                emit(0x05);
                no = statement(true);
            }
            emit(0x0b);
            return yes && no;
        }
        if (eat("var"))
        {
            // A declaration in a branch could leave a local undefined on another path.
            if (nested) throw Unsupported{};
            do
            {
                const auto key = take();
                if (!key.starts_with('$') || locals_.contains(key)) throw Unsupported{};
                expect("=");
                require_number(expression());
                const auto index = static_cast<unsigned>(locals_.size());
                locals_.emplace(key, index);
                ++function_.locals;
                local(0x21, index); // local.set
            } while (eat(","));
        }
        else
        {
            expression();
            emit(0x1a); // drop
        }
        expect(";");
        return false;
    }

public:
    // Enter just after the existing loop guard, with the current condition
    // already true. Return changed locals and unused fuel at the next guard.
    std::string batch(std::string_view condition, std::string_view body,
        const std::map<std::string, WebMethod>& methods, WasmProgram& wasm)
    {
        try
        {
            program_ = &wasm;
            methods_ = &methods;
            auto test = scan(condition);
            tokens_ = scan(body);
            if (test.empty() || tokens_.empty() || std::ranges::find(test, "=") != test.end()) return {};
            std::vector<std::string_view> names;
            for (const auto* part : {&test, &tokens_})
                for (auto key : *part)
                {
                    if (key == "return" || key == "var" || key == "while") return {};
                    if (key.starts_with('$') && locals_.emplace(key, static_cast<unsigned>(names.size())).second)
                        names.push_back(key);
                }
            if (names.empty() || names.size() > 16) return {};
            const auto fuel = static_cast<unsigned>(names.size());
            function_.parameters = fuel + 1;
            // Discover locals whose every assignment produces a signed i32.
            // Only specialize when their incoming JS values are also exact i32s.
            while (!peek().empty()) statement(true);
            if (writes_.empty()) return {};
            cursor_ = signed_end_ = constant_end_ = increment_end_ = 0;
            function_.code.clear();
            const auto remaining = function_.parameters;
            function_.integers = 1;
            local(0x20, fuel); emit(0xaa); local(0x21, remaining);
            for (const auto index : writes_)
            {
                if (floating_writes_.contains(index)) continue;
                const auto slot = function_.parameters + function_.integers++;
                integers_.emplace(index, slot);
                local(0x20, index); emit(0xaa); local(0x21, slot);
            }
            emit(0x03); emit(0x40); // loop
            while (!peek().empty()) statement(true);
            local(0x20, remaining);
            emit(0x41); emit(1); emit(0x6b);
            local(0x22, remaining);
            emit(0x04); emit(0x40);
            tokens_ = std::move(test);
            cursor_ = 0;
            if (!expression() || !peek().empty()) return {};
            emit(0x0d); emit(1); // br_if loop
            emit(0x0b); emit(0x0b);
            for (const auto index : writes_) read_local(index);
            local(0x20, remaining); signed_number();
            function_.results = static_cast<unsigned>(writes_.size()) + 1;

            std::string args, checks, stores;
            for (const auto key : names)
            {
                checks += " && typeof " + std::string(key) + " === 'number'";
                args += std::string(key) + ", ";
            }
            for (const auto& entry : integers_)
            {
                const auto key = names[entry.first];
                checks += std::format(" && Object.is({}, {} | 0)", key, key);
            }
            unsigned result = 0;
            for (const auto index : writes_)
                stores += std::format("{} = batchResult[{}]; ", names[index], result++);
            auto code = std::format(
                "var batchFailed{};\n"
                "const kernel = !batchFailed{} && clip.numericLoop({}, {});\n"
                "if (kernel{}) {{\n"
                "    const fuel = 4096 - (loopCount & 4095);\n"
                "    let batchResult;\n"
                "    try {{ batchResult = kernel({}fuel); }}\n"
                "    catch (error) {{ if (!(error instanceof WebAssembly.RuntimeError)) throw error; batchFailed{} = true; }}\n"
                "    if (batchResult) {{ {}loopCount += fuel - batchResult[{}] - 1; continue; }}\n"
                "}}\n",
                wasm.functions.size(), wasm.functions.size(), wasm.functions.size(), function_.math,
                checks, args, wasm.functions.size(), stores, result);
            wasm.functions.push_back(std::move(function_));
            return code;
        }
        catch (const Unsupported&) { return {}; }
    }

    std::optional<WasmFunction> run(const WebFunction& source)
    {
        try
        {
            tokens_ = scan(source.parameters);
            while (!peek().empty())
            {
                expect(",");
                const auto argument = take();
                if (!argument.starts_with('$') || !locals_.emplace(argument, function_.parameters).second)
                    throw Unsupported{};
                ++function_.parameters;
            }
            tokens_ = scan(source.body);
            cursor_ = 0;
            bool returns = false;
            while (!peek().empty()) returns = statement(false) || returns;
            if (!returns || !operations_) return std::nullopt;
            emit(0x00); // unreachable after an explicit return on every path
            return std::move(function_);
        }
        catch (const Unsupported&) { return std::nullopt; }
    }
};
}

WebFunction compile_as3(std::string_view source, const WebScope& scope)
{
    return Compiler(source, scope).run();
}

std::optional<WasmFunction> compile_numeric_method(const WebFunction& function)
{
    if (function.body.size() > 8192 || function.parameters.size() > 512 ||
        function.body.find("return ") == std::string::npos || function.body.find("clip.") != std::string::npos ||
        function.body.find("loopDeadline") != std::string::npos)
        return std::nullopt;
    return NumericCompiler{}.run(function);
}

// A lexical private method has a stable, already bound receiver. Save the bound
// function on first use in a loop, without moving any evaluation before the guard.
// Do not cache virtual lookups, computed keys, slots or accessors.
void optimize_loops(WebClass& definition, WasmProgram* wasm)
{
    auto accelerate = [&](WebMethod& method, const auto& methods, const auto& slots)
    {
        auto& body = method.function;
        if (body.size() > 131072 || body.find("while (") == std::string::npos) return;
        std::vector<std::string_view> tokens;
        try { tokens = scan(body); }
        catch (const std::runtime_error&) { return; }
        std::vector<std::pair<std::size_t, std::string>> insertions;
        std::vector<std::size_t> braces;
        std::map<std::string, std::string> bindings;
        std::size_t covered = 0;
        for (std::size_t i = 0; i < tokens.size(); ++i)
        {
            if (tokens[i] == "{") braces.push_back(i);
            if (tokens[i] != "}" || braces.empty()) continue;
            const auto open = braces.back();
            braces.pop_back();
            if (open < 3 || tokens[open - 1] != ")") continue;
            auto start = open - 1;
            unsigned depth = 1;
            while (start && depth)
            {
                --start;
                if (tokens[start] == ")") ++depth;
                else if (tokens[start] == "(") --depth;
            }
            if (!start || tokens[start - 1] != "while") continue;
            const auto condition = tokens[start].data();
            const auto guard = static_cast<std::size_t>(tokens[open + 1].data() - body.data());
            if (!std::string_view(body).substr(guard).starts_with(loop_guard)) continue;
            const auto position = guard + loop_guard.size();
            if (wasm && wasm->functions.size() < 16384 && i - open <= 2048)
            {
                auto code = NumericCompiler{}.batch(
                    std::string_view(condition, tokens[open].data()),
                    std::string_view(body.data() + position, tokens[i].data()), methods, *wasm);
                if (!code.empty()) insertions.emplace_back(position, "\n" + code);
            }
            for (auto k = std::max(open + 1, covered); k + 6 < i; ++k)
            {
                if (tokens[k] != "clip" || tokens[k + 1] != "." || tokens[k + 2] != "view" ||
                    tokens[k + 3] != "[" || tokens[k + 5] != "]" || tokens[k + 6] != "(" ||
                    tokens[k - 1] == "new" || tokens[k - 1] == ".") continue;
                const auto quoted = tokens[k + 4];
                if (quoted.size() < 3 || quoted.front() != '"' || quoted.back() != '"' ||
                    quoted.find('\\') != std::string_view::npos) continue;
                const std::string name(quoted.substr(1, quoted.size() - 2));
                const auto found = methods.find(name);
                if (found == methods.end() || !found->second.private_access || slots.contains(name) ||
                    methods.contains("get:" + name) || methods.contains("set:" + name)) continue;
                const auto& binding = bindings.try_emplace(name, std::format("boundCall{}", bindings.size())).first->second;
                insertions.emplace_back(tokens[k].data() - body.data(), "(" + binding + " ?" "?= ");
                insertions.emplace_back(tokens[k + 6].data() - body.data(), ")");
            }
            covered = i + 1;
        }
        if (!bindings.empty())
        {
            std::string locals;
            for (const auto& pair : bindings) locals += "let " + pair.second + ";\n";
            insertions.emplace_back(body.find('\n') + 1, std::move(locals));
        }
        std::ranges::sort(insertions, std::greater{});
        for (const auto& [offset, code] : insertions) body.insert(offset, code);
    };
    accelerate(definition.constructor, definition.methods, definition.slots);
    accelerate(definition.initialize, definition.statics, definition.static_slots);
    for (auto& pair : definition.methods) accelerate(pair.second, definition.methods, definition.slots);
    for (auto& pair : definition.statics) accelerate(pair.second, definition.statics, definition.static_slots);
}
}
