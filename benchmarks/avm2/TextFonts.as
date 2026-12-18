        private function addFontJobs():void
        {
            addProbe(2, "text-font-glyphs", "Glyphes des polices intégrées", "Tables Unicode, classes liées et erreurs", fontGlyphProbe);
            addProbe(2, "text-font-cff", "Polices CFF et périphériques", "Disponibilité et mesure avec Flash Text Engine", fontCffProbe);
        }

        private function fontGlyphProbe():String
        {
            var plain:Font = new Font();
            check(plain.fontName == null && plain.fontStyle == null && plain.fontType == null &&
                !plain.hasGlyphs("") && !plain.hasGlyphs("A"), "Police sans données");
            var invalid:Boolean = false;
            try { plain.hasGlyphs(null); }
            catch (error:TypeError) { invalid = error.errorID == 2007; }
            check(invalid, "Valeur nulle refusée");
            var legacy:Font = new LabGlyphFont();
            var cff:Font = new LabCffFont();
            check(legacy.fontName == "X" && legacy.fontStyle == "regular" && legacy.fontType == "embedded" &&
                legacy.hasGlyphs("BA") && !legacy.hasGlyphs("AZ"), "Glyphes du DefineFont2 lié");
            check(cff.fontName == "Studio Lab CFF" && cff.fontStyle == "regular" && cff.fontType == "embeddedCFF" &&
                cff.hasGlyphs("AB") && !cff.hasGlyphs("Z"), "Glyphes du DefineFont4 lié");
            return "Les glyphes présents et absents sont vérifiés dans les deux formats incorporés";
        }

        private function fontCffProbe():String
        {
            check(FontDescription.isFontCompatible("Studio Lab CFF", "normal", "normal") &&
                !FontDescription.isFontCompatible("Studio Lab CFF", "bold", "normal") &&
                !FontDescription.isFontCompatible("X", "normal", "normal"), "Compatibilité des variantes CFF");
            check(!FontDescription.isDeviceFontCompatible("_sans", "normal", "normal") &&
                !FontDescription.isDeviceFontCompatible("Studio Missing Font DF19", "normal", "normal"),
                "Disponibilité réelle des polices de périphérique");
            var rejected:Boolean = false;
            try { FontDescription.isFontCompatible("Studio Lab CFF", "unknown", "normal"); }
            catch (error:ArgumentError) { rejected = error.errorID == 2008; }
            check(rejected, "Style inconnu refusé");
            var face:FontDescription = new FontDescription("Studio Lab CFF", "normal", "normal", "embeddedCFF");
            var text:TextElement = new TextElement("AB", new ElementFormat(face, 20));
            var line:TextLine = new TextBlock(text).createTextLine(null, 100);
            check(line != null && Math.abs(line.textWidth - 24) < 0.1, "Avance des glyphes incorporés");
            return "La police CFF rend deux glyphes avec une avance totale de 24 px";
        }
