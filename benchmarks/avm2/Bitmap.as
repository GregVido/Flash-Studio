        private function addBitmapJobs():void
        {
            addGradientFilterJobs();
            addProbe(2, "bitmap-bounds-histogram", "Histogramme et limites de couleur", "Canaux RGBA, masque et rectangle englobant", bitmapStatisticsProbe);
            addProbe(2, "bitmap-threshold-palette", "Seuil et palette de couleurs", "Comparaison masquée, copie et remappage des canaux", bitmapThresholdProbe);
            addProbe(2, "bitmap-merge-scroll", "Fusion des canaux et défilement", "Multiplicateurs, décalage et conservation des bords", bitmapMergeScrollProbe);
            addProbe(2, "bitmap-compare-bytearray", "Comparaison et copie de pixels", "Différences ARGB, dimensions et position dans un ByteArray", bitmapCompareProbe);
            addProbe(2, "bitmap-flood-hit", "Remplissage et collision de pixels", "Régions connexes et tests de point, rectangle et bitmap", bitmapFloodHitProbe);
            addProbe(2, "bitmap-convolution", "Filtre de convolution", "Sens du noyau, biais, diviseur et copie indépendante", convolutionProbe);
            addProbe(2, "bitmap-convolution-edge", "Bords du filtre", "Couleur de substitution et conservation de l’alpha", convolutionEdgeProbe);
        }

        private function bitmapStatisticsProbe():String
        {
            var image:BitmapData = new BitmapData(4, 3, true, 0xFF000000);
            image.setPixel32(1, 0, 0xFF102030);
            image.setPixel32(3, 2, 0xFF102240);
            image.setPixel32(2, 1, 0xFF113350);
            var counts:Vector.<Vector.<Number>> = image.histogram(new Rectangle(1, 0, 3, 3));
            var bounds:Rectangle = image.getColorBoundsRect(0xFFFF0000, 0xFF100000);
            var other:Rectangle = image.getColorBoundsRect(0xFFFF0000, 0xFF100000, false);
            check(counts.length == 4 && counts[0].length == 256 && counts[0][16] == 2 && counts[1][32] == 1 &&
                counts[2][80] == 1 && counts[3][255] == 9 && bounds.equals(new Rectangle(1, 0, 3, 3)) &&
                other.equals(image.rect), "Les canaux ou les limites des couleurs diffèrent · " +
                [counts.length, counts[0].length, counts[0][16], counts[1][32], counts[2][80], counts[3][255]].join(",") +
                " · " + bounds + " · " + other);
            var zeroAlpha:Rectangle = image.getColorBoundsRect(0x00FF0000, 0x00100000);
            var outsideMask:Rectangle = image.getColorBoundsRect(0x00FF0000, 0xFF100000);
            image.setPixel32(2, 0, 0x80FF0000);
            var translucent:Rectangle = image.getColorBoundsRect(0xFFFF0000, 0x80FF0000);
            check(zeroAlpha.equals(image.rect) && outsideMask.isEmpty() && translucent.equals(new Rectangle(2, 0, 1, 1)),
                "Les couleurs du masque ne sont pas prémultipliées · " + zeroAlpha + " · " + outsideMask + " · " + translucent);
            var opaque:BitmapData = new BitmapData(3, 1, false, 0);
            opaque.setPixel(1, 0, 0x100000);
            var opaqueBounds:Rectangle = opaque.getColorBoundsRect(0x00FF0000, 0x00100000);
            var opaqueWithAlpha:Rectangle = opaque.getColorBoundsRect(0xFFFF0000, 0xFF100000);
            check(opaqueBounds.equals(new Rectangle(1, 0, 1, 1)) && opaqueWithAlpha.equals(opaqueBounds),
                "Masque sur un bitmap opaque · " + opaqueBounds + " · " + opaqueWithAlpha + " · " + opaque.getPixel32(1, 0).toString(16));
            opaque.dispose();
            image.dispose();
            return "Histogramme sur neuf pixels · masques et couleurs prémultipliées";
        }

        private function bitmapThresholdProbe():String
        {
            var source:BitmapData = new BitmapData(3, 1, false, 0);
            source.setPixel(0, 0, 0x002010);
            source.setPixel(1, 0, 0x203040);
            source.setPixel(2, 0, 0x906070);
            var target:BitmapData = new BitmapData(4, 1, false, 0xA0A0A0);
            var count:uint = target.threshold(source, source.rect, new Point(1, 0), ">=",
                0x00200000, 0xFF112233, 0x00FF0000, true);
            check(count == 2 && target.getPixel(0, 0) == 0xA0A0A0 && target.getPixel(1, 0) == 0x002010 &&
                target.getPixel(2, 0) == 0x112233 && target.getPixel(3, 0) == 0x112233,
                "Le résultat du seuil ou le nombre de correspondances est incorrect");
            var red:Array = new Array(256);
            red[0x20] = 0x00100005;
            red[0x90] = 0x00100003;
            target.paletteMap(source, new Rectangle(1, 0, 2, 1), new Point(0, 0), red);
            check(target.getPixel(0, 0) == 0x103045 && target.getPixel(1, 0) == 0x106073,
                "La palette n’additionne pas les contributions de chaque canal");
            source.dispose();
            target.dispose();
            return "Deux pixels remplacés et contributions de palette additionnées";
        }

        private function bitmapMergeScrollProbe():String
        {
            var source:BitmapData = new BitmapData(2, 1, false, 0x804020);
            var target:BitmapData = new BitmapData(3, 1, false, 0x204080);
            target.merge(source, source.rect, new Point(1, 0), 128, 256, 64, 0);
            check(target.getPixel(1, 0) == 0x504068 && target.getPixel(0, 0) == 0x204080,
                "Les multiplicateurs de fusion ou la limite du rectangle ne sont pas respectés");
            target.setPixel(2, 0, 0x112233);
            target.scroll(1, 0);
            check(target.getPixel(2, 0) == 0x504068 && target.getPixel(1, 0) == 0x204080 &&
                target.getPixel(0, 0) == 0x204080, "Le défilement a réécrit le bord ou mal déplacé les pixels");
            source.dispose();
            target.dispose();
            return "Fusion RGB (80,64,104) et défilement à droite";
        }

        private function bitmapCompareProbe():String
        {
            var source:BitmapData = new BitmapData(2, 1, true, 0xFF113355);
            var other:BitmapData = source.clone();
            check(source.compare(other) == 0, "Deux bitmaps identiques ont été déclarés différents");
            other.setPixel(0, 0, 0x102030);
            var difference:BitmapData = source.compare(other) as BitmapData;
            var small:BitmapData = new BitmapData(1, 1);
            check(difference != null && difference.getPixel32(0, 0) == 0xFF011325 &&
                difference.getPixel32(1, 0) == 0 && source.compare(small) == -3, "L’image différentielle ou le contrôle des dimensions est incorrect");
            var bytes:ByteArray = new ByteArray();
            bytes.writeByte(0x77);
            bytes.endian = Endian.LITTLE_ENDIAN;
            source.copyPixelsToByteArray(new Rectangle(0, 0, 1, 1), bytes);
            check(bytes.position == 5 && bytes.length == 5, "L’écriture du pixel ne part pas du curseur courant");
            bytes.position = 0;
            var start:int = bytes.readUnsignedByte();
            var color:uint = bytes.readUnsignedInt();
            check(start == 0x77 && color == 0xFF113355, "Les octets du pixel diffèrent · 0x" + color.toString(16));
            source.dispose();
            other.dispose();
            difference.dispose();
            small.dispose();
            return "Différence 0xFF011325 et copie à l’octet 1";
        }

        private function bitmapFloodHitProbe():String
        {
            var image:BitmapData = new BitmapData(4, 4, true, 0);
            image.fillRect(new Rectangle(2, 0, 1, 4), 0xFF000000);
            image.floodFill(0, 0, 0x80FFFFFF);
            check(image.getPixel32(1, 3) == 0x80FFFFFF && image.getPixel32(2, 3) == 0xFF000000 &&
                image.getPixel32(3, 3) == 0, "Le remplissage a franchi la frontière de la région");
            var origin:Point = new Point(10, 20);
            var dot:BitmapData = new BitmapData(1, 1, true, 0xC0FFFFFF);
            check(image.hitTest(origin, 128, new Point(11, 23)) && !image.hitTest(origin, 129, new Point(11, 23)) &&
                image.hitTest(origin, 200, new Rectangle(11, 22, 2, 1)) && !image.hitTest(origin, 1, new Rectangle(13, 20, 1, 4)) &&
                image.hitTest(origin, 128, dot, new Point(10, 20), 192) &&
                !image.hitTest(origin, 128, dot, new Point(10, 20), 193),
                "La collision ne tient pas compte des coordonnées ou du seuil alpha");
            image.dispose();
            dot.dispose();
            return "Région fermée, positions décalées et seuils alpha 128/192 vérifiés";
        }

        private function convolutionProbe():String
        {
            var source:BitmapData = new BitmapData(3, 1, false, 0x204060);
            source.setPixel(1, 0, 0x6080A0);
            source.setPixel(2, 0, 0xA0C0E0);
            var target:BitmapData = new BitmapData(3, 1, false, 0);
            var weights:Array = [1, 0, 0];
            var filter:ConvolutionFilter = new ConvolutionFilter(3, 1, weights, 2, 1);
            var copy:ConvolutionFilter = filter.clone() as ConvolutionFilter;
            filter.matrix = [0, 0, 1];
            weights[0] = 0;
            target.applyFilter(source, source.rect, new Point(), copy);
            check(copy is BitmapFilter && copy.matrix[0] == 1 && copy.matrixX == 3 && copy.matrixY == 1 &&
                target.getPixel(0, 0) == 0x112131 && target.getPixel(1, 0) == 0x112131 &&
                target.getPixel(2, 0) == 0x314151,
                "Le filtre a changé le sens de parcours ou les coefficients · " +
                target.getPixel(0, 0).toString(16) + "," + target.getPixel(1, 0).toString(16) + "," +
                target.getPixel(2, 0).toString(16));
            source.dispose();
            target.dispose();
            return "Noyau asymétrique · pixels 112131, 112131 et 314151";
        }

        private function convolutionEdgeProbe():String
        {
            var source:BitmapData = new BitmapData(2, 1, true, 0xFFFFFFFF);
            source.setPixel32(1, 0, 0x80FFFFFF);
            var result:BitmapData = new BitmapData(2, 1, true, 0);
            var filter:ConvolutionFilter = new ConvolutionFilter(3, 1, [1, 0, 0], 1, 0, true, false, 0x112233, 1);
            result.applyFilter(source, source.rect, new Point(), filter);
            var left:uint = result.getPixel32(0, 0);
            var right:uint = result.getPixel32(1, 0);
            check(left == 0xFF112233 && right == 0x80FFFFFF,
                "Bord de substitution ou conservation de l’alpha incorrects · " + left.toString(16) + "," + right.toString(16));
            filter.preserveAlpha = false;
            result.applyFilter(source, source.rect, new Point(), filter);
            check(result.getPixel32(1, 0) == 0xFFFFFFFF, "L’alpha n’a pas traversé le noyau");
            source.dispose();
            result.dispose();
            return "Couleur de bord 112233, conservation puis convolution de l’alpha";
        }
