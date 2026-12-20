        private function addProbe(group:int, id:String, title:String, description:String, work:Function, asynchronous:Boolean = false,
            context:Boolean = false, limit:int = 2500):void
        {
            jobs.push({group:group, id:id, title:title, description:description, work:work, async:asynchronous,
                context:context, limit:limit, status:"pending", detail:description, ms:null});
        }

        private function buildJobs():void
        {
            addProbe(1, "api-device-reflection", "Réflexion audio et GPU", "Membres visibles avant l’ouverture d’un canal ou d’un contexte", deviceReflectionProbe);
            addProbe(1, "integer", "Entiers et opérations bit à bit", "Débordement signé, décalages et boucle déterministe", integerProbe, true, false, 8000);
            addProbe(1, "math", "Calcul flottant", "Math.sqrt, sin, cos, modulo et conversions", mathProbe, true, false, 8000);
            addProbe(1, "dispatch", "Classes, héritage et interfaces", "Override, appels super, casts et accès dynamique", dispatchProbe);
            addProbe(1, "flow", "Contrôle de flux", "switch, break, continue, try/catch/finally et type d’exception", flowProbe);
            addProbe(1, "closures", "Fermetures et callbacks", "Paramètres par défaut, arguments rest et Function.apply", closureProbe);
            addProbe(1, "collection", "Array, Vector et Dictionary", "Tri, itération, recherche, identité de clé", collectionProbe);
            addProbe(1, "strings", "String, RegExp et Date", "Accents, expression régulière et date UTC", stringsProbe);
            addProbe(1, "xml", "XML et E4X", "Espaces de noms, attributs, descendants et modification", xmlProbe);
            addProbe(1, "json", "JSON", "Aller-retour et fonction de transformation", jsonProbe);
            addProbe(1, "binary", "ByteArray et encodages", "Endianness, types numériques et UTF-8", bytesProbe);
            addProbe(1, "compression", "Compression binaire", "ZLIB, DEFLATE, LZMA et intégrité des données", compressionProbe);
            addProbe(1, "amf", "Sérialisation AMF", "readObject/writeObject, clés dynamiques et tableaux", amfProbe);
            addProbe(1, "timer", "Timers et événements", "Ordonnancement asynchrone et compteur de ticks", timerProbe, true);
            addProbe(1, "storage", "SharedObject", "Aller-retour d’une valeur et restauration de sa valeur initiale", sharedProbe);
            addStorageJobs();

            addProbe(2, "graphics", "Tracés vectoriels", "Courbes, dégradé et lecture d’un pixel rendu", graphicsProbe);
            addVectorGraphicsJobs();
            addAffineGeometryJobs();
            addSpatialGeometryJobs();
            addProbe(2, "bitmap", "BitmapData", "Copie, ColorTransform, rectangle et pixels", bitmapProbe);
            addProbe(2, "filters", "Filtres", "BlurFilter, ColorMatrixFilter, GlowFilter et clone", filtersProbe);
            addProbe(2, "display", "Hiérarchie d’affichage", "Masque, indices, coordonnées, hitTest et propagation", displayProbe);
            addProbe(2, "text", "Texte riche", "HTML, styles, TextFormat, sélection et mesures", textProbe);
            addProbe(2, "timeline", "Timeline native", "Goto, lecture, arrêt et propriété currentFrame", timelineProbe);
            addTimelineJobs();
            addProbe(2, "render", "Cadence avec objets en mouvement", "120 MovieClips animés pendant 90 images", frameProbe, true, false, 12000);

            addProbe(3, "projection", "Matrices 2D et 3D", "Matrix, Matrix3D, Vector3D et projection", projectionProbe);
            addProbe(3, "depth", "Transformations de la display list", "Rotation d’axe, z et PerspectiveProjection", depthProbe);
            addProbe(3, "gpu", "Stage3D · triangle AGAL", "Demande du contexte, deux shaders, buffers, dessin et lecture d’un pixel",
                stage3DProbe, true, true, 6000);
            addProbe(3, "gpu-textures", "Stage3D · textures et cibles", "AGAL tex, tampons binaires, cube et seconde passe", textureProbe, true, true, 6000);
            addProbe(3, "shader-filter", "Filtre Pixel Bender", "Extensions, décalage et pixels de sortie", shaderFilterProbe);

            addProbe(4, "sound", "Synthèse audio", "SampleDataEvent, stéréo, gravité et nettoyage du canal", audioProbe, true, true, 4000);
            addProbe(4, "spectrum", "Analyse audio", "SoundMixer.computeSpectrum et vérification des 512 fréquences", spectrumProbe);
            addProbe(4, "media", "Formats et disponibilité des médias", "SoundTransform, Video, Camera.names et Microphone.names", mediaProbe);
            addProbe(4, "stereo", "Matrice stéréo", "Panoramique, routage croisé et copie du mixage", stereoProbe);
            addProbe(4, "video-settings", "Profil de capture", "Mode, qualité, trames clés et profil H.264", videoSettingsProbe);
            addProbe(5, "stream-info", "Suivi de NetStream", "Inventaire des flux, compteurs, tampon et encodage AMF", streamInfoProbe);

            addBytecodeJobs();
            addRuntimeJobs();
            addNetworkServiceJobs();
            addCompatibilityJobs();
            addEventJobs();
            addDisplayContractJobs();
            addContextMenuJobs();
            addDisplayListJobs();
            addInputFocusJobs();
            addMouseCursorJobs();
            addGameControllerJobs();
            addAccessibilityJobs();
            addSpriteDraggingJobs();
            addStageControlJobs();
            addBitmapJobs();
            addTextFieldJobs();
            addStaticTextJobs();
            addFontJobs();
            addRichTextEditingJobs();
            addTextEngineJobs();
            addTextLineJobs();
            addPerlinJobs();
            addStreamingJobs();
            addNetworkJobs();
        }

        private function integerProbe():void
        {
            var carry:uint = uint(0xFFFFFFFF) + 1;
            check(carry == 0 && (0x12345678 >>> 8) == 0x123456, "Débordement ou décalage incorrect");
            check(integerDigest(50000) == 2688572423, "Somme de contrôle entière incorrecte");
            benchmark(50000, integerDigest, "Arithmétique 32 bits");
        }

        private function integerDigest(n:int):uint
        {
            var digest:uint = 7;
            for (var i:int = 0; i < n; i++)
                digest = (digest * 33) ^ i;
            return digest;
        }

        private function mathProbe():void
        {
            check(Math.abs(Math.sqrt(2) * Math.sqrt(2) - 2) < 0.0000001 && Number("1.5") % 1 == 0.5, "Calcul flottant incorrect");
            benchmark(16000, trigDigest, "Trigonométrie");
        }

        private function trigDigest(n:int):Number
        {
            var digest:Number = 0;
            for (var i:int = 0; i < n; i++)
                digest += Math.sin(i / 13) * Math.cos(i / 17) + Math.sqrt(i % 97);
            return Math.round(digest * 100) / 100;
        }

        private function dispatchProbe():String
        {
            var object:Object = new Measure();
            var dispatch:IMeasure = object as IMeasure;
            check(dispatch != null && object is BaseMeasure && dispatch.increment(40) == 42, "Dispatch virtuel incorrect");
            var dynamicValue:Object = {n:1};
            dynamicValue["m"] = 2;
            var existed:Boolean = ("m" in dynamicValue);
            delete dynamicValue["m"];
            check(existed && !("m" in dynamicValue) && dynamicValue.n === 1, "Accès dynamique incorrect");
            return "Contrat d’interface, super et suppression de propriété";
        }

        private function flowProbe():String
        {
            var sum:int = 0;
            for (var i:int = 0; i < 10; i++)
            {
                if (i == 6) break;
                switch (i)
                {
                    case 0: continue;
                    case 4: sum += 20; break;
                    default: sum += i; break;
                }
            }
            try { throw new RangeError("témoin"); }
            catch (error:RangeError) { if (error.message == "témoin") sum += 7; }
            finally { sum += 11; }
            check(sum == 49, "Contrôle de flux incorrect · " + sum);
            return "Somme témoin " + sum;
        }

        private function closureProbe():String
        {
            var own:int = 10;
            var callback:Function = function(value:int = 2, ...additional):int
            {
                own += value + additional.length;
                return own;
            };
            check(callback() == 12 && callback.apply(null, [5, "a", "b"]) == 19, "Capture ou paramètres rest incorrects");
            return "Valeur capturée " + own;
        }

        private function collectionProbe():String
        {
            var values:Vector.<int> = Vector.<int>([9, 2, 4]);
            values.push(6);
            var sum:int = 0;
            for each (var value:int in values)
                sum += value;
            var array:Array = [9, 2, 4, 6];
            array.sort(Array.NUMERIC);
            var token:Object = {};
            var dictionary:Dictionary = new Dictionary();
            dictionary[token] = values[1];
            check(sum == 21 && array.join(",") == "2,4,6,9" && values.indexOf(4) == 2 && dictionary[token] == 2,
                "Les collections divergent");
            return "Vector " + sum + " · Array " + array.join("/");
        }

        private function stringsProbe():String
        {
            var text:String = "Flash Été 2048";
            var matches:Array = text.match(/\d+/g);
            var date:Date = new Date(Date.UTC(2024, 1, 29));
            check(text.substr(6, 3) == "Été" && matches != null && matches[0] == "2048" &&
                date.getUTCDate() == 29 && date.getUTCMonth() == 1, "Texte, expression régulière ou calendrier incorrect");
            return "UTF-16, motif 2048, 29 février en UTC";
        }

        private function xmlProbe():String
        {
            var xml:XML = new XML("<root xmlns='urn:lab'><item id='1'>alpha</item><item id='2'>beta</item></root>");
            var items:XMLList = xml.descendants(new QName("urn:lab", "item"));
            check(items.length() == 2 && items[0].attribute("id").toString() == "1", "Navigation E4X incorrecte");
            items[1].setChildren("gamma");
            check(xml.toXMLString().indexOf("gamma") >= 0, "Mutation E4X non propagée");
            return items.length() + " éléments dans l’espace de noms urn:lab";
        }

        private function jsonProbe():String
        {
            var source:Object = {label:"étoile", count:7, values:[true, false, null]};
            var output:Object = JSON.parse(JSON.stringify(source));
            check(output.label == source.label && output.count === 7 && output.values.length == 3 && output.values[2] == null,
                "Aller-retour JSON incorrect");
            return "Objet, tableaux, booléens, null et accents";
        }

        private function bytesProbe():String
        {
            var data:ByteArray = new ByteArray();
            data.endian = Endian.LITTLE_ENDIAN;
            data.writeUnsignedInt(0x12345678);
            data.writeDouble(123.25);
            data.writeUTF("Été ✓");
            data.position = 0;
            check(data.readUnsignedByte() == 0x78 && data.readUnsignedByte() == 0x56, "Ordre des octets incorrect");
            data.position = 4;
            check(data.readDouble() == 123.25 && data.readUTF() == "Été ✓" && data.bytesAvailable == 0, "Lecture binaire incorrecte");
            return data.length + " octets consommés";
        }

        private function compressionProbe():String
        {
            var algorithm:String;
            var source:String = "";
            for (var i:int = 0; i < 220; i++) source += "AVM2|DATA|";
            var sizes:Array = [];
            for each (algorithm in ["zlib", "deflate", "lzma"])
            {
                var data:ByteArray = new ByteArray();
                data.writeUTFBytes(source);
                data.compress(algorithm);
                sizes.push(algorithm + " " + data.length + " o");
                data.uncompress(algorithm);
                data.position = 0;
                check(data.readUTFBytes(data.length) == source, "Compression " + algorithm + " incorrecte");
            }
            return sizes.join(" · ");
        }

        private function amfProbe():String
        {
            var data:ByteArray = new ByteArray();
            data.objectEncoding = ObjectEncoding.AMF3;
            var source:Object = {ids:[2, 3, 5], message:"écho"};
            data.writeObject(source);
            data.position = 0;
            var decoded:Object = data.readObject();
            check(decoded.message == "écho" && decoded.ids.join(",") == "2,3,5", "Aller-retour AMF3 incorrect");
            return "AMF3 · " + data.length + " octets";
        }

        private function timerProbe():void
        {
            var clock:Timer = new Timer(22, 3);
            var ticks:int = 0;
            clock.addEventListener(TimerEvent.TIMER, function(event:TimerEvent):void { ticks++; });
            clock.addEventListener(TimerEvent.TIMER_COMPLETE, function(event:TimerEvent):void
            {
                finish(ticks == 3 ? "pass" : "fail", ticks + " événements sur 3 attendus");
            });
            cleanup = function():void { clock.stop(); };
            clock.start();
        }

        private function sharedProbe():String
        {
            var shared:SharedObject = SharedObject.getLocal("FlashStudioAvm2Lab");
            var old:* = shared.data.probe;
            shared.data.probe = 591;
            try { check(shared.data.probe === 591, "Le stockage local ne conserve pas la valeur"); }
            finally
            {
                if (old === undefined) delete shared.data.probe;
                else shared.data.probe = old;
            }
            return "Valeur vérifiée et restaurée, sans flush";
        }

        private function graphicsProbe():String
        {
            var shape:Shape = new Shape();
            var matrix:Matrix = new Matrix();
            matrix.createGradientBox(64, 64);
            var colors:Array = [0x223377, 0x53E8CE];
            shape.graphics.beginGradientFill(GradientType.LINEAR, colors, [1, 1], [0, 255], matrix);
            shape.graphics.moveTo(2, 2);
            shape.graphics.lineTo(62, 2);
            shape.graphics.cubicCurveTo(64, 10, 64, 54, 62, 62);
            shape.graphics.lineTo(2, 62);
            shape.graphics.curveTo(0, 16, 2, 2);
            shape.graphics.endFill();
            var pixels:BitmapData = new BitmapData(64, 64, true, 0);
            pixels.draw(shape);
            var pixel:uint = pixels.getPixel32(32, 32);
            pixels.dispose();
            check((pixel >>> 24) == 255, "Le vecteur n’a pas rendu de pixel opaque");
            return "Pixel intérieur 0x" + pixel.toString(16);
        }

        private function bitmapProbe():String
        {
            var bitmap:BitmapData = new BitmapData(32, 32, true, 0);
            bitmap.fillRect(new Rectangle(4, 4, 8, 8), 0xFFAA1133);
            var copy:BitmapData = new BitmapData(32, 32, true, 0);
            copy.copyPixels(bitmap, new Rectangle(4, 4, 8, 8), new Point(2, 2));
            copy.colorTransform(new Rectangle(2, 2, 8, 8), new ColorTransform(0, 1, 1, 1, 32));
            var color:uint = copy.getPixel32(3, 3);
            var raw:ByteArray = copy.getPixels(new Rectangle(2, 2, 8, 8));
            bitmap.dispose();
            copy.dispose();
            check(color == 0xFF201133 && raw.length == 256, "Copie bitmap ou transformée de couleur incorrecte");
            return "0x" + color.toString(16) + " · " + raw.length + " octets";
        }

        private function filtersProbe():String
        {
            var g:GlowFilter = new GlowFilter(0x67CCFF, 0.8, 4, 5, 2, 2);
            var clone:GlowFilter = g.clone() as GlowFilter;
            var pixels:BitmapData = new BitmapData(30, 30, true, 0);
            var region:Rectangle = new Rectangle(10, 10, 10, 10);
            pixels.fillRect(region, 0xFF223344);
            var bounds:Rectangle = pixels.generateFilterRect(region, new BlurFilter(6, 6, 1));
            var output:BitmapData = pixels.clone();
            output.applyFilter(pixels, region, new Point(10, 10), new ColorMatrixFilter([
                0,0,0,0,40, 0,1,0,0,0, 0,0,1,0,0, 0,0,0,1,0]));
            var pixel:uint = output.getPixel32(12, 12);
            pixels.dispose();
            output.dispose();
            check(clone != g && clone.blurY == 5 && bounds.width >= 10 && pixel == 0xFF283344, "Filtrage ou clonage incorrect");
            return "Halo cloné, contour élargi et pixel transformé";
        }

        private function displayProbe():String
        {
            var root:Sprite = new Sprite();
            var child:Sprite = new Sprite();
            var maskShape:Shape = new Shape();
            child.graphics.beginFill(AQUA);
            child.graphics.drawRect(0, 0, 40, 40);
            child.graphics.endFill();
            maskShape.graphics.beginFill(PAPER);
            maskShape.graphics.drawRect(0, 0, 25, 30);
            maskShape.graphics.endFill();
            addChild(root);
            root.x = -150;
            try
            {
                root.addChild(child);
                root.addChild(maskShape);
                child.mask = maskShape;
                var seen:int = 0;
                root.addEventListener("labBubble", function(event:Event):void { seen++; });
                child.dispatchEvent(new Event("labBubble", true));
                var global:Point = child.localToGlobal(new Point(5, 6));
                var local:Point = child.globalToLocal(global);
                check(root.getChildIndex(child) == 0 && child.hitTestPoint(global.x, global.y) && seen == 1 &&
                    Math.abs(local.x - 5) < 0.01 && Math.abs(local.y - 6) < 0.01, "Hiérarchie, transformation ou événement incorrect");
            }
            finally { removeChild(root); }
            return "Propagation, masque et conversion de coordonnées";
        }

        private function textProbe():String
        {
            var field:TextField = new TextField();
            field.width = 180;
            field.height = 55;
            field.multiline = true;
            field.wordWrap = true;
            field.defaultTextFormat = new TextFormat("_sans", 14, PAPER);
            field.htmlText = "<b>Flash</b> <font color='#53E8CE'>Studio</font><br>Texte";
            field.setSelection(0, 5);
            var extent:Number = field.textWidth;
            check(field.text.indexOf("Studio") >= 0 && extent > 10 && field.numLines == 2 && field.selectionEndIndex == 5,
                "Texte, retour à la ligne ou sélection incorrects");
            return field.numLines + " lignes · " + extent.toFixed(1) + " px";
        }

        private function timelineProbe():String
        {
            var nativeTimeline:MovieClip = getChildByName("nativeTimeline") as MovieClip;
            check(nativeTimeline != null && nativeTimeline.totalFrames == 120, "Clip natif du catalogue introuvable");
            nativeTimeline.gotoAndStop(30);
            check(nativeTimeline.currentFrame === 30, "gotoAndStop n’applique pas le numéro d’image");
            nativeTimeline.gotoAndPlay(1);
            return nativeTimeline.totalFrames + " images · retour à la première";
        }

        private function frameProbe():void
        {
            var cloud:Sprite = new Sprite();
            var particles:Array = [];
            for (var i:int = 0; i < 120; i++)
            {
                var shape:MovieClip = new MovieClip();
                shape.graphics.beginFill(i % 2 == 0 ? AQUA : BLUE, 0.35);
                shape.graphics.drawCircle(0, 0, 5 + i % 4);
                shape.graphics.endFill();
                cloud.addChild(shape);
                particles.push(shape);
            }
            addChild(cloud);
            var frames:int = 0;
            var histogram:Array = [];
            var last:int = 0;
            var tick:Function = function(event:Event):void
            {
                var current:int = getTimer();
                if (last)
                    histogram.push(current - last);
                last = current;
                frames++;
                for (var j:int = 0; j < particles.length; j++)
                {
                    particles[j].x = 668 + Math.cos(frames * 0.024 + j * 2.4) * (125 + j % 8 * 19);
                    particles[j].y = 396 + Math.sin(frames * 0.028 + j * 2.4) * (65 + j % 9 * 12);
                }
                if (histogram.length == 90)
                {
                    histogram.sort(numberOrder);
                    activeJob.metrics = {frames:histogram.length, medianMs:histogram[45], p95Ms:histogram[85]};
                    finish("pass", "90 images · médiane " + histogram[45] + " ms · P95 " + histogram[85] + " ms");
                }
            };
            cleanup = function():void
            {
                removeEventListener(Event.ENTER_FRAME, tick);
                removeChild(cloud);
            };
            addEventListener(Event.ENTER_FRAME, tick);
        }

        private function projectionProbe():String
        {
            var m:Matrix = new Matrix(2, 0, 0, 3, 10, 20);
            var xy:Point = m.transformPoint(new Point(4, 5));
            m.invert();
            var recovered:Point = m.transformPoint(xy);
            var world:Matrix3D = new Matrix3D();
            world.appendRotation(90, Vector3D.Z_AXIS);
            var rotated:Vector3D = world.transformVector(new Vector3D(1, 0, 0));
            var projected:Vector3D = Utils3D.projectVector(world, new Vector3D(1, 0, 0));
            check(Point.distance(recovered, new Point(4, 5)) < 0.001 && Math.abs(rotated.y - 1) < 0.001 &&
                Math.abs(projected.y - 1) < 0.001, "Projection ou transformation incorrecte");
            return "Inverse 2D et rotation de 90° vérifiées";
        }

        private function depthProbe():String
        {
            var shape:Sprite = new Sprite();
            shape.rotationX = 21;
            shape.rotationY = -30;
            shape.z = 150;
            var perspective:PerspectiveProjection = new PerspectiveProjection();
            perspective.fieldOfView = 42;
            perspective.projectionCenter = new Point(180, 90);
            shape.transform.perspectiveProjection = perspective;
            var matrix:Matrix3D = shape.transform.matrix3D;
            check(matrix != null && Math.abs(matrix.position.z - 150) < 0.01 &&
                Math.abs(perspective.fieldOfView - 42) < 0.01, "Transformation 3D incorrecte");
            return "z=150 · champ de vision 42°";
        }

        private function agalHeader(fragment:Boolean):ByteArray
        {
            var shader:ByteArray = new ByteArray();
            shader.endian = Endian.LITTLE_ENDIAN;
            shader.writeByte(0xA0);
            shader.writeUnsignedInt(1);
            shader.writeByte(0xA1);
            shader.writeByte(fragment ? 1 : 0);
            return shader;
        }

        private function agalMove(shader:ByteArray, destinationType:int, sourceType:int, sourceIndex:int):void
        {
            shader.writeUnsignedInt(0);
            shader.writeShort(0);
            shader.writeByte(15);
            shader.writeByte(destinationType);
            shader.writeShort(sourceIndex);
            shader.writeByte(0);
            shader.writeByte(0xE4);
            shader.writeByte(sourceType);
            shader.writeByte(0);
            shader.writeByte(0);
            shader.writeByte(0);
            shader.writeUnsignedInt(0);
            shader.writeUnsignedInt(0);
        }

        private function stage3DProbe():void { requestGpu(gpuTriangle); }
        private function textureProbe():void { requestGpu(gpuTextures, true); }
        private function videoTextureProbe():void { requestGpu(gpuVideo, true); }

        private function requestGpu(render:Function, baseline:Boolean = false):void
        {
            if (!stage.stage3Ds || !stage.stage3Ds.length)
            {
                finish("skip", "Le moteur ne fournit pas de surface Stage3D");
                return;
            }
            var surface:Stage3D = stage.stage3Ds[0];
            var readyGPU:Function = function(event:Event):void
            {
                try
                {
                    var detail:String = render(surface.context3D);
                    if (detail != null) finish("pass", detail);
                }
                catch (error:Error) { finish("fail", error.message); }
            };
            var unavailable:Function = function(event:ErrorEvent):void { finish("skip", "Contexte GPU indisponible · " + event.text); };
            surface.addEventListener(Event.CONTEXT3D_CREATE, readyGPU);
            surface.addEventListener(ErrorEvent.ERROR, unavailable);
            cleanup = function():void
            {
                surface.removeEventListener(Event.CONTEXT3D_CREATE, readyGPU);
                surface.removeEventListener(ErrorEvent.ERROR, unavailable);
                if (surface.context3D) surface.context3D.dispose(false);
            };
            if (baseline) surface.requestContext3D(Context3DRenderMode.AUTO, Context3DProfile.BASELINE);
            else surface.requestContext3DMatchingProfiles(Vector.<String>([Context3DProfile.BASELINE]));
        }

        private function gpuTriangle(gpu:Context3D):String
        {
            var vertex:ByteArray = agalHeader(false);
            agalMove(vertex, 3, 0, 0);
            agalMove(vertex, 4, 0, 1);
            var fragment:ByteArray = agalHeader(true);
            agalMove(fragment, 3, 4, 0);
            vertex.position = fragment.position = 0;
            gpu.configureBackBuffer(64, 64, 0, false);
            gpu.setCulling(Context3DTriangleFace.NONE);
            var program:Program3D = gpu.createProgram();
            var vertices:VertexBuffer3D = gpu.createVertexBuffer(3, 7);
            var indices:IndexBuffer3D = gpu.createIndexBuffer(3);
            var bitmap:BitmapData = new BitmapData(64, 64, true, 0);
            var sampled:uint;
            try
            {
                program.upload(vertex, fragment);
                vertices.uploadFromVector(Vector.<Number>([-0.8,-0.8,0.5, 0,1,0.25,1, 0,0.8,0.5, 0,1,0.25,1,
                    0.8,-0.8,0.5, 0,1,0.25,1]), 0, 3);
                indices.uploadFromVector(Vector.<uint>([0, 1, 2]), 0, 3);
                gpu.clear(0, 0, 0, 1);
                gpu.setProgram(program);
                gpu.setVertexBufferAt(0, vertices, 0, Context3DVertexBufferFormat.FLOAT_3);
                gpu.setVertexBufferAt(1, vertices, 3, Context3DVertexBufferFormat.FLOAT_4);
                gpu.drawTriangles(indices);
                gpu.drawToBitmapData(bitmap);
                sampled = bitmap.getPixel(32, 32);
                gpu.present();
            }
            finally
            {
                program.dispose();
                vertices.dispose();
                indices.dispose();
                bitmap.dispose();
            }
            check((sampled & 0x00FF00) > 0x009000, "Le triangle ne couvre pas le pixel central");
            return "Pixel GPU 0x" + sampled.toString(16) + " · " + gpu.driverInfo;
        }

        private function audioProbe():void
        {
            var sound:Sound = new Sound();
            var player:SoundChannel;
            var generated:int = 0;
            var synthesize:Function = function(event:SampleDataEvent):void
            {
                for (var i:int = 0; i < 2048; i++)
                {
                    var value:Number = Math.sin((event.position + i) * 2 * Math.PI * 440 / 44100) * 0.1;
                    event.data.writeFloat(value);
                    event.data.writeFloat(value);
                }
                generated += 2048;
                if (generated == 4096)
                    defer(audioDone, 1);
            };
            var audioDone:Function = function():void { finish("pass", generated + " échantillons par canal, sortie muette"); };
            cleanup = function():void
            {
                sound.removeEventListener(SampleDataEvent.SAMPLE_DATA, synthesize);
                if (player) player.stop();
            };
            sound.addEventListener(SampleDataEvent.SAMPLE_DATA, synthesize);
            player = sound.play(0, 0, new SoundTransform(0));
            if (!player) finish("skip", "Aucun canal audio disponible");
        }

        private function spectrumProbe():String
        {
            var buffer:ByteArray = new ByteArray();
            SoundMixer.computeSpectrum(buffer, true);
            check(buffer.length == 2048, "Nombre de bandes audio incorrect · " + buffer.length);
            return "512 bandes Float32, soit " + buffer.length + " octets";
        }

        private function mediaProbe():String
        {
            var video:Video = new Video(160, 90);
            var mix:SoundTransform = new SoundTransform(0.5, -0.5);
            check(video.width == 160 && video.height == 90 && mix.volume == 0.5 && Math.abs(mix.pan + 0.5) < 0.0001,
                "Paramètres média reçus · " + video.width + "×" + video.height + " · volume " + mix.volume + " · pan " + mix.pan);
            return "Vidéo 160×90 · " + Camera.names.length + " caméras · " + Microphone.names.length + " micros annoncés";
        }
