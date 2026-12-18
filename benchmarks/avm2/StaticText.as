        private function addStaticTextJobs():void
        {
            addProbe(2, "text-static-snapshot", "Texte statique de la timeline", "Glyphes, recherche et plages de sélection", staticTextSnapshotProbe);
            addProbe(2, "text-static-geometry", "Géométrie du texte statique", "Coordonnées de glyphe et détection du caractère", staticTextGeometryProbe);
        }

        private function staticTextSnapshotProbe():String
        {
            var container:MovieClip = getChildByName("authoredTextFixture") as MovieClip;
            var text:StaticText = container.getChildAt(0) as StaticText;
            var capture:TextSnapshot = container.textSnapshot;
            check(text != null && text.text == "AB\nBA" && capture.charCount == 8,
                "Texte statique ou nombre de caractères");
            check(capture.getText(0, 88) == "ABBAABBA" && capture.getText(1, 1) == "B" &&
                capture.findText(0, "ba", false) == 2 && capture.findText(0, "ba", true) == -1,
                "Extraction ou recherche du texte statique");
            capture.setSelectColor(0x33CCAA);
            capture.setSelected(1, 4, true);
            check(capture.getSelectedText() == "BBA" && capture.getSelected(1, 2) && !capture.getSelected(0, 1),
                "Plage de sélection du texte statique");
            capture.setSelected(2, 3, false);
            check(capture.getSelectedText() == "BA", "Retrait d’un caractère sélectionné");
            var newer:TextSnapshot = container.textSnapshot;
            check(newer.getSelectedText() == "" && !capture.getSelected(0, 8), "Réinitialisation de la capture");
            return "Texte, recherche sensible à la casse et sélection d’une plage vérifiés";
        }

        private function staticTextGeometryProbe():String
        {
            var container:MovieClip = getChildByName("authoredTextFixture") as MovieClip;
            var capture:TextSnapshot = container.textSnapshot;
            var info:Array = capture.getTextRunInfo(0, 4);
            check(info.length == 5 && info[0].font == "X" && info[0].height == 20 &&
                uint(info[0].color) == uint(0xFF6496C8) && info[0].indexInRun == 0 &&
                info[1].indexInRun == 1 && info[2].indexInRun == 0, "Propriétés et indices dans les runs");
            check(info[0].matrix_tx == 50 && info[1].matrix_tx == 61.5 &&
                info[0].matrix_ty == 50 && info[2].matrix_ty == 72.5 &&
                Math.abs(info[0].corner3y - 35.95) < 0.06 && Math.abs(info[0].corner0y - 54.7) < 0.06,
                "Coordonnées et limites du glyphe dans son MovieClip");
            check(capture.hitTestTextNearPos(55, 40) == 0 && capture.hitTestTextNearPos(70, 40) == 1 &&
                capture.hitTestTextNearPos(50, 65) == 2 && capture.hitTestTextNearPos(41, 49, 6) == -1,
                "Caractère sous le point ou hors du rayon");
            return "Matrice, coins et indices de caractères comparés aux métriques du SWF";
        }
