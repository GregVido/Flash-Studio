        private function addDisplayListJobs():void
        {
            addProbe(2, "display-list-point", "Recherche dans la liste d’affichage", "Ordre, géométrie, visibilité et masques", displayListPointProbe);
            addProbe(2, "display-list-range", "Retrait d’une plage", "Ordre des événements, limites et stabilité après une erreur", displayListRangeProbe);
            addProbe(2, "display-list-stage", "Enfants de la scène", "Indices, ordre, parent et retrait", displayListStageProbe);
            addProbe(2, "display-list-stop", "Arrêt des timelines", "Arrêt récursif depuis un conteneur", displayListStopProbe);
        }

        private function displayListCircle(name:String, x:int, y:int):Shape
        {
            var value:Shape = new Shape();
            value.name = name;
            value.graphics.beginFill(0x10AB80);
            value.graphics.drawCircle(0, 0, 10);
            value.graphics.endFill();
            value.x = x;
            value.y = y;
            return value;
        }

        private function displayListNames(items:Array):String
        {
            var names:Array = [];
            for each (var item:DisplayObject in items) names.push(item.name);
            return names.join(",");
        }

        private function displayListPointProbe():String
        {
            var holder:Sprite = new Sprite();
            holder.x = 20;
            holder.y = 20;
            var nested:Sprite = new Sprite();
            nested.name = "nested";
            nested.x = 10;
            nested.y = 10;
            nested.graphics.beginFill(0x704030);
            nested.graphics.drawRect(-5, -5, 10, 10);
            nested.graphics.endFill();
            holder.addChild(nested);
            nested.addChild(displayListCircle("first", 0, 0));
            var top:Shape = displayListCircle("top", 10, 10);
            holder.addChild(top);
            var center:Point = new Point(30, 30);
            addChild(holder);
            try
            {
                var hits:String = displayListNames(holder.getObjectsUnderPoint(center));
                var edge:String = displayListNames(holder.getObjectsUnderPoint(new Point(39, 39)));
                check(hits == "nested,first,top" && edge == "", hits + " / " + edge);
                top.visible = false;
                check(displayListNames(holder.getObjectsUnderPoint(center)) == "nested,first", "Objet invisible");
                top.visible = true;
                top.alpha = 0;
                nested.mouseEnabled = false;
                nested.mouseChildren = false;
                check(displayListNames(holder.getObjectsUnderPoint(center)) == "nested,first,top", "Alpha ou accès souris");
                var mask:Shape = displayListCircle("mask", 60, 60);
                holder.addChild(mask);
                top.mask = mask;
                check(displayListNames(holder.getObjectsUnderPoint(center)) == "nested,first" &&
                    holder.getObjectsUnderPoint(new Point(80, 80)).length == 0 &&
                    !holder.areInaccessibleObjectsUnderPoint(center), "Masque du script");
            }
            finally { removeChild(holder); }
            check(displayListNames(holder.getObjectsUnderPoint(center)) == "nested,first", "Conteneur détaché");
            return "Ordre arrière-avant, contours réels, masque, alpha nul et conteneur détaché";
        }

        private function displayListRangeProbe():String
        {
            var holder:Sprite = new Sprite();
            for (var index:int = 0; index < 5; index++) holder.addChild(displayListCircle("item" + index, 0, 0));
            var discarded:Array = [];
            holder.addEventListener(Event.REMOVED, function(event:Event):void { discarded.push(event.target.name); });
            var invalid:int = 0;
            try { holder.removeChildren(1, 6); }
            catch (error:RangeError) { invalid = error.errorID; }
            check(invalid == 2006 && holder.numChildren == 5 && discarded.length == 0, "Plage invalide");
            holder.removeChildren(1, 3);
            check(holder.numChildren == 2 && holder.getChildAt(0).name == "item0" &&
                holder.getChildAt(1).name == "item4" && discarded.join(",") == "item1,item2,item3", discarded.join(","));
            holder.removeChildren();
            holder.removeChildren();
            check(holder.numChildren == 0 && discarded.join(",") == "item1,item2,item3,item0,item4", discarded.join(","));
            return "Plage inclusive, erreur 2006 sans retrait, événements émis de l’arrière vers l’avant";
        }

        private function displayListStageProbe():String
        {
            var base:int = stage.numChildren;
            var first:Shape = displayListCircle("stageBack", 333, 245);
            var second:Shape = displayListCircle("stageFront", 333, 245);
            stage.addChildAt(first, base);
            stage.addChild(second);
            try
            {
                check(stage.numChildren == base + 2 && first.parent === stage && second.parent === stage &&
                    stage.getChildAt(base) === first && stage.getChildByName(second.name) === second && stage.contains(first),
                    "Ajout à la scène");
                stage.swapChildrenAt(base, base + 1);
                var hits:Array = stage.getObjectsUnderPoint(new Point(333, 245));
                check(hits[hits.length - 2] === second && hits[hits.length - 1] === first &&
                    stage.getChildIndex(first) == base + 1, "Ordre de scène");
                stage.setChildIndex(first, base);
                check(stage.removeChildAt(base) === first && first.parent == null, "Retrait de scène");
            }
            finally
            {
                if (first.parent === stage) stage.removeChild(first);
                if (second.parent === stage) stage.removeChild(second);
            }
            check(stage.numChildren == base, "Restauration de la scène");
            return "Parent, ajout, permutation, résultat géométrique et retrait sur Stage";
        }

        private function displayListStopProbe():String
        {
            play();
            nativeTimeline.play();
            check(isPlaying && nativeTimeline.isPlaying, "Les deux timelines doivent jouer");
            stopAllMovieClips();
            check(!isPlaying && !nativeTimeline.isPlaying, "Une timeline joue encore");
            return "Le clip principal et sa timeline imbriquée cessent de jouer";
        }
