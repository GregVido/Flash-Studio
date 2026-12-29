package studio.lab
{
    import flash.accessibility.AccessibilityImplementation;
    import flash.accessibility.AccessibilityProperties;
    import flash.automation.KeyboardAutomationAction;
    import flash.automation.MouseAutomationAction;
    import flash.automation.StageCaptureEvent;
    import flash.errors.DRMManagerError;
    import flash.printing.PrintJobOptions;
    import flash.display.*;
    import flash.display3D.*;
    import flash.display3D.textures.*;
    import flash.events.*;
    import flash.errors.EOFError;
    import flash.errors.IOError;
    import flash.external.ExternalInterface;
    import flash.filters.*;
    import flash.geom.*;
    import flash.globalization.NationalDigitsType;
    import flash.globalization.Collator;
    import flash.globalization.CurrencyFormatter;
    import flash.globalization.CurrencyParseResult;
    import flash.globalization.DateTimeFormatter;
    import flash.globalization.LocaleID;
    import flash.globalization.NumberFormatter;
    import flash.globalization.NumberParseResult;
    import flash.globalization.StringTools;
    import flash.media.*;
    import flash.net.*;
    import flash.system.*;
    import flash.text.*;
    import flash.text.engine.*;
    import flash.text.ime.CompositionAttributeRange;
    import flash.ui.Keyboard;
    import flash.ui.ContextMenu;
    import flash.ui.ContextMenuBuiltInItems;
    import flash.ui.ContextMenuClipboardItems;
    import flash.ui.ContextMenuItem;
    import flash.ui.GameInput;
    import flash.ui.GameInputControl;
    import flash.ui.GameInputDevice;
    import flash.ui.Mouse;
    import flash.ui.MouseCursor;
    import flash.ui.MouseCursorData;
    import flash.ui.Multitouch;
    import flash.ui.MultitouchInputMode;
    import flash.utils.*;
    import flash.xml.XMLDocument;
    import flash.xml.XMLNode;
    import flash.xml.XMLNodeType;

    public final class Lab extends MovieClip
    {
        // Flash Player binds the named instances placed by build.py to these public slots.
        public var nativeTimeline:MovieClip;
        public var authoredTextFixture:MovieClip;

        private static const INK:uint = 0x141315;
        private static const SIDE:uint = 0x1C191A;
        private static const PANEL:uint = 0x242023;
        private static const BORDER:uint = 0x443A35;
        private static const PAPER:uint = 0xFFF8F2;
        private static const MUTED:uint = 0xC5B6AB;
        private static const AQUA:uint = 0xFF8B3D;
        private static const BLUE:uint = 0xFFC166;
        private static const AMBER:uint = 0xFFE0B0;
        private static const RED:uint = 0xFF8C9C;
        private static const NETWORK:String = "http://127.0.0.1:8765";

        private var pageNames:Array = ["Vue d’ensemble", "Langage et données", "Rendu 2D et texte", "3D et GPU",
            "Audio et médias", "Réseau", "Couverture", "Rapport"];
        private var pageTitles:Array = ["Banc d’essai ActionScript 3", "Langage et données", "Rendu 2D et texte", "3D et GPU",
            "Audio et médias", "Réseau local", "Catalogue et bytecode", "Résultats de la session"];
        private var pageHelp:Array = ["Mesures de rendu, tests fonctionnels et inventaire Flash Player 32.",
            "Types, contrôle de flux, XML, mémoire binaire et sérialisation.",
            "Display list, rendu bitmap, masques, filtres et typographie.",
            "Projections, matrices et rendu hors écran avec Stage3D.",
            "Synthèse audio, événements et contrôle de lecture.",
            "HTTP et sockets sur le serveur de test local.",
            "Inventaire Flash Player 32 et comparaison avec les métadonnées du moteur.",
            "Les résultats JSON peuvent être sélectionnés et copiés."];

        private var page:int = 0;
        private var offset:int = 0;
        private var sidebar:Sprite = new Sprite();
        private var content:Sprite = new Sprite();
        private var art:Shape;
        private var fpsText:TextField;
        private var memoryText:TextField;
        private var samples:Array = [];
        private var measuredFps:Number = -1;
        private var frameCount:int = 0;
        private var fpsStart:int = 0;
        private var now:int = 0;
        private var jobs:Array = [];
        private var queue:Array = [];
        private var running:Boolean = false;
        private var inspectAfterTests:Boolean = false;
        private var activeJob:Object;
        private var started:int;
        private var timeout:Timer;
        private var cleanup:Function;
        private var measurement:Object;
        private var sessionStart:int = 0;
        private var catalogMode:int = 0;
        private var catalogQuery:String = "";
        private var memoryApi:Object;

        public function Lab()
        {
            stop();
            if (stage)
                initialize();
            else
                addEventListener(Event.ADDED_TO_STAGE, ready);
        }

        private function ready(event:Event):void
        {
            removeEventListener(Event.ADDED_TO_STAGE, ready);
            initialize();
        }

        private function initialize():void
        {
            stage.scaleMode = StageScaleMode.SHOW_ALL;
            stage.align = StageAlign.TOP_LEFT;
            if (nativeTimeline) nativeTimeline.visible = false;
            box(this, 0, 0, 1120, 700, INK, 0);
            addChild(sidebar);
            addChild(content);
            buildJobs();
            attempt(loadIndex, indexFailed);
            attempt(bindMemory, memoryUnavailable);
            showPage(0);
            fpsStart = getTimer();
            addEventListener(Event.ENTER_FRAME, animate);
        }

        private function box(host:Sprite, x:Number, y:Number, w:Number, h:Number, color:uint, radius:Number = 14,
            outline:uint = 0):void
        {
            var g:* = host.graphics;
            if (outline)
                g.lineStyle(1, outline);
            g.beginFill(color);
            g.drawRoundRect(x, y, w, h, radius * 2, radius * 2);
            g.endFill();
            if (outline)
                g.lineStyle();
        }

        private function label(host:Sprite, value:String, x:Number, y:Number, width:Number, size:int = 14, color:uint = PAPER,
            bold:Boolean = false, lines:Boolean = false, selectable:Boolean = false):TextField
        {
            var line:TextField = new TextField();
            line.x = x;
            line.y = y;
            line.width = width;
            line.height = lines ? 52 : size + 8;
            line.multiline = lines;
            line.wordWrap = lines;
            line.selectable = selectable;
            line.mouseEnabled = selectable;
            line.defaultTextFormat = new TextFormat("_sans", size, color, bold);
            line.text = value;
            host.addChild(line);
            return line;
        }

        private function button(host:Sprite, text:String, x:Number, y:Number, width:Number, action:Function,
            emphasis:Boolean = false, selected:Boolean = false):void
        {
            var control:Sprite = new Sprite();
            control.x = x;
            control.y = y;
            control.buttonMode = true;
            control.mouseChildren = false;
            buttonFill(control, width, emphasis, selected, false);
            label(control, text, 12, 8, width - 18, 14, emphasis ? INK : selected ? AQUA : PAPER, true);
            control.addEventListener(MouseEvent.ROLL_OVER, function(event:MouseEvent):void
            {
                buttonFill(control, width, emphasis, selected, true);
            });
            control.addEventListener(MouseEvent.ROLL_OUT, function(event:MouseEvent):void
            {
                buttonFill(control, width, emphasis, selected, false);
            });
            control.addEventListener(MouseEvent.CLICK, function(event:MouseEvent):void { action(); });
            host.addChild(control);
        }

        private function buttonFill(control:Sprite, width:Number, emphasis:Boolean, selected:Boolean, hover:Boolean):void
        {
            control.graphics.clear();
            var color:uint = hover ? 0x483529 : selected ? 0x492916 : PANEL;
            if (emphasis)
                color = hover ? 0xFFB372 : AQUA;
            box(control, 0, 0, width, 36, color, 9);
        }

        private function clear(host:Sprite):void
        {
            while (host.numChildren)
                host.removeChildAt(host.numChildren - 1);
            host.graphics.clear();
        }

        private function bindMemory():void { memoryApi = getDefinitionByName("flash.system.System"); }
        private function memoryUnavailable(message:String):void { memoryApi = null; }
        private function memoryUsage():Number { return memoryApi ? Number(memoryApi.totalMemory) : -1; }

        private function defer(work:Function, milliseconds:int):Timer
        {
            var timer:Timer = new Timer(milliseconds, 1);
            timer.addEventListener(TimerEvent.TIMER_COMPLETE, function(event:TimerEvent):void { work(); });
            timer.start();
            return timer;
        }

        private function attempt(work:Function, failed:Function):void
        {
            try { work(); }
            catch (error:Error) { failed(error.message); }
        }

        private function navAction(index:int):Function
        {
            return function():void { showPage(index); };
        }

        private function drawGalaxy():void
        {
            var badge:Sprite = new Sprite();
            sidebar.addChild(badge);
            badge.x = 35.5;
            badge.y = 41.5;
            badge.scaleX = badge.scaleY = 35 / 128;
            var mark:Graphics = badge.graphics;
            mark.lineStyle(2, 0x704237);
            mark.beginFill(0x23131B);
            mark.drawRoundRect(-62, -62, 124, 124, 62);
            mark.endFill();
            mark.lineStyle();
            mark.beginFill(0xFFF9DF);
            mark.moveTo(0, -18);
            mark.curveTo(2, -2, 16, 0);
            mark.curveTo(2, 2, 0, 18);
            mark.curveTo(-2, 2, -16, 0);
            mark.curveTo(-2, -2, 0, -18);
            mark.endFill();
            mark.beginFill(0xFFCC72);
            mark.drawCircle(-39, -37, 5);
            mark.drawCircle(41, 38, 3.5);
            mark.endFill();
            var ramp:Matrix = new Matrix();
            ramp.createGradientBox(94, 48, -0.38, -54, -37);
            for (var side:int = 0; side < 2; side++)
            {
                var arm:Sprite = new Sprite();
                badge.addChild(arm);
                arm.rotation = side * 180 - 32;
                var g:Graphics = arm.graphics;
                g.beginGradientFill(GradientType.LINEAR, [0xFF450F, 0xFF8619, 0xFFE080],
                    [1, 1, 1], [0, 130, 255], ramp);
                g.moveTo(-59, 5);
                g.curveTo(-54, -16, -32, -28);
                g.curveTo(-12, -39, 10, -36);
                g.curveTo(35, -34, 43, -21);
                g.curveTo(49, -10, 40, -1);
                g.curveTo(29, 11, 11, 11);
                g.curveTo(26, 4, 27, -4);
                g.curveTo(28, -12, 17, -15);
                g.curveTo(-20, -27, -59, 5);
                g.endFill();
                g.beginFill(0xFF9B28);
                g.moveTo(-48, -24);
                g.curveTo(-15, -55, 27, -40);
                g.curveTo(-14, -48, -48, -24);
                g.endFill();
            }
        }

        private function showPage(index:int):void
        {
            page = index;
            offset = 0;
            clear(sidebar);
            box(sidebar, 0, 0, 211, 700, SIDE, 0);
            drawGalaxy();
            label(sidebar, "SWF Nova", 62, 24, 143, 17, PAPER, true);
            label(sidebar, "AVM2 Lab", 63, 45, 136, 12, MUTED);
            for (var indexNav:int = 0; indexNav < pageNames.length; indexNav++)
                button(sidebar, String(pageNames[indexNav]), 13, 106 + indexNav * 47, 183, navAction(indexNav), false, page == indexNav);
            addRobot();
            box(sidebar, 13, 606, 183, 70, PANEL, 12);
            fpsText = label(sidebar, "Cadence · mesure en cours", 24, 619, 170, 12, AQUA, true);
            memoryText = label(sidebar, "Mémoire · —", 24, 643, 170, 12, MUTED);
            drawPage();
        }

        private function drawPage():void
        {
            clear(content);
            art = null;
            label(content, String(pageTitles[page]), 237, 25, 840, 35, PAPER, true);
            label(content, String(pageHelp[page]), 239, 76, 860, 15, MUTED);
            if (page == 0)
                overview();
            else if (page <= 5)
                testPage();
            else if (page == 6)
                catalogPage();
            else
                reportPage();
            if (running)
                label(content, activeJob ? "En cours · " + activeJob.title : "Préparation des tests…", 239, 665, 840, 13, AQUA);
        }

        private function overview():void
        {
            box(content, 239, 113, 535, 302, PANEL, 20, BORDER);
            box(content, 796, 113, 300, 302, SIDE, 20, BORDER);
            label(content, "Scène temps réel", 260, 132, 320, 22, PAPER, true);
            label(content, "Rotation 3D projetée et cadence par image", 262, 164, 440, 13, MUTED);
            if (!orbitGuides)
            {
                orbitGuides = new Shape();
                orbitGuides.x = 506;
                orbitGuides.y = 295;
                drawOrbitGuides(orbitGuides.graphics);
            }
            content.addChild(orbitGuides);
            art = new Shape();
            art.x = 506;
            art.y = 295;
            content.addChild(art);
            label(content, "Campagne de tests", 819, 135, 250, 22, PAPER, true);
            var totals:Object = countResults();
            label(content, totals.pass + " réussis   ·   " + totals.fail + " en échec", 820, 180, 251, 17, AQUA, true);
            label(content, (totals.skip + " contextuels   ·   " + totals.pending + " à lancer"), 820, 208, 252, 13, MUTED);
            label(content, "La suite complète inclut le réseau local et vérifie le catalogue d’API.", 819, 252, 246, 13, MUTED, false, true);
            button(content, running ? "Campagne en cours" : "Lancer les tests locaux", 819, 329, 254, runLocal, true);
            button(content, "Lancer la suite complète", 819, 371, 254, runFull);

            metric(239, "Cas fonctionnels", String(jobs.length), "Assertions et durée par test");
            metric(528, "API de référence", String(apiMembers), apiTypes.length + " types du SDK Flash Player 32");
            metric(817, "Formats du bytecode", opChecked + " / " + opRows.length, (opChecked - opRejected) + " allers-retours · " + opRejected + " rejets attendus");
            label(content, "Les écarts apparaissent dans Couverture. Le rapport permet de comparer deux exécutions.",
                241, 594, 840, 14, MUTED);
        }

        private function metric(x:Number, heading:String, value:String, caption:String):void
        {
            box(content, x, 442, 279, 132, PANEL, 16, BORDER);
            label(content, heading, x + 17, 457, 245, 14, MUTED, true);
            label(content, value, x + 15, 479, 245, 32, PAPER, true);
            label(content, caption, x + 17, 537, 245, 12, MUTED);
        }

        private function testPage():void
        {
            button(content, running ? "Campagne en cours" : "Tester cette rubrique", 239, 113, 194, runPage, true);
            button(content, "Voir le rapport", 446, 113, 140, navAction(7));
            if (page == 2)
            {
                button(content, perlinPageVisible ? "Afficher les tests" : "Galerie Perlin", 597, 113, 152, togglePerlinPage);
                if (perlinPageVisible)
                {
                    drawPerlinGallery();
                    return;
                }
            }
            if (page == 5)
                label(content, "Serveur · 127.0.0.1:8765  /  TCP :8766  /  XMLSocket :8767", 603, 120, 477, 12, MUTED);
            var list:Array = jobsFor(page);
            visibleRows(list, "Aucun test pour cette rubrique.");
        }

        private function jobsFor(group:int):Array
        {
            var selected:Array = [];
            for each (var job:Object in jobs)
                if (job.group == group)
                    selected.push(job);
            return selected;
        }

        private function countResults():Object
        {
            var totals:Object = {pass:0, fail:0, skip:0, pending:0};
            for each (var job:Object in jobs)
                totals[job.status] = int(totals[job.status]) + 1;
            return totals;
        }

        private function visibleRows(rows:Array, empty:String, host:Sprite = null):void
        {
            if (!host) host = content;
            var length:int = rows.length;
            offset = Math.max(0, Math.min(offset, Math.max(0, length - 8)));
            if (length == 0)
                label(host, empty, 242, 192, 829, 16, MUTED);
            for (var i:int = 0; i < 8 && i + offset < length; i++)
                resultRow(host, rows[i + offset], i);
            if (length > 8)
            {
                button(host, "Précédent", 240, 607, 108, previousRows);
                button(host, "Suivant", 358, 607, 108, nextRows);
                label(host, (offset + 1) + "–" + Math.min(offset + 8, length) + " / " + length, 480, 614, 220, 14, MUTED);
            }
        }

        private function previousRows():void { offset -= 8; drawPage(); }
        private function nextRows():void { offset += 8; drawPage(); }

        private function resultRow(host:Sprite, result:Object, index:int, top:int = 167):void
        {
            var y:int = top + index * 53;
            box(host, 239, y, 856, 47, index % 2 == 0 ? PANEL : SIDE, 9);
            var color:uint = statusColor(String(result.status));
            label(host, result.caption || statusName(String(result.status)), 250, y + 13, 104, 12, color, true);
            label(host, String(result.title), 359, y + 3, 617, 14, PAPER, true);
            label(host, String(result.detail || ""), 360, y + 24, 605, 12, MUTED);
            if (result.ms != null)
                label(host, result.ms + " ms", 999, y + 13, 91, 13, MUTED);
        }

        private function statusName(value:String):String
        {
            if (value == "pass") return "Réussi";
            if (value == "fail") return "Échec";
            if (value == "skip") return "Contextuel";
            return "À lancer";
        }

        private function statusColor(value:String):uint
        {
            if (value == "pass") return AQUA;
            if (value == "fail") return RED;
            if (value == "skip") return AMBER;
            return MUTED;
        }

        private function runLocal():void { startJobs(jobs.filter(isLocal)); }
        private function runFull():void { startJobs(jobs, true); }
        private function runPage():void { startJobs(jobsFor(page)); }
        private function isLocal(job:Object, index:int, all:Array):Boolean { return job.group != 5; }

        private function startJobs(selected:Array, includeInventory:Boolean = false):void
        {
            if (running || inventoryRunning || !selected.length)
                return;
            sessionStart = getTimer();
            inspectAfterTests = includeInventory;
            queue = selected.concat();
            for each (var job:Object in queue)
            {
                job.status = "pending";
                job.detail = job.description;
                job.ms = null;
                job.metrics = null;
            }
            running = true;
            drawPage();
            defer(runNext, 1);
        }

        private function runNext():void
        {
            if (!queue.length)
            {
                running = false;
                activeJob = null;
                if (inspectAfterTests && apiTypes.length)
                {
                    inspectAfterTests = false;
                    runInventory();
                }
                drawPage();
                return;
            }
            activeJob = queue.shift();
            started = getTimer();
            timeout = defer(expired, activeJob.limit);
            attempt(invokeJob, jobFailed);
        }

        private function invokeJob():void
        {
            if (activeJob.async)
                activeJob.work();
            else
                finish("pass", String(activeJob.work()));
        }

        private function jobFailed(message:String):void { finish("fail", message); }
        private function cleanupFailed(message:String):void { trace("Nettoyage", message); }

        private function expired():void
        {
            finish(activeJob.context ? "skip" : "fail", "Délai dépassé");
        }

        private function finish(status:String, detail:String):void
        {
            if (!activeJob) return;
            timeout.stop();
            var done:Object = activeJob;
            activeJob = null;
            measurement = null;
            if (cleanup != null)
            {
                var release:Function = cleanup;
                cleanup = null;
                attempt(release, cleanupFailed);
            }
            done.status = status;
            done.detail = detail;
            done.ms = getTimer() - started;
            drawPage();
            defer(runNext, 1);
        }

        private function check(condition:Boolean, message:String):void
        {
            if (!condition)
                throw new Error(message);
        }

        private function benchmark(iterations:int, operation:Function, message:String):void
        {
            operation(Math.min(32, iterations));
            measurement = {iterations:iterations, operation:operation, message:message, normalized:[], trials:[], checksum:null};
            defer(nextTrial, 1);
        }

        private function nextTrial():void
        {
            if (measurement)
                attempt(measureTrial, jobFailed);
        }

        private function measureTrial():void
        {
            var sample:Object = measurement;
            var start:int = getTimer();
            var elapsed:int = 0;
            var repeats:int = 0;
            while (elapsed < 16 && repeats < 512)
            {
                sample.checksum = sample.operation(sample.iterations);
                repeats++;
                elapsed = getTimer() - start;
            }
            sample.trials.push({repeats:repeats, elapsedMs:elapsed});
            sample.normalized.push(elapsed / repeats);
            if (sample.trials.length < 5)
            {
                defer(nextTrial, 1);
                return;
            }
            sample.normalized.sort(numberOrder);
            var median:Number = sample.normalized[2];
            activeJob.metrics = {iterations:sample.iterations, medianMs:median, trials:sample.trials, checksum:sample.checksum};
            finish("pass", sample.message + " · " + sample.iterations + " it. · médiane " + median.toFixed(3) + " ms · témoin " + sample.checksum);
        }

        private function numberOrder(first:Number, second:Number):Number { return first - second; }

        private function reportPage():void
        {
            var document:Object = {format:2, title:"SWF Nova AVM2 Lab", player:Capabilities.version, targetFps:60,
                measuredFps:measuredFps < 0 ? null : measuredFps, fpsSamples:samples, bytes:memoryUsage(),
                startedMs:sessionStart, opcodeKinds:opEmitted, opcodes:opcodeReport(),
                api:{types:apiTypes.length, members:apiMembers, visible:presentMembers, missing:missingMembers,
                    unavailable:unavailableMembers, notChecked:apiMembers - presentMembers - missingMembers - unavailableMembers,
                    issues:APIIssues()},
                tests:[]};
            for each (var job:Object in jobs)
                document.tests.push({id:job.id, name:job.title, status:job.status, milliseconds:job.ms,
                    detail:job.detail, metrics:job.metrics, contextual:job.context});
            box(content, 238, 116, 856, 535, PANEL, 16, BORDER);
            var report:String = JSON.stringify(document, null, 2);
            if (ExternalInterface.available) ExternalInterface.call("flashStudioLabReport", report);
            var text:TextField = label(content, report, 253, 130, 824, 13, PAPER, false, true, true);
            text.height = 504;
            text.addEventListener(MouseEvent.MOUSE_WHEEL, scrollReport);
        }

        private function scrollReport(event:MouseEvent):void
        {
            var text:TextField = TextField(event.currentTarget);
            text.scrollV = Math.max(1, Math.min(text.maxScrollV, text.scrollV - event.delta * 2));
        }

        include "Visual.as";
        include "Mascot.as";
        include "Probes.as";
        include "Compatibility.as";
        include "Events.as";
        include "DisplayContracts.as";
        include "ContextMenus.as";
        include "DisplayList.as";
        include "InputFocus.as";
        include "MouseCursors.as";
        include "GameControllers.as";
        include "Accessibility.as";
        include "SpriteDragging.as";
        include "StageControls.as";
        include "Storage.as";
        include "RemoteStorage.as";
        include "Timeline.as";
        include "VectorGraphics.as";
        include "VectorReadback.as";
        include "Bitmap.as";
        include "GradientFilters.as";
        include "AffineGeometry.as";
        include "SpatialGeometry.as";
        include "GpuTextures.as";
        include "TextField.as";
        include "StaticText.as";
        include "RichTextEditing.as";
        include "TextEngine.as";
        include "TextLines.as";
        include "TextFonts.as";
        include "Perlin.as";
        include "Network.as";
        include "StreamSettings.as";
        include "Streaming.as";
        include "Catalogue.as";
        include "Bytecode.as";
        include "RuntimeServices.as";
        include "NetworkServices.as";
    }

    public final class LabData extends ByteArray
    {
    }

    public final class LabGlyphFont extends Font
    {
    }

    public final class LabCffFont extends Font
    {
    }

    internal dynamic class LabPrototype
    {
    }

    internal dynamic class LabPrototypeChild extends LabPrototype
    {
    }

    internal final class ExternalRecord implements IExternalizable
    {
        public var number:int;
        public var label:String;
        public function writeExternal(output:IDataOutput):void
        {
            output.writeInt(number);
            output.writeUTF(label);
        }
        public function readExternal(input:IDataInput):void
        {
            number = input.readInt();
            label = input.readUTF();
        }
    }

    internal interface IMeasure
    {
        function increment(value:int):int;
    }

    internal class BaseMeasure
    {
        private var saved:int;
        public function BaseMeasure() { saved = 17; }
        public function get last():int { return saved; }
        public function set last(value:int):void { saved = value; }
        public function write(value:int):void { saved = value; }
        public function increment(value:int):int { return value + 1; }
    }

    internal final class Measure extends BaseMeasure implements IMeasure
    {
        public static const OFFSET:int = 1;
        override public function increment(value:int):int { return super.increment(value) + OFFSET; }
        override public function write(value:int):void { super.write(value); }
        public function record(value:int):int
        {
            super.last = increment(value);
            return super.last;
        }
    }

    // Isolate ASC's lexical XML namespace state from subsequent methods.
    internal final class NamespaceMeasure
    {
        public static function first(root:XML):XMLList
        {
            default xml namespace = "urn:first";
            return root.x;
        }

        public static function lookup(root:XML, uri:String):XMLList
        {
            default xml namespace = uri;
            return root.x;
        }
    }
}
