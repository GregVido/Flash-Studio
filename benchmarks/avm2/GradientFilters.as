        private function addGradientFilterJobs():void
        {
            addProbe(2, "gradient-filter-values", "Propriétés des filtres", "Dégradés indépendants, limites et copie", gradientFilterValues);
            addProbe(2, "gradient-filter-glow", "Lueur dégradée", "Décalage, couleurs et composition sur un DisplayObject", gradientFilterGlow);
            addProbe(2, "gradient-filter-bevel", "Biseau dégradé", "Comparaison des deux bords et du centre en mode évidé", gradientFilterBevel);
            addProbe(2, "gradient-filter-bitmap", "Filtres sur bitmap", "Marges, pixels voisins du rectangle source et placement", gradientFilterBitmap);
            addProbe(2, "gradient-filter-soft", "Profil de la lueur", "Progression de l’alpha et symétrie du flou sur deux passes", gradientFilterSoft);
            addProbe(2, "gradient-filter-authored", "Filtres de timeline", "Lueur et biseau enregistrés dans une balise PlaceObject3", gradientFilterAuthored);
        }

        private function gradientFilterValues():String
        {
            var colors:Array = [0x1144CC, 0xDE8833];
            var filter:GradientGlowFilter = new GradientGlowFilter(5, 725, colors, [0.25, 1], [0, 255], 3, 5, 2, 2, BitmapFilterType.OUTER);
            colors[0] = 0;
            var readColors:Array = filter.colors;
            readColors[0] = 0;
            var duplicate:GradientGlowFilter = filter.clone() as GradientGlowFilter;
            duplicate.colors = [0x902040, 0x12B844];
            duplicate.quality = 23;
            duplicate.blurX = -2;
            duplicate.blurY = 400;
            var outline:GradientBevelFilter = new GradientBevelFilter();
            var outlineCopy:GradientBevelFilter = outline.clone() as GradientBevelFilter;
            check(filter is BitmapFilter && outline is BitmapFilter && outlineCopy != null && duplicate !== filter &&
                filter.colors[0] == 0x1144CC && duplicate.colors[0] == 0x902040 && filter.ratios.join(",") == "0,255" &&
                Math.abs(filter.alphas[0] - 0.25) < 0.005 && filter.type == BitmapFilterType.OUTER &&
                duplicate.quality == 15 && duplicate.blurX == 0 && duplicate.blurY == 255,
                "Propriétés · " + [filter.colors[0], duplicate.colors[0], filter.alphas[0], duplicate.quality, duplicate.blurX, duplicate.blurY].join(","));
            return "Copies indépendantes, alpha et bornes des propriétés vérifiés";
        }

        private function filterSwatches(bitmap:BitmapData, y:int, positions:Array):String
        {
            var swatches:Array = [];
            for each (var x:int in positions) swatches.push(bitmap.getPixel32(x, y).toString(16));
            return swatches.join(",");
        }

        private function gradientFilterGlow():String
        {
            var shape:Shape = new Shape();
            shape.graphics.beginFill(0x5C6775);
            shape.graphics.drawRect(10, 4, 18, 12);
            shape.graphics.endFill();
            var glow:GradientGlowFilter = new GradientGlowFilter(5, 0, [0x1200EE, 0xFA6500],
                [0, 1], [0, 255], 0, 0, 1, 1, BitmapFilterType.OUTER, false);
            shape.filters = [glow];
            glow.distance = 1;
            var copy:GradientGlowFilter = shape.filters[0] as GradientGlowFilter;
            var pixels:BitmapData = new BitmapData(40, 20, true, 0);
            pixels.draw(shape);
            var swatches:String = filterSwatches(pixels, 10, [8, 10, 14, 17, 26, 28, 29, 30, 32, 33, 35]);
            check(copy != null && copy.distance == 5 && pixels.getPixel32(17, 10) == 0xFF5C6775 &&
                pixels.getPixel32(30, 10) == 0xFFFA6500 && pixels.getPixel32(35, 10) == 0, swatches);
            pixels.dispose();
            return swatches;
        }

        private function gradientFilterBevel():String
        {
            var shape:Shape = new Shape();
            shape.graphics.beginFill(0x5C6775);
            shape.graphics.drawRect(8, 4, 20, 12);
            shape.graphics.endFill();
            var filter:GradientBevelFilter = new GradientBevelFilter(4, 0, [0x18C960, 0, 0xDE314C],
                [1, 0, 1], [0, 128, 255], 0, 0, 2, 1, BitmapFilterType.INNER, true);
            shape.filters = [filter];
            var pixels:BitmapData = new BitmapData(40, 20, true, 0);
            pixels.draw(shape);
            var swatches:String = filterSwatches(pixels, 10, [6, 8, 9, 10, 11, 12, 16, 23, 24, 26, 27, 28, 30]);
            var first:uint = pixels.getPixel32(9, 10);
            var second:uint = pixels.getPixel32(26, 10);
            check(first == 0xFFDE314C && second == 0xFF18C960 && pixels.getPixel32(16, 10) == 0 && pixels.getPixel32(6, 10) == 0, swatches);
            pixels.dispose();
            return swatches;
        }

        private function gradientFilterBitmap():String
        {
            var source:BitmapData = new BitmapData(26, 18, true, 0);
            source.fillRect(new Rectangle(7, 5, 11, 8), 0xFF415860);
            source.fillRect(new Rectangle(20, 5, 4, 8), 0xFFFF00FF);
            var sourceRect:Rectangle = new Rectangle(7, 5, 11, 8);
            var glow:GradientGlowFilter = new GradientGlowFilter(5, 0, [0, 0x39B0F0], [0, 1], [0, 255],
                0, 0, 1, 1, BitmapFilterType.OUTER, false);
            var bounds:Rectangle = source.generateFilterRect(sourceRect, glow);
            var result:BitmapData = new BitmapData(36, 22, true, 0);
            result.applyFilter(source, sourceRect, new Point(10, 6), glow);
            var swatches:String = filterSwatches(result, 9, [8, 9, 10, 12, 18, 20, 21, 22, 24, 25, 26, 29, 34]);
            check(bounds.x == 7 && bounds.y == 4 && bounds.width == 17 && bounds.height == 10 &&
                result.getPixel32(12, 9) == 0xFF415860 && result.getPixel32(22, 9) == 0xFF39B0F0 &&
                result.getPixel32(24, 9) == 0xFFFF00FF && result.getPixel32(27, 9) == 0,
                [bounds.x, bounds.y, bounds.width, bounds.height].join(",") + " / " + swatches);
            result.dispose();
            source.dispose();
            return swatches;
        }

        private function gradientFilterSoft():String
        {
            var shape:Shape = new Shape();
            shape.graphics.beginFill(0x5C6775);
            shape.graphics.drawRect(12, 7, 18, 14);
            shape.graphics.endFill();
            shape.filters = [new GradientGlowFilter(0, 0, [0x246AC6, 0x246AC6], [0, 1], [0, 255],
                8, 6, 1, 2, BitmapFilterType.OUTER, false)];
            var pixels:BitmapData = new BitmapData(44, 30, true, 0);
            pixels.draw(shape);
            var swatches:String = filterSwatches(pixels, 14, [4, 7, 9, 10, 11, 12, 29, 30, 31, 32, 34, 37]);
            var far:uint = pixels.getPixel32(7, 14) >>> 24;
            var middle:uint = pixels.getPixel32(9, 14) >>> 24;
            var edge:uint = pixels.getPixel32(11, 14) >>> 24;
            var mirror:uint = pixels.getPixel32(30, 14) >>> 24;
            check(Math.abs(int(far) - 24) <= 6 && Math.abs(int(middle) - 60) <= 8 && Math.abs(int(edge) - 112) <= 6 &&
                Math.abs(int(edge) - int(mirror)) <= 2 && pixels.getPixel32(20, 14) == 0xFF5C6775, swatches);
            pixels.dispose();
            return swatches;
        }

        private function gradientFilterAuthored():String
        {
            var clip:MovieClip = getChildByName("nativeTimeline") as MovieClip;
            var pixels:BitmapData = new BitmapData(100, 170, true, 0);
            try
            {
                clip.visible = true;
                clip.gotoAndStop(120);
                pixels.draw(clip);
            }
            finally
            {
                clip.visible = false;
                clip.gotoAndPlay(1);
            }
            var swatches:String = filterSwatches(pixels, 155, [44, 53, 54, 56, 59, 70, 71, 74, 78, 79, 80]);
            check(pixels.getPixel32(56, 155) == 0xFF39B0F0 && pixels.getPixel32(59, 155) == 0 &&
                pixels.getPixel32(71, 155) == 0xFFDE314C && pixels.getPixel32(74, 155) == 0 &&
                pixels.getPixel32(78, 155) == 0xFF18C960, swatches);
            pixels.dispose();
            return swatches;
        }
