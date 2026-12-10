        private var perlinPageVisible:Boolean = false;
        private var perlinTextures:Array = [];

        private function addPerlinJobs():void
        {
            addProbe(2, "perlin-fractal", "Perlin · fractal en gris", "Une octave, comparaison du bitmap entier", perlinJob(0));
            addProbe(2, "perlin-turbulence", "Perlin · turbulence RVB", "Quatre octaves avec décalages et graine fixe", perlinJob(1));
            addProbe(2, "perlin-stitch", "Perlin · texture raccordable", "Deux canaux, fréquences ajustées et décalage fractionnaire", perlinJob(2));
            addProbe(2, "perlin-alpha", "Perlin · canal alpha", "Graine négative et transparence sur toute la texture", perlinJob(3));
            addProbe(2, "perlin-axis", "Perlin · fréquence nulle", "Une fréquence nulle conserve les pixels de chaque ligne", perlinJob(4));
            addProbe(2, "perlin-zero", "Perlin · zéro octave", "Couleur de base constante sans octave", perlinJob(5));
            addProbe(2, "perlin-rgba", "Perlin · couleur et alpha", "Bruit gris et transparence mesurés après composition", perlinJob(6));
        }

        private function perlinTexture(index:int, regenerate:Boolean = false):BitmapData
        {
            var data:BitmapData = perlinTextures[index] as BitmapData;
            if (data && !regenerate) return data;
            data = new BitmapData(160, 82, index == 3 || index == 6, 0);
            switch (index)
            {
                case 0:
                    data.perlinNoise(32, 32, 1, 200, false, true, 7, true);
                    break;
                case 1:
                    data.perlinNoise(31.25, 24, 4, 72, false, false, 7, false, [new Point(-6, 4), new Point(2, 0)]);
                    break;
                case 2:
                    data.perlinNoise(29.5, 23.75, 4, 61, true, true, 5, false, [new Point(3.125, -2.5), new Point(-1, 0)]);
                    break;
                case 3:
                    data.perlinNoise(22, 18.5, 3, -439, false, true, 8, false);
                    break;
                case 4:
                    data.perlinNoise(0, 17.25, 3, 0, false, false, 2, false);
                    break;
                case 5:
                    data.perlinNoise(28, 19, 0, 12, false, true, 7, true);
                    break;
                case 6:
                    data.perlinNoise(25, 22.5, 3, 15, false, true, 8, true);
                    break;
            }
            perlinTextures[index] = data;
            return data;
        }

        private function perlinJob(index:int):Function
        {
            return function():String { return checkPerlin(index); };
        }

        private function checkPerlin(index:int):String
        {
            var start:int = getTimer();
            var data:BitmapData = perlinTexture(index, true);
            var duration:int = getTimer() - start;
            var composed:BitmapData;
            if (index == 6)
            {
                composed = new BitmapData(data.width, data.height, false, 0xFF000000);
                composed.draw(data);
            }
            var pixels:Vector.<uint> = composed ? composed.getVector(data.rect) : data.getVector(data.rect);
            if (composed) composed.dispose();
            var hash:uint = 2166136261;
            for each (var pixel:uint in pixels)
                hash = uint((hash << 5) - hash + pixel);
            var middle:uint = pixels[41 * 160 + 71];
            var first:uint = pixels[0];
            var last:uint = pixels[pixels.length - 1];
            var detail:String = "Empreinte " + hash.toString(16) + " · pixels " + first.toString(16) + "/" +
                middle.toString(16) + "/" + last.toString(16);
            // Full-frame ARGB hashes captured with Flash Player 32.
            var expected:Array = [0xA0048ED0, 0x09BA29A6, 0xEEA59815, 0xCB4615C5, 0x190C15C5, 0xA33A61C5, 0x5735F92E];
            activeJob.metrics = {pixels:pixels.length, checksum:hash, generationMs:duration};
            check(hash === uint(expected[index]), detail + " · attendu " + uint(expected[index]).toString(16));
            return detail;
        }

        private function togglePerlinPage():void
        {
            perlinPageVisible = !perlinPageVisible;
            drawPage();
        }

        private function drawPerlinGallery():void
        {
            var names:Array = ["Fractal en niveaux de gris", "Turbulence RVB", "Texture raccordable", "Canal alpha",
                "Fréquence horizontale nulle", "Zéro octave", "Gris avec transparence"];
            for (var index:int = 0; index < names.length; index++)
            {
                var x:int = 240 + (index % 3) * 285;
                var y:int = 165 + int(index / 3) * 152;
                box(content, x, y, 269, 140, PANEL, 12, BORDER);
                box(content, x + 12, y + 11, 245, 100, 0x438791, 0);
                var preview:Bitmap = new Bitmap(perlinTexture(index));
                preview.x = x + 12;
                preview.y = y + 11;
                preview.width = 245;
                preview.height = 100;
                content.addChild(preview);
                label(content, String(names[index]), x + 12, y + 118, 245, 13, PAPER);
            }
        }
