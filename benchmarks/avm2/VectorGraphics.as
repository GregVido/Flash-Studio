        private function addVectorGraphicsJobs():void
        {
            addProbe(2, "graphics-path-winding", "Règles de remplissage", "Deux contours, commandes larges et mesures des pixels", graphicsPathWinding);
            addProbe(2, "graphics-path-curves", "Commandes de tracé", "Courbes quadratiques et cubiques, avancement du point courant", graphicsPathCurves);
            addProbe(2, "graphics-data-solid", "Données de dessin", "Fond, contour, fin de remplissage et interfaces", graphicsDataSolid);
            addProbe(2, "graphics-data-paints", "Pinceaux par objet", "Dégradé, motif bitmap et transformation du motif", graphicsDataPaints);
            addProbe(2, "graphics-line-paints", "Pinceaux de contour", "Dégradés linéaire et radial, contour bitmap", graphicsLinePaints);
            addProbe(2, "graphics-data-copy", "Copie d’un dessin", "Rendu indépendant et poursuite d’un style après copie", graphicsDataCopy);
        }

        private function graphicsBoxPath(x:Number, y:Number, endX:Number, endY:Number):GraphicsPath
        {
            var path:GraphicsPath = new GraphicsPath();
            path.moveTo(x, y);
            path.lineTo(endX, y);
            path.lineTo(endX, endY);
            path.lineTo(x, endY);
            path.lineTo(x, y);
            return path;
        }

        private function graphicsPathWinding():String
        {
            var path:GraphicsPath = graphicsBoxPath(2, 2, 30, 30);
            path.wideMoveTo(9, 9);
            path.wideLineTo(23, 9);
            path.lineTo(23, 23);
            path.lineTo(9, 23);
            path.lineTo(9, 9);
            check(path.commands.length == 10 && path.data.length == 24 && path.commands[5] == GraphicsPathCommand.WIDE_MOVE_TO &&
                path.commands[6] == GraphicsPathCommand.WIDE_LINE_TO, "Le tracé ne conserve pas les paramètres des commandes larges");
            var shape:Shape = new Shape();
            var bitmap:BitmapData = new BitmapData(32, 32, true, 0);
            shape.graphics.beginFill(0x1C5893);
            shape.graphics.drawPath(path.commands, path.data, GraphicsPathWinding.EVEN_ODD);
            bitmap.draw(shape);
            check(bitmap.getPixel32(5, 5) == 0xFF1C5893 && bitmap.getPixel32(14, 14) == 0,
                "Le contour intérieur pair-impair ne forme pas un trou");
            shape.graphics.clear();
            shape.graphics.beginFill(0x1C5893);
            shape.graphics.drawPath(path.commands, path.data, GraphicsPathWinding.NON_ZERO);
            bitmap.draw(shape);
            check(bitmap.getPixel32(14, 14) == 0xFF1C5893, "Le contour de même sens n’est pas rempli en nonZero");
            bitmap.dispose();
            return "Même tracé avec un centre transparent en evenOdd et opaque en nonZero";
        }

        private function graphicsPathCurves():String
        {
            var path:GraphicsPath = new GraphicsPath();
            check(path.commands == null && path.data == null, "Les vecteurs d’un tracé neuf doivent être nuls");
            path.moveTo(4, 17);
            path.commands.unshift(GraphicsPathCommand.NO_OP);
            path.curveTo(4, 4, 16, 4);
            path.cubicCurveTo(29, 4, 29, 29, 16, 29);
            path.curveTo(4, 29, 4, 17);
            var shape:Shape = new Shape();
            shape.graphics.beginFill(0xB84B2A);
            shape.graphics.drawPath(path.commands, path.data);
            shape.graphics.endFill();
            shape.graphics.lineStyle(3, 0x38A16B);
            shape.graphics.lineTo(30, 17);
            var bitmap:BitmapData = new BitmapData(34, 34, true, 0);
            bitmap.draw(shape);
            check(bitmap.getPixel32(16, 11) == 0xFFB84B2A && bitmap.getPixel32(16, 17) == 0xFF38A16B &&
                bitmap.getPixel32(2, 2) == 0, "Courbes ou point courant · " +
                [bitmap.getPixel32(16, 11).toString(16), bitmap.getPixel32(16, 17).toString(16), bitmap.getPixel32(2, 2).toString(16)].join(","));
            bitmap.dispose();
            return "Courbes remplies et trait ajouté depuis le dernier point du tracé";
        }

        private function graphicsDataSolid():String
        {
            var path:GraphicsPath = graphicsBoxPath(6, 6, 25, 25);
            var fill:GraphicsSolidFill = new GraphicsSolidFill(0x447AB2, 1);
            var outline:GraphicsStroke = new GraphicsStroke(4, false, LineScaleMode.NORMAL, CapsStyle.NONE,
                JointStyle.MITER, 4, new GraphicsSolidFill(0xE16E3C));
            var data:Vector.<IGraphicsData> = new Vector.<IGraphicsData>();
            data.push(fill, outline, path, new GraphicsEndFill());
            check(fill is IGraphicsFill && outline is IGraphicsStroke && path is IGraphicsPath && path is IGraphicsData &&
                outline.thickness == 4 && outline.caps == CapsStyle.NONE && outline.joints == JointStyle.MITER,
                "Styles ou interfaces GraphicsData incorrects");
            var shape:Shape = new Shape();
            shape.graphics.drawGraphicsData(data);
            shape.graphics.lineStyle();
            shape.graphics.drawRect(26, 26, 4, 4);
            var bitmap:BitmapData = new BitmapData(32, 32, true, 0);
            bitmap.draw(shape);
            check(bitmap.getPixel32(16, 16) == 0xFF447AB2 && bitmap.getPixel32(6, 14) == 0xFFE16E3C &&
                bitmap.getPixel32(29, 29) == 0, "Le contour, le remplissage ou sa terminaison diffèrent");
            bitmap.dispose();
            return "Pixel du contour orange, centre bleu et zone suivante transparente";
        }

        private function graphicsDataPaints():String
        {
            var shape:Shape = new Shape();
            var gradientMatrix:Matrix = new Matrix();
            gradientMatrix.createGradientBox(24, 12);
            var gradient:GraphicsGradientFill = new GraphicsGradientFill(GradientType.LINEAR, [0xFF0000, 0x0000FF],
                [1, 1], [0, 255], gradientMatrix, SpreadMethod.PAD, InterpolationMethod.RGB);
            var pattern:BitmapData = new BitmapData(2, 1, false, 0x112233);
            pattern.setPixel(1, 0, 0xAABBCC);
            var paint:GraphicsBitmapFill = new GraphicsBitmapFill(pattern, new Matrix(3, 0, 0, 1, 2, 13), true, false);
            var data:Vector.<IGraphicsData> = new Vector.<IGraphicsData>();
            data.push(gradient, graphicsBoxPath(0, 0, 24, 12), new GraphicsEndFill(), paint,
                graphicsBoxPath(2, 13, 23, 20), new GraphicsEndFill());
            shape.graphics.drawGraphicsData(data);
            var bitmap:BitmapData = new BitmapData(26, 22, true, 0);
            bitmap.draw(shape);
            var left:uint = bitmap.getPixel(2, 5);
            var right:uint = bitmap.getPixel(21, 5);
            var first:uint = bitmap.getPixel(3, 15);
            var next:uint = bitmap.getPixel(6, 15);
            check((left >>> 16) > 210 && (right & 255) > 210 && first == 0x112233 && next == 0xAABBCC &&
                bitmap.getPixel(9, 15) == first && paint.repeat && gradient.interpolationMethod == InterpolationMethod.RGB,
                "Pinceaux · " + [left.toString(16), right.toString(16), first.toString(16), next.toString(16)].join(","));
            bitmap.dispose();
            pattern.dispose();
            return "Sens du dégradé et alternance du motif mis à l’échelle vérifiés";
        }

        private function graphicsLinePaints():String
        {
            var shape:Shape = new Shape();
            var matrix:Matrix = new Matrix();
            matrix.createGradientBox(24, 8);
            shape.graphics.lineStyle(4, 0, 1, false, LineScaleMode.NORMAL, CapsStyle.NONE);
            shape.graphics.lineGradientStyle(GradientType.LINEAR, [0xFF0000, 0x0000FF], [1, 1], [0, 255], matrix);
            shape.graphics.moveTo(0, 4);
            shape.graphics.lineTo(24, 4);
            matrix.createGradientBox(24, 8, 0, 0, 8);
            shape.graphics.lineGradientStyle(GradientType.RADIAL, [0x00FF00, 0x000000], [1, 1], [0, 255], matrix);
            shape.graphics.moveTo(0, 12);
            shape.graphics.lineTo(24, 12);
            var texture:BitmapData = new BitmapData(2, 1, false, 0xEECC33);
            texture.setPixel(1, 0, 0x3344DD);
            shape.graphics.lineBitmapStyle(texture, new Matrix(3, 0, 0, 1), true, false);
            shape.graphics.moveTo(0, 20);
            shape.graphics.lineTo(24, 20);
            var bitmap:BitmapData = new BitmapData(26, 24, true, 0);
            bitmap.draw(shape);
            var left:uint = bitmap.getPixel(2, 4);
            var right:uint = bitmap.getPixel(21, 4);
            var center:uint = bitmap.getPixel(12, 12);
            var edge:uint = bitmap.getPixel(2, 12);
            var first:uint = bitmap.getPixel(1, 20);
            var second:uint = bitmap.getPixel(4, 20);
            check((left >>> 16) > 210 && (right & 255) > 210 && (center & 0xFF00) > 0xC000 &&
                (edge & 0xFF00) < 0x5000 && first == 0xEECC33 && second == 0x3344DD && bitmap.getPixel32(12, 16) == 0,
                "Contours · " + [left.toString(16), right.toString(16), center.toString(16), edge.toString(16),
                    first.toString(16), second.toString(16), bitmap.getPixel32(12, 16).toString(16)].join(","));
            bitmap.dispose();
            texture.dispose();
            return "Contours linéaire, radial et bitmap en pixels, zone extérieure transparente";
        }

        private function graphicsDataCopy():String
        {
            var source:Shape = new Shape();
            var duplicate:Shape = new Shape();
            var matrix:Matrix = new Matrix();
            matrix.createGradientBox(16, 12);
            source.graphics.beginGradientFill(GradientType.LINEAR, [0x000000, 0xFFFFFF], [1, 1], [0, 255], matrix);
            source.graphics.drawRect(0, 0, 16, 12);
            duplicate.graphics.copyFrom(source.graphics);
            source.graphics.clear();
            duplicate.graphics.drawRect(0, 12, 16, 10);
            var pixels:BitmapData = new BitmapData(16, 24, true, 0);
            pixels.draw(duplicate);
            var first:uint = pixels.getPixel32(12, 5);
            var second:uint = pixels.getPixel32(12, 16);
            check((first >>> 24) == 255 && (first & 255) > 150 && first == second, "Copie · " + first.toString(16) + "," + second.toString(16));
            pixels.dispose();
            return "Dégradé indépendant de la source et utilisable pour poursuivre le dessin";
        }
