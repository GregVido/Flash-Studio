        private function addTextEngineJobs():void
        {
            addProbe(2, "fte-formats", "Formats du moteur de texte", "Polices, styles, verrouillage et métriques", fteFormatProbe);
            addProbe(2, "fte-groups", "Composition d’éléments de texte", "Imbrication, index, division et fusion", fteGroupProbe);
            addProbe(2, "fte-lines", "Composition de lignes", "Largeur, limites des atomes et réutilisation d’une ligne", fteLineProbe);
            addProbe(2, "fte-display", "Rendu d’une ligne de texte", "Liste d’affichage, graphisme incorporé et pixels dessinés", fteDisplayProbe);
            addProbe(2, "fte-tabs", "Tabulations typographiques", "Tabulations de départ et de fin aux positions demandées", fteTabsProbe);
            addProbe(2, "fte-justify", "Justification des lignes", "Largeur naturelle, alignement, clonage et espacement", fteJustifyProbe);
        }

        private function fteFormatProbe():String
        {
            var font:FontDescription = new FontDescription("_sans", FontWeight.BOLD);
            var format:ElementFormat = new ElementFormat(font, 24, 0x1199AA);
            var copy:ElementFormat = format.clone();
            copy.fontSize = 36;
            copy.locked = true;
            var locked:Boolean = false;
            try { copy.color = 0xff0000; }
            catch (error:Error) { locked = true; }
            var metrics:FontMetrics = format.getFontMetrics();
            var measured:FontMetrics = new FontMetrics(new Rectangle(0, -20, 24, 26), -6, 1, 2, 1, 3, 0.6, -8, 0.6, 4);
            check(locked && copy.color == 0x1199AA && format.fontSize == 24 && copy.fontSize == 36 &&
                font.fontWeight == FontWeight.BOLD && metrics.emBox.height > 0 && measured.emBox.y == -20 &&
                measured.strikethroughOffset == -6 && measured.superscriptOffset == -8 && measured.lineGap == 4,
                "Les métriques, le clone ou le verrouillage du format sont incorrects");
            return "Format 24 px, clone 36 px et boîte de police vérifiés";
        }

        private function fteGroupProbe():String
        {
            var format:ElementFormat = new ElementFormat(new FontDescription("_sans"), 18);
            var first:TextElement = new TextElement("mer", format);
            var second:TextElement = new TextElement("veille", format);
            var group:GroupElement = new GroupElement(Vector.<ContentElement>([first, second]));
            var block:TextBlock = new TextBlock(group);
            check(group.text == "merveille" && second.groupElement == group && second.textBlock == block &&
                second.textBlockBeginIndex == 3 && group.getElementAtCharIndex(4) == second, "Index ou parent de l’élément incorrect");
            var tail:TextElement = group.splitTextElement(1, 2);
            check(tail.text == "ille" && group.elementCount == 3 && tail.textBlockBeginIndex == 5,
                "Division d’un élément incorrecte");
            var inner:GroupElement = group.groupElements(1, 3);
            check(inner.elementCount == 2 && tail.textBlockBeginIndex == 5, "L’imbrication a changé l’index de texte");
            group.ungroupElements(1);
            var merged:TextElement = group.mergeTextElements(0, 3);
            check(merged.text == "merveille" && group.elementCount == 1, "Fusion incorrecte");
            return "merveille · indices 3 et 5 conservés pendant les modifications";
        }

        private function fteLineProbe():String
        {
            var format:ElementFormat = new ElementFormat(new FontDescription("_typewriter"), 20);
            var value:TextElement = new TextElement("alpha bravo", format);
            var block:TextBlock = new TextBlock(value);
            var whole:TextLine = block.createTextLine(null, 300);
            var width:Number = whole.getAtomBounds(6).x + 1;
            var head:TextLine = block.recreateTextLine(whole, null, width);
            var tail:TextLine = block.createTextLine(head, 300);
            check(head == whole && tail.previousLine == head && head.nextLine == tail &&
                head.textBlockBeginIndex == 0 && tail.textBlockBeginIndex == 6 &&
                tail.getAtomTextBlockBeginIndex(0) == 6 && tail.getAtomTextBlockEndIndex(0) == 7 &&
                block.getTextLineAtCharIndex(8) == tail, "Découpe des lignes ou index des atomes incorrects");
            check(block.findNextAtomBoundary(6) == 7 && tail.getAtomBounds(0).height > 0 &&
                tail.specifiedWidth == 300 && tail.textHeight > 0, "Les métriques d’atome sont incorrectes");
            block.releaseLineCreationData();
            block.releaseLines(head, tail);
            check(block.firstLine == null && block.lastLine == null, "Les lignes n’ont pas été libérées");
            return "Retour à la ligne après alpha et indices 6–7 vérifiés";
        }

        private function fteDisplayProbe():String
        {
            var format:ElementFormat = new ElementFormat(new FontDescription("_sans"), 24, 0x2299EE);
            var graphic:Shape = new Shape();
            graphic.graphics.beginFill(0xFF5522);
            graphic.graphics.drawRect(0, 0, 8, 8);
            graphic.graphics.endFill();
            var graphicElement:GraphicElement = new GraphicElement(graphic, 8, 8, format);
            var group:GroupElement = new GroupElement(Vector.<ContentElement>([new TextElement("M", format), graphicElement]));
            var block:TextBlock = new TextBlock(group);
            var line:TextLine = block.createTextLine(null, 120);
            addChild(line);
            var bounds:Rectangle = line.getAtomBounds(0);
            var attached:Boolean = line.stage != null && line.height > 0 && line.hasGraphicElement &&
                line.getAtomGraphic(1) == graphic;
            removeChild(line);
            check(attached && bounds.width > 0 && group.rawText.length == 2 && group.text == "M",
                "Le texte ou le graphisme ne sont pas attachés à la ligne");
            var image:BitmapData = new BitmapData(84, 48, true, 0);
            image.draw(line, new Matrix(1, 0, 0, 1, 4, 33));
            var colors:Vector.<uint> = image.getVector(image.rect);
            image.dispose();
            check(countFtePixels(colors) > 10, "Le texte n’est pas présent dans les pixels du bitmap");
            return "Rendu visible du glyphe dans BitmapData, avec graphisme incorporé";
        }

        private function countFtePixels(colors:Vector.<uint>):int
        {
            var count:int = 0;
            for each (var color:uint in colors)
            {
                if ((color & 0xFFFFFF) == 0x2299EE && color >>> 24 > 80) count++;
            }
            return count;
        }

        private function fteTabsProbe():String
        {
            var format:ElementFormat = new ElementFormat(new FontDescription("_typewriter"), 20);
            var block:TextBlock = new TextBlock(new TextElement("A\tB\tC", format));
            var tabs:Vector.<TabStop> = Vector.<TabStop>([new TabStop(TabAlignment.START, 60), new TabStop(TabAlignment.END, 156)]);
            block.tabStops = tabs;
            var line:TextLine = block.createTextLine(null, 220);
            check(line.hasTabs && line.atomCount == 5 && block.tabStops[1].position == 156,
                "Les deux tabulations n’ont pas été conservées");
            check(Math.abs(line.getAtomBounds(2).left - 60) < 1 &&
                Math.abs(line.getAtomBounds(4).right - 156) < 1, "Les bords des colonnes sont mal alignés");
            return "Premier bord gauche à 60 px, second bord droit à 156 px";
        }

        private function fteJustifyProbe():String
        {
            var format:ElementFormat = new ElementFormat(new FontDescription("_sans"), 20);
            var justify:SpaceJustifier = new SpaceJustifier("en", LineJustification.ALL_INCLUDING_LAST);
            justify.maximumSpacing = 2;
            var block:TextBlock = new TextBlock(new TextElement("a beau jour", format), null, justify);
            justify.lineJustification = LineJustification.UNJUSTIFIED;
            var copy:SpaceJustifier = block.textJustifier as SpaceJustifier;
            var line:TextLine = block.createTextLine(null, 170);
            check(copy != null && copy.maximumSpacing == 2 && copy.lineJustification == LineJustification.ALL_INCLUDING_LAST,
                "Le bloc a perdu sa copie de la justification");
            check(line.unjustifiedTextWidth < 150 && Math.abs(line.textWidth - 170) < 1 &&
                line.totalHeight >= line.textHeight, "Le texte justifié n’occupe pas la largeur demandée");
            return "Ligne justifiée à 170 px et largeur naturelle conservée";
        }
