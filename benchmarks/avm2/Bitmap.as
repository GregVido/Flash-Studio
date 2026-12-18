        private function addBitmapJobs():void
        {
            addGradientFilterJobs();
            addProbe(2, "bitmap-bounds-histogram", "Histogramme et limites de couleur", "Canaux RGBA, masque et rectangle englobant", bitmapStatisticsProbe);
            addProbe(2, "bitmap-threshold-palette", "Seuil et palette de couleurs", "Comparaison masquée, copie et remappage des canaux", bitmapThresholdProbe);
            addProbe(2, "bitmap-merge-scroll", "Fusion des canaux et défilement", "Multiplicateurs, décalage et conservation des bords", bitmapMergeScrollProbe);
            addProbe(2, "bitmap-compare-bytearray", "Comparaison et copie de pixels", "Différences ARGB, dimensions et position dans un ByteArray", bitmapCompareProbe);
            addProbe(2, "bitmap-flood-hit", "Remplissage et collision de pixels", "Régions connexes et tests de point, rectangle et bitmap", bitmapFloodHitProbe);
            addProbe(2, "bitmap-dissolve-sequence", "Fondu de pixels", "Graines et positions du fondu progressif", bitmapDissolveSequenceProbe);
            addProbe(2, "bitmap-dissolve-clipping", "Fondu entre deux bitmaps", "Découpage, nombre de pixels et erreurs Flash", bitmapDissolveClippingProbe);
            addProbe(2, "bitmap-jpeg-options", "Options JPEG", "Qualité, limites et écriture à la position du ByteArray", bitmapJpegOptionsProbe);
            addProbe(2, "bitmap-png-options", "Options PNG", "Flux rapide, rectangle, transparence et décodage", bitmapPngOptionsProbe, true);
            addProbe(2, "bitmap-convolution", "Filtre de convolution", "Sens du noyau, biais, diviseur et copie indépendante", convolutionProbe);
            addProbe(2, "bitmap-convolution-edge", "Bords du filtre", "Couleur de substitution et conservation de l’alpha", convolutionEdgeProbe);
        }

        private function bitmapJpegOptionsProbe():String
        {
            var jpeg:JPEGEncoderOptions = new JPEGEncoderOptions();
            var picture:BitmapData = new BitmapData(9, 7, false, 0xFF226688);
            var output:ByteArray = new ByteArray();
            output.writeUnsignedInt(0x13572468);
            output.position = 2;
            check(jpeg.quality == 80, "Qualité JPEG initiale");
            jpeg.quality = 130;
            var rejected:int = 0;
            try { picture.encode(picture.rect, jpeg, output); } catch (error:Error) { rejected = error.errorID; }
            check(jpeg.quality == 130 && rejected == 2006 && output.position == 2, "Qualité JPEG hors limites");
            jpeg.quality = 35;
            var encoded:ByteArray = picture.encode(new Rectangle(1, 2, 6, 3), jpeg, output);
            check(encoded === output && encoded.position == encoded.length, "Position après encodage");
            encoded.position = 0;
            check(encoded.readUnsignedInt() == uint(0x1357FFD8), "Le JPEG n’est pas écrit à la position demandée");
            picture.dispose();
            return "Qualité 80 par défaut, erreur 2006 et marqueur JPEG au bon décalage";
        }

        private function bitmapPngOptionsProbe():void
        {
            var png:PNGEncoderOptions = new PNGEncoderOptions();
            var picture:BitmapData = new BitmapData(132, 131, true, 0x80FF0000);
            var loader:Loader = new Loader();
            cleanup = function():void { loader.unload(); picture.dispose(); };
            check(!png.fastCompression, "Valeur initiale de fastCompression");
            png.fastCompression = true;
            picture.setPixel32(5, 5, 0xFF00FF00);
            var bytes:ByteArray = picture.encode(new Rectangle(1, 1, 128, 129), png);
            check(png.fastCompression && bytes.position == bytes.length, "Option de rapidité et position du ByteArray");
            bytes.position = 0;
            check(bytes.readUnsignedInt() == uint(0x89504E47), "Signature du PNG rapide");
            bytes.position = 0;
            loader.contentLoaderInfo.addEventListener(Event.COMPLETE, function(event:Event):void
            {
                var decoded:BitmapData = Bitmap(loader.content).bitmapData;
                var ok:Boolean = decoded.width == 128 && decoded.height == 129 &&
                    decoded.getPixel32(4, 4) == uint(0xFF00FF00) && pngRedPixel(decoded.getPixel32(0, 0)) &&
                    pngRedPixel(decoded.getPixel32(127, 128));
                finish(ok ? "pass" : "fail",
                    ok ? "PNG 128 × 129 relu avec ses deux couleurs et son alpha" : "Pixels du PNG rapide différents");
            });
            loader.contentLoaderInfo.addEventListener(IOErrorEvent.IO_ERROR, function(event:IOErrorEvent):void
            {
                finish("fail", event.text);
            });
            loader.loadBytes(bytes);
        }

        private function pngRedPixel(argb:uint):Boolean
        {
            return (argb >>> 24) == 128 && ((argb >>> 16) & 255) >= 253 && (argb & 0xffff) == 0;
        }

        private function bitmapDissolveSequenceProbe():String
        {
            var image:BitmapData = new BitmapData(5, 3, false, 0);
            var seed:int = image.pixelDissolve(image, image.rect, new Point(), 0, 1, 0xFF000001);
            check(seed == 10 && image.getPixel(0, 0) == 1 && image.getPixel(4, 2) == 1 &&
                image.histogram()[2][1] == 2, "Premiers pixels du fondu et graine suivante");
            seed = image.pixelDissolve(image, image.rect, new Point(), seed, 1, 0xFF000002);
            check(seed == 5 && image.getPixel(2, 1) == 2 && image.getPixel(4, 2) == 1 &&
                image.histogram()[2][2] == 2, "Continuation du fondu avec la graine précédente");
            seed = image.pixelDissolve(image, image.rect, new Point(), -1, 1, 0xFF000004);
            check(seed == 8 && image.getPixel(0, 2) == 4 && image.histogram()[2][4] == 2,
                "La graine négative a changé la séquence");
            image.dispose();
            return "Graines 10, 5 et 8 et positions exactes des pixels sur une surface 5 × 3";
        }

        private function bitmapDissolveClippingProbe():String
        {
            var source:BitmapData = new BitmapData(6, 5, false, 0);
            var destination:BitmapData = new BitmapData(6, 5, false, 0);
            for (var y:int = 0; y < 5; y++)
                for (var x:int = 0; x < 6; x++)
                    source.setPixel(x, y, y * 6 + x + 1);
            var seed:int = destination.pixelDissolve(source, new Rectangle(1, 1, 4, 3), new Point(-1, -1), 2, 3);
            check(seed == 3 && destination.getPixel(0, 0) == 15 && destination.getPixel(1, 0) == 16 &&
                destination.getPixel(2, 0) == 17 && destination.getPixel(2, 1) == 23 && destination.getPixel(1, 1) == 0,
                "Pixels hors cadre ou graine incorrecte");
            seed = destination.pixelDissolve(source, new Rectangle(1, 1, 2, 2), new Point(1, 2), 0, 5);
            check(seed == 1 && destination.getPixel(1, 2) == 8 && destination.getPixel(2, 2) == 9 &&
                destination.getPixel(1, 3) == 14 && destination.getPixel(2, 3) == 15, "Boucle de la séquence");
            var errorId:int = 0;
            try { destination.pixelDissolve(source, source.rect, new Point(), 0, -1); }
            catch (error:Error) { errorId = error.errorID; }
            source.dispose();
            destination.dispose();
            check(errorId == 2027, "Le fondu a accepté un nombre de pixels négatif");
            return "Copie découpée, cycle complet et erreur 2027 vérifiés";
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
