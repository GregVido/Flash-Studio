        private function addStageControlJobs():void
        {
            addProbe(2, "stage-display-contract", "Propriétés de Stage", "Valeurs du conteneur racine et mutations interdites", stageDisplayContract);
            addProbe(2, "stage-display-controls", "Contrôles de Stage", "Couleur, dimensions, rectangle et verrouillage", stageDisplayControls);
        }

        private function stageDisplayContract():String
        {
            var rejected:Array = [];
            check(stage.alpha == 1 && stage.blendMode == "normal" && !stage.cacheAsBitmap &&
                stage.visible && stage.x == 0 && stage.y == 0 && stage.scaleX == 1 &&
                stage.filters.length == 0 && stage.mask == null && stage.scrollRect == null && stage.transform != null,
                "Valeurs initiales de la scène");
            var names:Array = ["alpha", "cacheAsBitmap", "rotation", "scaleX", "visible", "x", "scrollRect", "textSnapshot"];
            for each (var key:String in names)
            {
                try
                {
                    if (key == "textSnapshot") { var ignored:Object = Object(stage)[key]; }
                    else Object(stage)[key] = Object(stage)[key];
                }
                catch (error:Error) { rejected.push(error.errorID); }
            }
            check(rejected.join(",") == "2071,2071,2071,2071,2071,2071,2071,2071", rejected.join(","));
            return "Accesseurs de scène, valeurs de lecture et huit restrictions Flash 2071";
        }

        private function stageDisplayControls():String
        {
            var old:uint = stage.color;
            var children:Boolean = stage.mouseChildren;
            var oldRect:Rectangle = stage.fullScreenSourceRect;
            var denied:int = 0;
            try
            {
                stage.color = 0x2468AC;
                stage.mouseChildren = false;
                stage.fullScreenSourceRect = new Rectangle(20, 40, 640, 480);
                var region:Rectangle = stage.fullScreenSourceRect;
                try { stage.mouseLock = true; }
                catch (error:Error) { denied = error.errorID; }
                check(stage.color == 0xFF2468AC && !stage.mouseChildren && region != null &&
                    region.width > 0 && region.height > 0 && stage.displayState == "normal" &&
                    !stage.mouseLock && denied == 3707, [stage.color, stage.mouseChildren, region, denied].join(" / "));
                check(stage.fullScreenWidth > 0 && stage.fullScreenHeight > 0 && stage.contentsScaleFactor > 0 &&
                    stage.browserZoomFactor > 0 && stage.softKeyboardRect != null && !stage.isFocusInaccessible(),
                    "Mesures de l’hôte");
            }
            finally { stage.color = old; stage.mouseChildren = children; stage.fullScreenSourceRect = oldRect; }
            return "Couleur ARGB, dimensions hôte, rectangle de plein écran et verrouillage refusé en mode normal";
        }
