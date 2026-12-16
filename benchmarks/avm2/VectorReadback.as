        private function addGraphicsReadbackJobs():void
        {
            addProbe(2, "graphics-read-local", "Lecture des contours", "Ordre des objets, styles et indépendance du résultat", graphicsReadLocal);
            addProbe(2, "graphics-read-tree", "Lecture de la hiérarchie", "Repère local, ordre d’affichage et forme servant de masque", graphicsReadTree);
            addProbe(2, "graphics-read-curves", "Lecture des courbes", "Conservation du rendu après conversion en courbes quadratiques", graphicsReadCurves);
            addProbe(2, "graphics-read-paints", "Lecture des pinceaux", "Dégradé, matrices et valeurs par défaut d’un motif bitmap", graphicsReadPaints);
            addProbe(2, "graphics-read-timeline", "Lecture du dessin SWF", "Extraction du contenu vectoriel de la timeline active", graphicsReadTimeline);
        }

        private function firstReadPath(data:Vector.<IGraphicsData>):GraphicsPath
        {
            for each (var item:IGraphicsData in data)
                if (item is GraphicsPath) return item as GraphicsPath;
            throw new Error("Aucun tracé dans readGraphicsData");
        }

        private function readbackOrder(data:Vector.<IGraphicsData>):String
        {
            var kinds:Array = [];
            for each (var item:IGraphicsData in data)
            {
                if (item is GraphicsStroke)
                {
                    var stroke:GraphicsStroke = item as GraphicsStroke;
                    kinds.push("stroke " + stroke.thickness + "/" + stroke.caps + "/" + stroke.joints + "/" + stroke.miterLimit +
                        "/" + (stroke.fill is GraphicsSolidFill ? (stroke.fill as GraphicsSolidFill).color.toString(16) : "?"));
                }
                else if (item is GraphicsSolidFill)
                {
                    var fill:GraphicsSolidFill = item as GraphicsSolidFill;
                    kinds.push("solid " + fill.color.toString(16) + "/" + fill.alpha);
                }
                else if (item is GraphicsPath) kinds.push("path " + (item as GraphicsPath).winding + "/" + (item as GraphicsPath).commands.join(","));
                else if (item is GraphicsEndFill) kinds.push("end");
                else if (item is GraphicsGradientFill) kinds.push("gradient");
                else if (item is GraphicsBitmapFill) kinds.push("bitmap");
                else kinds.push("other");
            }
            return kinds.join("|");
        }

        private function graphicsReadLocal():String
        {
            var source:Shape = new Shape();
            source.x = 9;
            source.y = 5;
            source.graphics.beginFill(0x356792);
            source.graphics.lineStyle(2, 0xD39120, 1, true, LineScaleMode.NORMAL, CapsStyle.SQUARE, JointStyle.MITER, 8);
            source.graphics.drawRect(3, 4, 17, 15);
            source.graphics.endFill();
            var data:Vector.<IGraphicsData> = source.graphics.readGraphicsData(false);
            var order:String = readbackOrder(data);
            var path:GraphicsPath = firstReadPath(data);
            var coordinates:String = path.data.join(",");
            addChild(source);
            var attached:String = firstReadPath(source.graphics.readGraphicsData(false)).data.join(",");
            removeChild(source);
            var copy:Shape = new Shape();
            copy.graphics.drawGraphicsData(data);
            path.data[0] = 100;
            source.graphics.clear();
            var pixels:BitmapData = new BitmapData(38, 32, true, 0);
            pixels.draw(copy);
            var inside:uint = pixels.getPixel32(17, 13);
            var border:uint = pixels.getPixel32(3, 14);
            pixels.dispose();
            check(inside == 0xFF356792 && border == 0xFFD39120 && source.graphics.readGraphicsData().length == 0 &&
                coordinates == "3,4,20,4,20,19,3,19,3,4" && attached == coordinates &&
                order == "solid 356792/1|path evenOdd/1,2,2,2,2|end|stroke 2/none/round/3/d39120|path nonZero/1,2,2,2,2|stroke NaN/none/round/3/?|end",
                order + " / " + coordinates + " / sur scène " + attached + " / " + [inside.toString(16), border.toString(16)].join(","));
            return "Coordonnées locales à l’identique sur scène, styles séparés et copie indépendante";
        }

        private function graphicsReadTree():String
        {
            var parent:Sprite = new Sprite();
            parent.x = 5;
            parent.y = 7;
            parent.graphics.beginFill(0xAB7216);
            parent.graphics.drawRect(0, 0, 16, 16);
            parent.graphics.endFill();
            var nested:Sprite = new Sprite();
            nested.x = 10;
            nested.y = 2;
            nested.scaleX = nested.scaleY = 2;
            parent.addChild(nested);
            var child:Shape = new Shape();
            child.x = 2;
            child.y = 1;
            child.graphics.beginFill(0x3D9874);
            child.graphics.drawRect(0, 0, 10, 9);
            child.graphics.endFill();
            nested.addChild(child);
            var hidden:Shape = new Shape();
            hidden.graphics.beginFill(0x7722BB);
            hidden.graphics.drawRect(0, 0, 40, 35);
            hidden.visible = false;
            parent.addChild(hidden);
            var mask:Shape = new Shape();
            mask.graphics.beginFill(0x235794);
            mask.graphics.drawRect(19, 5, 5, 5);
            parent.addChild(mask);
            child.mask = mask;
            var mesh:Shape = new Shape();
            var vertices:Vector.<Number> = new Vector.<Number>();
            vertices.push(25, 30, 48, 30, 48, 44);
            mesh.graphics.beginFill(0xD70926);
            mesh.graphics.drawTriangles(vertices);
            parent.addChild(mesh);
            var own:Vector.<IGraphicsData> = parent.graphics.readGraphicsData(false);
            var all:Vector.<IGraphicsData> = parent.graphics.readGraphicsData();
            var ownOrder:String = readbackOrder(own);
            var allOrder:String = readbackOrder(all);
            var duplicate:Shape = new Shape();
            duplicate.graphics.drawGraphicsData(all);
            var pixels:BitmapData = new BitmapData(48, 40, true, 0);
            pixels.draw(duplicate);
            var parentColor:uint = pixels.getPixel32(8, 10);
            var overlap:uint = pixels.getPixel32(20, 14);
            var maskColor:uint = pixels.getPixel32(20, 7);
            var meshColor:uint = pixels.getPixel32(42, 34);
            var outside:uint = pixels.getPixel32(3, 37);
            pixels.dispose();
            var geometry:Array = [];
            for each (var item:IGraphicsData in all)
                if (item is GraphicsPath) geometry.push((item as GraphicsPath).data.join(","));
            check(parentColor == 0xFFAB7216 && overlap == 0xFF3D9874 && maskColor == 0xFF235794 && meshColor == 0xFFD70926 &&
                outside == 0 && ownOrder.indexOf("3d9874") < 0 && allOrder.indexOf("7722bb") < 0 &&
                geometry.join("|") == "0,0,16,0,16,16,0,16,0,0|14,4,34,4,34,22,14,22,14,4|19,5,24,5,24,10,19,10,19,5|25,30,48,30,48,44,25,30",
                ownOrder + " / " + allOrder + " / " + geometry.join("|") + " / " +
                [parentColor, overlap, maskColor, meshColor, outside].join(","));
            return "Coordonnées, masque sous forme de tracé, triangle uni et visibilité vérifiés";
        }

        private function graphicsReadCurves():String
        {
            var source:Shape = new Shape();
            source.graphics.beginFill(0xA4484E);
            source.graphics.drawRoundRectComplex(2, 2, 20, 19, 5, 3, 2, 1);
            source.graphics.endFill();
            source.graphics.beginFill(0x3D715F);
            source.graphics.drawEllipse(26, 2, 23, 16);
            source.graphics.endFill();
            source.graphics.beginFill(0xF19D49);
            source.graphics.moveTo(6, 31);
            source.graphics.cubicCurveTo(10, 23, 23, 24, 27, 31);
            source.graphics.curveTo(16, 43, 6, 31);
            source.graphics.endFill();
            var data:Vector.<IGraphicsData> = source.graphics.readGraphicsData();
            var duplicate:Shape = new Shape();
            duplicate.graphics.drawGraphicsData(data);
            var pixels:BitmapData = new BitmapData(52, 45, true, 0);
            pixels.draw(duplicate);
            var corner:uint = pixels.getPixel32(2, 2);
            var rounded:uint = pixels.getPixel32(12, 10);
            var ellipse:uint = pixels.getPixel32(38, 10);
            var cubic:uint = pixels.getPixel32(16, 31);
            pixels.dispose();
            check(corner == 0 && rounded == 0xFFA4484E && ellipse == 0xFF3D715F && cubic == 0xFFF19D49,
                readbackOrder(data) + " / " + [corner, rounded, ellipse, cubic].join(","));
            for each (var item:IGraphicsData in data)
            {
                if (item is GraphicsPath)
                {
                    var path:GraphicsPath = item as GraphicsPath;
                    check(path.commands.indexOf(GraphicsPathCommand.CUBIC_CURVE_TO) < 0, "Commande cubique conservée");
                }
            }
            return "Angles arrondis, ellipse et Bézier redessinés en segments quadratiques";
        }

        private function graphicsReadPaints():String
        {
            var source:Shape = new Shape();
            source.x = 4;
            var matrix:Matrix = new Matrix();
            matrix.createGradientBox(20, 10);
            source.graphics.beginGradientFill(GradientType.LINEAR, [0xEE0000, 0x0000EE], [1, 1], [0, 255], matrix);
            source.graphics.drawRect(0, 0, 20, 10);
            source.graphics.endFill();
            var texture:BitmapData = new BitmapData(4, 4, true, 0xFF213D4C);
            texture.fillRect(new Rectangle(2, 0, 2, 4), 0xFFC09B32);
            source.graphics.beginBitmapFill(texture, new Matrix(3, 0, 0, 2, 0, 13), false, true);
            source.graphics.drawRect(0, 13, 12, 8);
            source.graphics.endFill();
            var data:Vector.<IGraphicsData> = source.graphics.readGraphicsData(false);
            var gradient:GraphicsGradientFill;
            var bitmap:GraphicsBitmapFill;
            for each (var item:IGraphicsData in data)
            {
                if (item is GraphicsGradientFill) gradient = item as GraphicsGradientFill;
                if (item is GraphicsBitmapFill) bitmap = item as GraphicsBitmapFill;
            }
            check(gradient != null && bitmap != null, readbackOrder(data));
            var detail:String = [gradient.type, gradient.matrix.tx, gradient.ratios.join(","), bitmap.repeat, bitmap.smooth, bitmap.matrix.tx,
                bitmap.matrix.a, bitmap.matrix.d, bitmap.matrix.ty, bitmap.bitmapData.width].join("|");
            var duplicate:Shape = new Shape();
            duplicate.graphics.drawGraphicsData(data);
            var pixels:BitmapData = new BitmapData(29, 24, true, 0);
            pixels.draw(duplicate);
            var left:uint = pixels.getPixel(2, 4);
            var right:uint = pixels.getPixel(17, 4);
            var dark:uint = pixels.getPixel32(2, 15);
            var light:uint = pixels.getPixel32(9, 15);
            check((left >>> 16) > 180 && (right & 255) > 180 && dark == 0xFF213D4C && light == 0xFFC09B32 &&
                bitmap.repeat && !bitmap.smooth && Math.abs(gradient.matrix.tx - 10) < 0.05 &&
                Math.abs(bitmap.matrix.a - 3) < 0.01 && Math.abs(bitmap.matrix.d - 2) < 0.01,
                detail + " / " + [left.toString(16), right.toString(16), dark.toString(16), light.toString(16)].join(","));
            pixels.dispose();
            texture.dispose();
            return "Couleurs des pinceaux, matrices et valeurs Flash du motif vérifiées";
        }

        private function graphicsReadTimeline():String
        {
            var clip:MovieClip = getChildByName("nativeTimeline") as MovieClip;
            clip.visible = true;
            clip.gotoAndStop(1);
            var own:Vector.<IGraphicsData> = clip.graphics.readGraphicsData(false);
            var data:Vector.<IGraphicsData> = clip.graphics.readGraphicsData();
            clip.visible = false;
            clip.gotoAndPlay(1);
            var copy:Shape = new Shape();
            copy.graphics.drawGraphicsData(data);
            var pixels:BitmapData = new BitmapData(720, 420, true, 0);
            pixels.draw(copy);
            var background:uint = pixels.getPixel32(3, 2);
            var bar:uint = pixels.getPixel32(27, 31);
            var cursor:uint = pixels.getPixel32(27, 102);
            pixels.dispose();
            check(own.length == 0 && background == 0xFF0E1E30 && bar == 0xFF42E8C6 && cursor == 0xFFD5FCF3,
                own.length + " / " + readbackOrder(data) + " / " + firstReadPath(data).data.join(",") + " / " +
                [background.toString(16), bar.toString(16), cursor.toString(16)].join(","));
            return "Cinq formes dessinent les pixels attendus aux coordonnées de la timeline";
        }
