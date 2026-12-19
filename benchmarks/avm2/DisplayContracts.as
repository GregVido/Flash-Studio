        private function addDisplayContractJobs():void
        {
            addProbe(2, "text-values", "Mesures et composition", "Métriques, plage IME et seuils d’anticrénelage", textValueProbe);
            addProbe(2, "text-raster", "Rendu des caractères", "Limites de netteté, épaisseur et grille de pixels", textRasterProbe);
            addProbe(2, "text-engine-dump", "Diagnostic de composition", "Comparer la ligne et le bloc de texte en XML", textDumpProbe);
            addProbe(2, "input-code-names", "Noms des touches", "Flèches, touches de fonction et commandes multimédias", keyboardNamesProbe);
            addProbe(2, "display-load-contract", "Chargement et rattachement", "Métadonnées, détachement et initialisation du chargeur", displayLoadProbe);
            addProbe(2, "display-sprite-controls", "Interactions et son", "Zone de clic, suivi des menus et volume indépendant", spriteControlProbe);
            addProbe(2, "display-viewport", "Découpage des objets", "Défilement, grille, fond opaque et restitution des pixels", viewportProbe, true, false, 3000);
            addProbe(2, "display-nine-slice", "Redimensionnement à neuf zones", "Conserver les bordures lors d’un étirement", nineSliceProbe);
            addProbe(2, "pixel-bender-math", "Pixel Bender · calcul", "Programme vectoriel, destination bitmap et tampon binaire", kernelMathProbe);
            addProbe(2, "pixel-bender-image", "Pixel Bender · texture", "Échantillonnage, coordonnées et copie de pixels", kernelImageProbe);
            addProbe(2, "pixel-bender-event", "Pixel Bender · fin de tâche", "Notification asynchrone et identité de la destination", kernelEventProbe, true, false, 3000);
        }

        private function nineSliceProbe():String
        {
            var outer:Sprite = new Sprite();
            var s:Sprite = new Sprite();
            outer.addChild(s);
            addChild(outer);
            s.graphics.beginFill(0xff0000);
            s.graphics.drawRect(0, 0, 4, 10);
            s.graphics.endFill();
            s.graphics.beginFill(0x0000ff);
            s.graphics.drawRect(4, 0, 12, 10);
            s.graphics.endFill();
            s.graphics.beginFill(0x00ff00);
            s.graphics.drawRect(16, 0, 4, 10);
            s.graphics.endFill();
            s.scale9Grid = new Rectangle(4, 2, 12, 6);
            s.scaleX = 3;
            var data:BitmapData = new BitmapData(60, 10, true, 0);
            data.draw(outer);
            var valid:Boolean = s.width == 60 && data.getPixel(2, 5) == 0xff0000 &&
                data.getPixel(7, 5) == 0xff && data.getPixel(51, 5) == 0xff && data.getPixel(58, 5) == 0xff00;
            data.dispose();
            removeChild(outer);
            check(valid, "Les bords de la grille se sont étirés");
            return "Bords de quatre pixels et centre bleu étiré";
        }

        private function kernelField(code:ByteArray, mode:int, type:int, register:int, mask:int, name:String):void
        {
            code.writeByte(0xa1);
            code.writeByte(mode);
            code.writeByte(type);
            code.writeShort(register);
            code.writeByte(mask);
            code.writeUTFBytes(name);
            code.writeByte(0);
        }

        private function kernelProgram(sample:Boolean):ByteArray
        {
            var code:ByteArray = new ByteArray();
            code.endian = Endian.LITTLE_ENDIAN;
            code.writeByte(0xa5);
            code.writeInt(1);
            code.writeByte(0xa4);
            code.writeShort(4);
            code.writeUTFBytes("Test");
            kernelField(code, 1, 2, 0, 12, "_OutCoord");
            if (sample)
            {
                code.writeByte(0xa3);
                code.writeByte(0);
                code.writeByte(4);
                code.writeUTFBytes("src");
                code.writeByte(0);
            }
            else kernelField(code, 1, 4, 1, 15, "tone");
            kernelField(code, 2, 4, 2, 15, "dst");
            if (sample)
            {
                // Sample input zero at the center of the output pixel.
                code.writeUnsignedInt(0xf1000230);
                code.writeUnsignedInt(0x00100000);
            }
            else
            {
                // Copy and square all four lanes of the parameter.
                code.writeUnsignedInt(0xf300021d);
                code.writeUnsignedInt(0x001b0001);
                code.writeUnsignedInt(0xf3000203);
                code.writeUnsignedInt(0x001b0001);
            }
            code.position = 0;
            return code;
        }

        private function kernelMathProbe():String
        {
            var shader:Shader = new Shader();
            check(shader.precisionHint == "full" && shader.data == null, "État initial du shader");
            shader.byteCode = kernelProgram(false);
            var tone:ShaderParameter = shader.data.tone;
            check(tone.index == 0 && tone.type == "float4" && tone.value == null, "Signature du paramètre");
            tone.value = [1, 0, 0.5, 1];
            var target:BitmapData = new BitmapData(2, 2, true, 0);
            var job:ShaderJob = new ShaderJob(shader, target);
            job.start(true);
            var pixel:uint = target.getPixel32(1, 1);
            target.dispose();
            check(pixel == 0xffff0040 && job.progress == 1 && job.shader === shader, "Pixel calculé " + pixel.toString(16));
            var bytes:ByteArray = new ByteArray();
            bytes.length = 64;
            var repeated:int = 0;
            try { job.start(true); }
            catch (error:ArgumentError) { repeated = error.errorID; }
            check(repeated == 2172, "Une tâche terminée ne peut pas être relancée");
            var output:ShaderJob = new ShaderJob(shader, bytes, 2, 2);
            check(output.width == 2 && output.height == 2 && output.target === bytes, "Destination binaire incorrecte");
            output.start(true);
            bytes.position = 0;
            check(bytes.readFloat() == 1 && bytes.readFloat() == 0 && bytes.readFloat() == 0.25 && bytes.readFloat() == 1,
                "Valeurs du tampon flottant incorrectes");
            return "RGBA ff0040ff et valeurs flottantes 1, 0, 0.25, 1";
        }

        private function kernelImageProbe():String
        {
            var shader:Shader = new Shader(kernelProgram(true));
            var input:ShaderInput = shader.data.src;
            var pixels:BitmapData = new BitmapData(3, 2, true, 0xff123456);
            pixels.setPixel32(2, 1, 0xff559988);
            input.input = pixels;
            var target:BitmapData = new BitmapData(3, 2, true, 0);
            var job:ShaderJob = new ShaderJob(shader, target);
            job.start(true);
            check(input.channels == 4 && input.index == 0 && input.input === pixels &&
                target.getPixel32(0, 0) == 0xff123456 && target.getPixel32(2, 1) == 0xff559988, "Échantillonnage décalé");
            var matrix:Matrix = new Matrix();
            var fill:GraphicsShaderFill = new GraphicsShaderFill(shader, matrix);
            check(fill.shader === shader && fill.matrix != null && fill is IGraphicsFill, "Remplissage incorrect");
            pixels.dispose();
            target.dispose();
            return "Deux pixels opposés sur une texture de 3 × 2";
        }

        private function kernelEventProbe():void
        {
            var shader:Shader = new Shader(kernelProgram(false));
            shader.data.tone.value = [0, 1, 0, 1];
            var target:BitmapData = new BitmapData(16, 16, true, 0);
            var job:ShaderJob = new ShaderJob(shader, target);
            var done:Function = function(event:ShaderEvent):void {
                var ok:Boolean = event.bitmapData === target && target.getPixel(7, 8) == 0x00ff00;
                finish(ok ? "pass" : "fail", "Pixel vert et référence de la destination");
            };
            cleanup = function():void { job.removeEventListener(ShaderEvent.COMPLETE, done); target.dispose(); };
            job.addEventListener(ShaderEvent.COMPLETE, done);
            job.start();
        }

        private function spriteControlProbe():String
        {
            var marker:XML = describeType(getDefinitionByName("flash.display.IDrawCommand"));
            check(marker.child("factory").length() == 1 && marker.child("factory")[0].children().length() == 0,
                "L’interface de dessin doit être résolue sans membres d’instance");
            var clip:MovieClip = new MovieClip();
            var area:Sprite = new Sprite();
            var button:SimpleButton = new SimpleButton();
            check(clip.enabled && !clip.trackAsMenu && !button.trackAsMenu && clip.hitArea == null, "Interaction par défaut");
            clip.enabled = false;
            clip.trackAsMenu = true;
            button.trackAsMenu = true;
            clip.hitArea = area;
            var volume:SoundTransform = new SoundTransform(0.25, 0.5);
            clip.soundTransform = volume;
            button.soundTransform = volume;
            volume.volume = 1;
            var copy:SoundTransform = button.soundTransform;
            copy.volume = 0;
            check(!clip.enabled && clip.trackAsMenu && button.trackAsMenu && clip.hitArea === area &&
                clip.soundTransform.volume == 0.25 && button.soundTransform.volume == 0.25, "État ou volume partagé");
            clip.hitArea = null;
            return "Zone de clic, activation et copie du volume vérifiées";
        }

        private function viewportProbe():void
        {
            var item:Sprite = new Sprite();
            item.graphics.beginFill(0xff0000);
            item.graphics.drawRect(0, 0, 20, 20);
            item.graphics.beginFill(0x0000ff);
            item.graphics.drawRect(30, 0, 20, 20);
            item.graphics.endFill();
            item.x = 100;
            item.y = 30;
            item.scaleX = 2;
            addChild(item);
            cleanup = function():void { removeChild(item); };
            item.opaqueBackground = 0xff112233;
            check(item.opaqueBackground == 0x112233, "Couleur de fond incorrecte");
            item.opaqueBackground = null;
            var grid:Rectangle = new Rectangle(5, 5, 10, 10);
            item.scale9Grid = grid;
            grid.x = 0;
            check(item.scale9Grid.x == 5, "Grille partagée");
            item.scale9Grid = null;
            item.scrollRect = new Rectangle(26.6, 0.6, 20.8, 16.3);
            var copy:Rectangle = item.scrollRect;
            copy.width = 3;
            check(item.scrollRect.x == 27 && item.scrollRect.width == 20, "Arrondi ou copie du rectangle");
            defer(function():void {
                var bmp:BitmapData = new BitmapData(30, 20, true, 0);
                bmp.draw(item);
                var point:Point = item.localToGlobal(new Point());
                var ok:Boolean = point.x == 46 && point.y == 29 && item.width == 40 && item.height == 16 &&
                    item.hitTestPoint(109, 35) && !item.hitTestPoint(75, 35) &&
                    bmp.getPixel32(2, 2) == 0 && bmp.getPixel(6, 2) == 255 && bmp.getPixel32(23, 2) == 0;
                var detail:String = point.x + "," + point.y + " · " + item.width + " × " + item.height + " · " + bmp.getPixel(6, 2);
                bmp.dispose();
                finish(ok ? "pass" : "fail", detail);
            }, 120);
        }

        private function textValueProbe():String
        {
            var extent:TextExtent = new TextExtent(12, 14, 16, 18, 9, 5);
            var range:CompositionAttributeRange = new CompositionAttributeRange(2, 7, true, false);
            var settings:CSMSettings = new CSMSettings(12, 0.25, 0.75);
            check(extent.width == 12 && extent.height == 14 && extent.textFieldWidth == 16 &&
                extent.textFieldHeight == 18 && extent.ascent == 9 && extent.descent == 5, "Métriques inversées");
            check(range.relativeStart == 2 && range.relativeEnd == 7 && range.selected && !range.converted,
                "Plage de saisie incorrecte");
            check(settings.fontSize == 12 && settings.insideCutoff == 0.25 && settings.outsideCutoff == 0.75,
                "Seuils incorrects");
            TextRenderer.setAdvancedAntiAliasingTable("LabFont", "regular", "light", [settings]);
            TextRenderer.setAdvancedAntiAliasingTable("LabFont", "regular", "light", []);
            return "Six mesures, composition et table de rendu vérifiées";
        }

        private function textRasterProbe():String
        {
            var field:TextField = new TextField();
            check(!field.alwaysShowSelection && !field.useRichTextClipboard && field.textInteractionMode == "normal" &&
                field.gridFitType == "pixel" && field.antiAliasType == "normal" && field.getImageReference("missing") == null,
                "État initial du champ incorrect");
            field.alwaysShowSelection = field.useRichTextClipboard = true;
            field.antiAliasType = "advanced";
            field.gridFitType = "subpixel";
            field.thickness = -800;
            field.sharpness = 600;
            check(field.alwaysShowSelection && field.useRichTextClipboard && field.antiAliasType == "advanced" &&
                field.gridFitType == "subpixel" && field.thickness == -200 && field.sharpness == 400, "Bornes de rendu incorrectes");
            var level:int = TextRenderer.maxLevel;
            var mode:String = TextRenderer.displayMode;
            var smoothing:String = TextRenderer.antiAliasType;
            TextRenderer.maxLevel = 3;
            TextRenderer.antiAliasType = "on";
            TextRenderer.displayMode = "crt";
            var ok:Boolean = TextRenderer.maxLevel == 3 && TextRenderer.antiAliasType == "on" && TextRenderer.displayMode == "crt";
            TextRenderer.maxLevel = level;
            TextRenderer.displayMode = mode;
            TextRenderer.antiAliasType = smoothing;
            check(ok, "Réglages globaux du rendu incorrects");
            return "Netteté 400 et épaisseur −200, réglages d’origine restaurés";
        }

        private function textDumpProbe():String
        {
            var block:TextBlock = new TextBlock(new TextElement("abc", new ElementFormat()));
            check(block.applyNonLinearFontScaling, "Mise à l’échelle initiale");
            block.applyNonLinearFontScaling = false;
            var line:TextLine = block.createTextLine(null, 200);
            var single:XML = new XML(line.dump());
            var whole:XML = new XML(block.dump());
            check(!block.applyNonLinearFontScaling && single.elements("elements").elements("glyph").length() == 3 &&
                whole.elements("line").elements("clusters").elements("cluster").length() == 3, "Description XML incomplète");
            return "Trois glyphes et trois groupes dans une ligne";
        }

        private function keyboardNamesProbe():String
        {
            var names:Array = Keyboard.CharCodeStrings;
            check(names === Keyboard.CharCodeStrings && names.length == 73 && names[0] == "Up" &&
                names[38] == "F35" && names[39] == "Insert" && names[72] == "PlayPause", "Table des touches incorrecte");
            return "73 noms partagés, de Up à PlayPause";
        }

        private function displayLoadProbe():String
        {
            var shape:Shape = new Shape();
            var parentClip:Sprite = new Sprite();
            parentClip.addChild(shape);
            check(shape.loaderInfo == null, "Métadonnées présentes avant rattachement");
            addChild(parentClip);
            var attached:Boolean = shape.loaderInfo === loaderInfo;
            removeChild(parentClip);
            check(attached && shape.loaderInfo == null && !loaderInfo.isURLInaccessible &&
                loaderInfo.childSandboxBridge == null && loaderInfo.parentSandboxBridge == null, "Métadonnées du parent incorrectes");
            var loader:AVLoader = new AVLoader();
            var options:JPEGXREncoderOptions = new JPEGXREncoderOptions();
            check(loader is Loader && loader.contentLoaderInfo.loader == loader && LoaderInfo.getLoaderInfoByDefinition(Shape) == null &&
                options.quantization == 20 && options.trimFlexBits == 0 && options.colorSpace == "auto", "Types et valeurs par défaut");
            return "Attachement, détachement, AVLoader et options JPEG XR vérifiés";
        }
