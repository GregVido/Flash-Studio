        private function addTextLineJobs():void
        {
            addProbe(2, "text-line-mirrors", "Régions miroir du texte", "Régions imbriquées, liaisons et limites des lignes", textLineMirrors);
            addProbe(2, "text-line-baselines", "Lignes de base du texte", "Police de référence, origine et limites des mots", textLineBaselines);
            addProbe(2, "text-justifier-locale", "Justifier selon la langue", "Type, options et erreurs Flash Text Engine", textJustifierLocale);
            addProbe(2, "text-justifier-east-asian", "Justification du japonais", "Largeurs, espaces idéographiques et césures", textJustifierEastAsian);
        }

        private function textJustifierLocale():String
        {
            var japanese:EastAsianJustifier = TextJustifier.getJustifierForLocale("ja-JP") as EastAsianJustifier;
            check(japanese != null && japanese.locale == "ja-JP" && japanese.lineJustification == "allButLast" &&
                japanese.justificationStyle == "pushInKinsoku" && !japanese.composeTrailingIdeographicSpaces,
                "Valeurs par défaut du justificateur japonais");
            check(TextJustifier.getJustifierForLocale("zh_Hans") is EastAsianJustifier &&
                TextJustifier.getJustifierForLocale("ko-KR") is EastAsianJustifier &&
                TextJustifier.getJustifierForLocale("en-US") is SpaceJustifier &&
                TextJustifier.getJustifierForLocale("JA-jp") is SpaceJustifier, "Sélection selon les préfixes de langue");
            japanese.justificationStyle = "prioritizeLeastAdjustment";
            japanese.composeTrailingIdeographicSpaces = true;
            var copy:EastAsianJustifier = japanese.clone() as EastAsianJustifier;
            japanese.justificationStyle = "pushOutOnly";
            check(copy != null && copy !== japanese && copy.locale == japanese.locale &&
                copy.justificationStyle == "prioritizeLeastAdjustment" && copy.composeTrailingIdeographicSpaces,
                "Clone indépendant");
            var invalidLocale:Boolean = false;
            var invalidStyle:Boolean = false;
            try { TextJustifier.getJustifierForLocale("j"); }
            catch (a:ArgumentError) { invalidLocale = a.errorID == 2004; }
            try { copy.justificationStyle = "unknown"; }
            catch (b:ArgumentError) { invalidStyle = b.errorID == 2008; }
            check(invalidLocale && invalidStyle, "Paramètres invalides refusés");
            return "Choix du justificateur, indépendance du clone et erreurs vérifiés";
        }

        private function textJustifierEastAsian():String
        {
            var format:ElementFormat = new ElementFormat(new FontDescription("_sans"), 20);
            var justifier:EastAsianJustifier = new EastAsianJustifier("ja", "allIncludingLast");
            var text:TextElement = new TextElement("\u6f22\u5b57\u6f22\u5b57", format);
            var block:TextBlock = new TextBlock(text, null, justifier);
            var line:TextLine = block.createTextLine(null, 120);
            check(line.rawTextLength == 4 && Math.abs(line.textWidth - 120) < 0.1 &&
                line.unjustifiedTextWidth < line.textWidth && line.getAtomBounds(3).x > 80,
                "Répartition de l’espace entre les idéogrammes");
            text = new TextElement("\u6f22\u5b57\u3000", format);
            var dropped:TextLine = new TextBlock(text, null, justifier).createTextLine(null, 85);
            justifier.composeTrailingIdeographicSpaces = true;
            text = new TextElement("\u6f22\u5b57\u3000", format);
            var included:TextLine = new TextBlock(text, null, justifier).createTextLine(null, 85);
            check(dropped.rawTextLength == 3 && included.rawTextLength == 3 &&
                included.unjustifiedTextWidth > dropped.unjustifiedTextWidth + 18 &&
                Math.abs(included.textWidth - 85) < 0.1, "Composition de l’espace idéographique de fin");
            text = new TextElement("\u6f22\u5b57\u3002\u6f22\u5b57", format);
            block = new TextBlock(text, null, justifier);
            var narrow:TextLine = block.createTextLine(null, 39);
            var wide:TextLine = block.createTextLine(null, 55);
            check(narrow.rawTextLength == 1 && wide.rawTextLength == 3, "Virgule ou point en début de ligne interdit");
            return "Césures, espacement intercaractère et espace de fin mesurés";
        }

        private function textLineMirrors():String
        {
            var format:ElementFormat = new ElementFormat(new FontDescription("Arial"), 16);
            var dispatch:EventDispatcher = new EventDispatcher();
            var text:TextElement = new TextElement("aa bb,cc dd ee ff", format, dispatch);
            var block:TextBlock = new TextBlock(text);
            var line:TextLine = block.createTextLine(null, 54);
            var next:TextLine = block.createTextLine(line, 54);
            var first:TextLineMirrorRegion = line.getMirrorRegion(dispatch);
            var second:TextLineMirrorRegion = next.getMirrorRegion(dispatch);
            var bounds:Rectangle = first.bounds;
            var atomBounds:Rectangle = line.getAtomBounds(0);
            check(first.element === text && first.mirror === dispatch && first.textLine === line &&
                first.previousRegion == null && first.nextRegion === second && second.previousRegion === first &&
                line.mirrorRegions.length == 1 && line.getMirrorRegion(new EventDispatcher()) == null,
                "Identité, liaisons ou recherche des régions miroir");
            check(Math.abs(bounds.width - line.textWidth) < 0.2 && Math.abs(bounds.x - atomBounds.x) < 0.2 &&
                Math.abs(bounds.y - atomBounds.y) < 0.2 && Math.abs(bounds.height - atomBounds.height) < 0.2, bounds + " · " + atomBounds);
            var groupMirror:EventDispatcher = new EventDispatcher();
            var subtext:TextElement = new TextElement(" CD", format, dispatch);
            var elements:Vector.<ContentElement> = new Vector.<ContentElement>();
            elements.push(new TextElement("AB", format), subtext);
            var group:GroupElement = new GroupElement(elements, format, groupMirror);
            var groupBlock:TextBlock = new TextBlock(group);
            var groupLine:TextLine = groupBlock.createTextLine(null, 200);
            var regions:Vector.<TextLineMirrorRegion> = groupLine.mirrorRegions;
            check(regions.length == 3 && regions[0].element === group && regions[1].element === group &&
                regions[2].element === subtext && regions[1].previousRegion === regions[0] &&
                regions[2].mirror === dispatch &&
                Math.abs(regions[1].bounds.x - regions[2].bounds.x) < 0.2, "Régions de groupe et d’élément");
            line.flushAtomData();
            check(line.getMirrorRegion(dispatch) === first && line.getAtomBounds(0).width == atomBounds.width,
                "Les données de région restent utilisables après purge du cache d’atomes");
            return "Régions imbriquées et reliées entre lignes, limites comparées aux atomes";
        }

        private function textLineBaselines():String
        {
            var format:ElementFormat = new ElementFormat(new FontDescription("Arial"), 16);
            var block:TextBlock = new TextBlock(new TextElement("aa bb", format));
            var line:TextLine = block.createTextLine(null, 200);
            var ascent:Number = line.getBaselinePosition(TextBaseline.ASCENT);
            var descent:Number = line.getBaselinePosition(TextBaseline.DESCENT);
            check(block.baselineFontSize == 12 && block.baselineFontDescription == null && block.baselineZero == TextBaseline.ROMAN &&
                line.getBaselinePosition(TextBaseline.ROMAN) == 0 && ascent < 0 && descent > 0 &&
                Math.abs(line.getBaselinePosition(TextBaseline.IDEOGRAPHIC_CENTER) - (ascent + descent) / 2) < 0.05 &&
                line.getAtomWordBoundaryOnLeft(0) && !line.getAtomWordBoundaryOnLeft(1) &&
                line.getAtomWordBoundaryOnLeft(2) && line.getAtomWordBoundaryOnLeft(3),
                "Lignes de base et limites des mots");
            var reference:FontDescription = new FontDescription("Arial");
            block.baselineFontDescription = reference;
            block.baselineFontSize = 24;
            block.baselineZero = TextBaseline.ASCENT;
            var next:TextLine = block.createTextLine(null, 200);
            var bounds:Rectangle = next.getAtomBounds(0);
            check(block.baselineFontDescription === reference && !reference.locked && block.baselineFontSize == 24 &&
                next.getBaselinePosition(TextBaseline.ASCENT) == 0 && bounds.y == 0 &&
                next.getBaselinePosition(TextBaseline.ROMAN) > -ascent &&
                bounds.height > line.getAtomBounds(0).height,
                "La taille de la police de référence fixe la géométrie verticale");
            return "Origine de la ligne, police de référence et limites de mots vérifiées";
        }
