        private function addTextFieldJobs():void
        {
            addProbe(2, "textfield-line-indices", "Lignes et paragraphes", "Décalages UTF-16, lignes vides et indices limites", textFieldLineIndices);
            addProbe(2, "textfield-wrap", "Lignes après renvoi", "Découpage visuel, continuité et recomposition", textFieldWrap);
            addProbe(2, "textfield-hit", "Coordonnées du texte", "Aller-retour des caractères et des lignes, sélection hors focus", textFieldHit);
            addProbe(2, "textfield-metrics", "Métriques des lignes", "Position, largeur, ascendant, descendant et champ hors scène", textFieldMetrics);
            addProbe(2, "textfield-rich-runs", "Lignes de texte riche", "Propriétés de deux tailles de police et d’un saut HTML", textFieldRichRuns);
        }

        private function testTextField(value:String, width:Number = 180):TextField
        {
            var field:TextField = new TextField();
            field.multiline = true;
            field.width = width;
            field.height = 150;
            field.defaultTextFormat = new TextFormat("_typewriter", 14, 0x223344);
            field.text = value;
            return field;
        }

        private function textFieldLineIndices():String
        {
            var field:TextField = testTextField("Été\r\rabc\r");
            var signature:String = [field.numLines, field.getLineLength(0), field.getLineLength(1),
                field.getLineOffset(2), field.getLineOffset(3), field.getLineIndexOfChar(4), field.getLineIndexOfChar(9),
                field.getFirstCharInParagraph(6), field.getParagraphLength(6), field.getLineText(0).charCodeAt(3),
                field.getLineText(1).length].join(",");
            check(signature == "4,4,1,5,9,1,-1,5,4,13,1", "Limites du texte · " + signature);
            var rejected:Boolean = false;
            try { field.getLineText(4); } catch (error:RangeError) { rejected = true; }
            var missing:int = field.getFirstCharInParagraph(-1);
            var missingLength:int = field.getParagraphLength(-1);
            check(rejected && missing == -1 && missingLength == -1,
                "Valeurs hors limites · " + [rejected, missing, missingLength].join(","));
            return "Texte UTF-16 et quatre lignes · " + signature;
        }

        private function textFieldWrap():String
        {
            var source:String = "alpha bravo charlie delta echo";
            var field:TextField = testTextField("", 66);
            field.wordWrap = true;
            field.text = source;
            addChild(field);
            cleanup = function():void { removeChild(field); };
            check(field.numLines > 2 && field.getLineText(0) == "alpha ", "Premier renvoi · [" + field.getLineText(0) +
                "] · " + [field.width, field.wordWrap, field.numLines].join(","));
            var rebuilt:String = "";
            for (var index:int = 0; index < field.numLines; index++)
            {
                check(field.getLineOffset(index) == rebuilt.length, "Discontinuité entre les lignes");
                rebuilt += field.getLineText(index);
            }
            check(rebuilt == source && field.getFirstCharInParagraph(source.length - 1) == 0 &&
                field.getParagraphLength(3) == source.length, "Le renvoi visuel a changé le paragraphe");
            field.width = 650;
            field.text = source + " foxtrot";
            var line:String = field.getLineText(0);
            check(field.numLines == 1 && line == field.text,
                "Après redimensionnement et édition · " + field.numLines + " ligne(s) · [" + line + "]");
            return "Les retours visuels se recomposent après redimensionnement et édition";
        }

        private function textFieldHit():String
        {
            var field:TextField = testTextField("ABCDE\r12345");
            field.x = 23;
            field.y = 42;
            field.scaleX = 1.7;
            field.scaleY = 1.4;
            addChild(field);
            var rect:Rectangle = field.getCharBoundaries(8);
            var charIndex:int = field.getCharIndexAtPoint(rect.x + rect.width * 0.4, rect.y + rect.height / 2);
            var lineIndex:int = field.getLineIndexAtPoint(rect.x + rect.width * 0.4, rect.y + rect.height / 2);
            field.setSelection(6, 9);
            var selection:String = field.selectedText;
            removeChild(field);
            check(rect.width > 0 && rect.height > 0 && charIndex == 8 && lineIndex == 1 && selection == "123" &&
                field.getCharBoundaries(-1) == null && field.getCharIndexAtPoint(-10, -10) == -1 &&
                field.getLineIndexAtPoint(-10, -10) == -1,
                "Coordonnées ou sélection · " + rect + " · " + charIndex + "," + lineIndex + " · [" + selection + "]");
            return "Le rectangle local ramène au caractère 8, sur la ligne 1";
        }

        private function textFieldMetrics():String
        {
            var field:TextField = testTextField("LL\rLLLLLL");
            var first:TextLineMetrics = field.getLineMetrics(0);
            var second:TextLineMetrics = field.getLineMetrics(1);
            check(first.width > 0 && Math.abs(second.width - first.width * 3) < 3 && first.x >= 2 &&
                first.ascent > 0 && first.descent > 0 && Math.abs(first.ascent + first.descent - first.height) < 1 &&
                second.height == first.height && first.leading == second.leading,
                "Métriques incohérentes · " + [first.x, first.width, second.width, first.ascent, first.descent, first.height].join(","));
            var copy:TextLineMetrics = new TextLineMetrics(1, 2, 3, 4, 5, 6);
            copy.leading = 7;
            check(copy.x == 1 && copy.width == 2 && copy.height == 3 && copy.ascent == 4 && copy.descent == 5 && copy.leading == 7,
                "Le constructeur ou les champs modifiables de TextLineMetrics sont incorrects");
            return "Largeur proportionnelle et métriques disponibles sans ajouter le champ à la scène";
        }

        private function textFieldRichRuns():String
        {
            var field:TextField = testTextField("");
            field.htmlText = "<font size='12'>A</font><font size='24'>B</font><br>CD";
            var a:Rectangle = field.getCharBoundaries(0);
            var b:Rectangle = field.getCharBoundaries(1);
            var last:Rectangle = field.getCharBoundaries(4);
            check(field.numLines == 2 && field.getLineText(0).substr(0, 2) == "AB" &&
                field.getLineText(1).substr(0, 2) == "CD" && b.x > a.x && b.width > a.width && b.height == a.height &&
                a.height > last.height && last.y > a.y &&
                field.getLineMetrics(0).height > field.getLineMetrics(1).height,
                "Les deux tailles ou les sauts HTML ont été perdus · " + field.text + " · " + a + " · " + b + " · " + last);
            return "Deux polices mesurées sur la même ligne, suivies d’un saut HTML";
        }
