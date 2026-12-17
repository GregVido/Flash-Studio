        private function addRichTextEditingJobs():void
        {
            addProbe(2, "text-range-formats", "Formats par plage", "Styles mixtes, copies et indices UTF-16", richTextFormatRanges);
            addProbe(2, "text-range-mutations", "Édition des plages de texte", "Ajout, remplacement, sélection et héritage", richTextReplaceRanges);
            addProbe(2, "text-range-xml", "Échange de texte riche", "Lecture des caractères et des styles et réinsertion XML", richTextXMLRanges);
            addProbe(2, "text-field-scrolling", "Défilement et saisie", "Indices visibles, limites et police embarquée", richTextScrolling);
        }

        private function textRunSignature(field:TextField):String
        {
            var result:Array = [];
            for each (var run:TextRun in field.getTextRuns())
                result.push([run.beginIndex, run.endIndex, run.textFormat.color, run.textFormat.bold, run.textFormat.size].join(":"));
            return result.join(",");
        }

        private function richTextFormatRanges():String
        {
            var field:TextField = new TextField();
            field.defaultTextFormat = new TextFormat("_sans", 14, 0x112233);
            field.text = "abcde";
            var modified:TextFormat = new TextFormat(null, 19, 0x443322, true);
            modified.letterSpacing = 2;
            modified.kerning = true;
            modified.tabStops = [32, 96];
            field.setTextFormat(modified, 1, 3);
            var mixed:TextFormat = field.getTextFormat();
            var single:TextFormat = field.getTextFormat(1);
            var before:TextFormat = field.getTextFormat(0);
            var defaults:TextFormat = field.defaultTextFormat;
            defaults.color = 1;
            check(single.size == 19 && single.bold && single.kerning && single.letterSpacing == 2 &&
                mixed.color == null && mixed.size == null && mixed.font == "_sans" && before.color == 0x112233 &&
                field.defaultTextFormat.color == 0x112233 && single.tabStops.join(",") == "32,96",
                "Valeurs communes, styles locaux ou copie du format par défaut");
            var errorNumber:int = 0;
            try { field.getTextFormat(4, 9); }
            catch (error:RangeError) { errorNumber = error.errorID; }
            var signature:String = textRunSignature(field);
            check(errorNumber == 2006 && signature == "0:1:1122867:false:14,1:3:4469538:true:19,3:5:1122867:false:14", signature);
            return "Formats mixtes, limites et styles relus sur trois plages";
        }

        private function richTextReplaceRanges():String
        {
            var field:TextField = new TextField();
            field.defaultTextFormat = new TextFormat("_sans", 14, 0x112233);
            field.text = "abcde";
            field.setTextFormat(new TextFormat(null, 19, 0x443322, true), 1, 3);
            field.defaultTextFormat = new TextFormat("_serif", 18, 0x556677);
            field.appendText("F");
            field.setSelection(4, 5);
            field.replaceText(1, 2, "XY");
            check(field.text == "aXYcdeF" && field.selectionBeginIndex == 4 && field.selectionEndIndex == 5,
                "Position après remplacement");
            field.replaceText(30, 40, "Q");
            field.setSelection(1, 2);
            field.replaceSelectedText("WXYZ");
            var signature:String = textRunSignature(field);
            check(field.text == "aWXYZYcdeFQ" && signature == "0:1:1122867:false:14,1:7:4469538:true:19,7:11:1122867:false:14" &&
                field.selectionBeginIndex == 1 && field.selectionEndIndex == 2, field.text + " · " + signature);
            return "Les insertions héritent de la plage et les indices de sélection sont conservés";
        }

        private function richTextXMLRanges():String
        {
            var field:TextField = new TextField();
            field.defaultTextFormat = new TextFormat("_sans", 14, 0x556677);
            field.multiline = true;
            field.htmlText = "<b>A</b><br><i>B</i>";
            check(field.text == "A\rB" && field.getRawText() == "A\nB" && field.getTextFormat(0).bold &&
                field.getTextFormat(2).italic && field.getTextRuns(1, 3).length == 2, "Texte HTML relu");
            var copy:TextField = new TextField();
            copy.multiline = true;
            copy.text = "12345";
            var xml:String = field.getXMLText(0, 3);
            check(xml.indexOf("<flashrichtext") == 0 && xml.indexOf('version="1"') > 0, "Format rich text");
            copy.insertXMLText(1, 3, xml);
            check(copy.text == "1A\rB45" && copy.getTextFormat(1).bold && copy.getTextFormat(3).italic &&
                copy.getTextFormat(1).color == 0x556677, copy.text + " · " + textRunSignature(copy));
            return "HTML vers texte brut, formats par plage et export-réinsertion du XML";
        }

        private function richTextScrolling():String
        {
            var field:TextField = new TextField();
            field.multiline = true;
            field.width = 42;
            field.height = 25;
            field.text = "ABCDEFGHIJKLMNOPQRSTUVWXYZ\rQ\rR\rS";
            addChild(field);
            try
            {
                var vertical:int = field.maxScrollV;
                var horizontal:int = field.maxScrollH;
                field.scrollV = 999;
                field.scrollH = 999;
                check(vertical > 1 && field.scrollV == vertical && field.bottomScrollV == 4 &&
                    horizontal > 0 && field.scrollH == horizontal, [vertical, horizontal, field.bottomScrollV].join(","));
                field.scrollV = -12;
                field.scrollH = -12;
                field.restrict = "A-Z^Q";
                field.appendText("az");
                check(field.scrollV == 1 && field.scrollH == 12 && field.restrict == "A-Z^Q" &&
                    field.text.substr(-2) == "az" && !TextField.isFontCompatible("StudioLabMissingFont", FontStyle.REGULAR),
                    "Limites de défilement, restriction de saisie ou recherche de police");
            }
            finally { removeChild(field); }
            return "Défilement borné, restriction réservée à la saisie et recherche de police";
        }
