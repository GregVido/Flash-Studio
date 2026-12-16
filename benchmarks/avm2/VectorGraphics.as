        private function addVectorGraphicsJobs():void
        {
            addProbe(2, "graphics-path-winding", "Règles de remplissage", "Deux contours, commandes larges et mesures des pixels", graphicsPathWinding);
            addProbe(2, "graphics-path-curves", "Commandes de tracé", "Courbes quadratiques et cubiques, avancement du point courant", graphicsPathCurves);
            addProbe(2, "graphics-data-solid", "Données de dessin", "Fond, contour, fin de remplissage et interfaces", graphicsDataSolid);
            addProbe(2, "graphics-data-paints", "Pinceaux par objet", "Dégradé, motif bitmap et transformation du motif", graphicsDataPaints);
            addProbe(2, "graphics-line-paints", "Pinceaux de contour", "Dégradés linéaire et radial, contour bitmap", graphicsLinePaints);
            addProbe(2, "graphics-data-copy", "Copie d’un dessin", "Rendu indépendant et poursuite d’un style après copie", graphicsDataCopy);
            addProbe(2, "graphics-mesh-culling", "Triangles indexés", "Orientation, contour, assemblage des faces", graphicsMeshCulling);
            addProbe(2, "graphics-mesh-bitmap", "Triangles texturés", "Coordonnées UV, orientations, copie du dessin", graphicsMeshBitmap);
            addProbe(2, "graphics-mesh-perspective", "Perspective UVT", "Projection et mesure des texels", graphicsMeshPerspective);
            addProbe(2, "graphics-mesh-sampling", "Échantillonnage du maillage", "Coordonnées hors plage, lissage et matrice sans UV", graphicsMeshSampling);
            addProbe(2, "graphics-mesh-validation", "Validation du maillage", "Indices hors limites, culling invalide et longueurs des vecteurs", graphicsMeshValidation);
            addGraphicsReadbackJobs();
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

        private function graphicsMeshCulling():String
        {
            var vertices:Vector.<Number> = new Vector.<Number>();
            vertices.push(2, 2, 14, 2, 2, 14, 18, 2, 30, 2, 18, 14);
            var indices:Vector.<int> = new Vector.<int>();
            indices.push(0, 1, 2, 3, 5, 4);
            var shape:Shape = new Shape();
            shape.graphics.beginFill(0x06400A);
            shape.graphics.lineStyle(2, 0xD33A00);
            shape.graphics.drawTriangles(vertices, indices, null, TriangleCulling.POSITIVE);
            var bitmap:BitmapData = new BitmapData(34, 20, true, 0);
            bitmap.draw(shape);
            var culled:uint = bitmap.getPixel32(5, 5);
            var visible:uint = bitmap.getPixel32(21, 5);
            var edge:uint = bitmap.getPixel32(22, 2);
            bitmap.dispose();
            check(culled == 0 && visible == 0xFF06400A && edge == 0xFFD33A00,
                "Triangles et contour · " + [culled.toString(16), visible.toString(16), edge.toString(16)].join(","));
            return "Face positive masquée, face négative et contour visibles";
        }

        private function graphicsMeshTexture():BitmapData
        {
            var bitmap:BitmapData = new BitmapData(8, 8, true, 0);
            for (var y:int = 0; y < 8; ++y)
            {
                for (var x:int = 0; x < 8; ++x)
                    bitmap.setPixel32(x, y, 0xFF000000 | ((x + 1) << 16) | ((y + 1) << 8) | 0x7B);
            }
            return bitmap;
        }

        private function graphicsMeshBitmap():String
        {
            var shape:Shape = new Shape();
            var texture:BitmapData = graphicsMeshTexture();
            var vertices:Vector.<Number> = new Vector.<Number>();
            vertices.push(2, 2, 34, 2, 34, 34, 2, 34);
            var indices:Vector.<int> = new Vector.<int>();
            indices.push(0, 1, 2, 0, 2, 3);
            var uv:Vector.<Number> = new Vector.<Number>();
            uv.push(1, 0, 1, 1, 0, 1, 0, 0);
            var triangles:GraphicsTrianglePath = new GraphicsTrianglePath(vertices, indices, uv, TriangleCulling.NONE);
            check(triangles is IGraphicsPath && triangles is IGraphicsData && triangles.vertices === vertices &&
                triangles.indices === indices && triangles.uvtData === uv && triangles.culling == TriangleCulling.NONE,
                "Propriétés et interfaces du maillage");
            var data:Vector.<IGraphicsData> = new Vector.<IGraphicsData>();
            data.push(new GraphicsBitmapFill(texture, new Matrix(3, 0, 0, 2, 27, 24), false, false), triangles, new GraphicsEndFill());
            shape.graphics.drawGraphicsData(data);
            var duplicate:Shape = new Shape();
            duplicate.graphics.copyFrom(shape.graphics);
            shape.graphics.clear();
            var bitmap:BitmapData = new BitmapData(36, 36, true, 0);
            bitmap.draw(duplicate);
            var topLeft:uint = bitmap.getPixel32(7, 7);
            var topRight:uint = bitmap.getPixel32(28, 7);
            var bottomLeft:uint = bitmap.getPixel32(7, 28);
            var diagonal:uint = bitmap.getPixel32(16, 16);
            check(topLeft == 0xFF07027B && topRight == 0xFF07077B && bottomLeft == 0xFF02027B &&
                diagonal == 0xFF05047B && bitmap.getPixel32(0, 0) == 0,
                "Maillage UV · " + [topLeft.toString(16), topRight.toString(16), bottomLeft.toString(16), diagonal.toString(16)].join(","));
            bitmap.dispose();
            texture.dispose();
            return "La texture tournée conserve ses quatre échantillons et la diagonale reste opaque";
        }

        private function graphicsMeshPerspective():String
        {
            var shape:Shape = new Shape();
            var texture:BitmapData = graphicsMeshTexture();
            var vertices:Vector.<Number> = new Vector.<Number>();
            vertices.push(0, 0, 32, 0, 0, 32);
            var uvt:Vector.<Number> = new Vector.<Number>();
            uvt.push(0, 0, 1, 1, 0, 4, 0, 1, 1);
            shape.graphics.beginBitmapFill(texture, null, false, false);
            shape.graphics.drawTriangles(vertices, null, uvt);
            var bitmap:BitmapData = new BitmapData(36, 36, true, 0);
            bitmap.draw(shape);
            var near:uint = bitmap.getPixel32(8, 8);
            var far:uint = bitmap.getPixel32(17, 12);
            var outside:uint = bitmap.getPixel32(24, 24);
            check(near == 0xFF05027B && far == 0xFF07027B && outside == 0,
                "Maillage UVT · " + [near.toString(16), far.toString(16), outside.toString(16)].join(","));
            bitmap.dispose();
            texture.dispose();
            return "Le coefficient T décale le texel échantillonné dans les deux points de contrôle";
        }

        private function graphicsMeshValidation():String
        {
            var shape:Shape = new Shape();
            var vertices:Vector.<Number> = new Vector.<Number>();
            vertices.push(0, 0, 12, 0, 0, 12);
            var indices:Vector.<int> = new Vector.<int>();
            indices.push(0, 1, 2, 0, 1, 9);
            var uv:Vector.<Number> = new Vector.<Number>();
            uv.push(0, 0);
            var range:int = 0;
            var badCulling:int = 0;
            var shortTexture:int = 0;
            var setterError:int = 0;
            var mesh:GraphicsTrianglePath = new GraphicsTrianglePath();
            mesh.culling = TriangleCulling.NEGATIVE;
            try { mesh.culling = "wrong"; }
            catch (propertyError:Error) { setterError = propertyError.errorID; }
            shape.graphics.beginFill(0x362498);
            try { shape.graphics.drawTriangles(vertices, indices); }
            catch (indexError:Error) { range = indexError.errorID; }
            try { shape.graphics.drawTriangles(vertices, null, null, "wrong"); }
            catch (cullingError:Error) { badCulling = cullingError.errorID; }
            try { shape.graphics.drawTriangles(vertices, null, uv); }
            catch (textureError:Error) { shortTexture = textureError.errorID; }
            var bitmap:BitmapData = new BitmapData(16, 16, true, 0);
            bitmap.draw(shape);
            var valid:uint = bitmap.getPixel32(3, 3);
            bitmap.dispose();
            check(range == 0 && badCulling == 2008 && shortTexture == 2004 && valid == 0xFF362498 &&
                    setterError == 2008 && mesh.culling == TriangleCulling.NEGATIVE,
                "Validation Flash · " + [range, badCulling, shortTexture, valid.toString(16), setterError, mesh.culling].join(","));
            return "Face invalide ignorée, erreurs 2008 et 2004 vérifiées";
        }

        private function graphicsMeshSampling():String
        {
            var texture:BitmapData = new BitmapData(4, 4, false, 0x112233);
            texture.fillRect(new Rectangle(2, 0, 2, 4), 0xFFDDEEFF);
            var vertices:Vector.<Number> = new Vector.<Number>();
            vertices.push(0, 0, 12, 0, 0, 12);
            var outside:Vector.<Number> = new Vector.<Number>();
            outside.push(1.2, 0, 1.5, 0, 1.2, 1);
            var middle:Vector.<Number> = new Vector.<Number>();
            middle.push(0, 0, 1, 0, 0, 1);
            var shape:Shape = new Shape();
            shape.graphics.beginBitmapFill(texture, null, true, false);
            shape.graphics.drawTriangles(vertices, null, outside);
            var bitmap:BitmapData = new BitmapData(16, 16, true, 0);
            bitmap.draw(shape);
            var tiled:uint = bitmap.getPixel32(2, 2);
            shape.graphics.clear();
            shape.graphics.beginBitmapFill(texture, null, false, false);
            shape.graphics.drawTriangles(vertices, null, outside);
            bitmap.fillRect(bitmap.rect, 0);
            bitmap.draw(shape);
            var clamped:uint = bitmap.getPixel32(2, 2);
            shape.graphics.clear();
            shape.graphics.beginBitmapFill(texture, null, false, true);
            shape.graphics.drawTriangles(vertices, null, middle);
            bitmap.fillRect(bitmap.rect, 0);
            bitmap.draw(shape);
            var filtered:Array = [bitmap.getPixel32(2, 2), bitmap.getPixel32(5, 2), bitmap.getPixel32(8, 2)];
            bitmap.fillRect(bitmap.rect, 0);
            bitmap.draw(shape, null, null, null, null, true);
            var smoothed:Array = [bitmap.getPixel32(2, 2), bitmap.getPixel32(5, 2), bitmap.getPixel32(8, 2)];
            shape.graphics.clear();
            shape.graphics.beginBitmapFill(texture, new Matrix(3, 0, 0, 3), true, false);
            shape.graphics.drawTriangles(vertices);
            bitmap.fillRect(bitmap.rect, 0);
            bitmap.draw(shape);
            var local:uint = bitmap.getPixel32(2, 2);
            bitmap.dispose();
            texture.dispose();
            var mix:uint = (uint(filtered[1]) >>> 16) & 255;
            var end:uint = (uint(filtered[2]) >>> 16) & 255;
            check(tiled == 0xFF112233 && clamped == 0xFFDDEEFF && filtered.join(",") == smoothed.join(",") &&
                filtered[0] == 0xFF112233 && mix >= 62 && mix <= 88 && end >= 219 && end <= 222 && local == 0xFF112233,
                "Échantillonnage · " + [tiled.toString(16), clamped.toString(16), filtered.join("/"), smoothed.join("/"), local.toString(16)].join(","));
            return "Répétition UV, clamp, interpolation bilinéaire et matrice sans UV vérifiés";
        }
