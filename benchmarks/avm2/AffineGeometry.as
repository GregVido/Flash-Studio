        private function addAffineGeometryJobs():void
        {
            addProbe(2, "geometry-matrix-rows", "Lignes et colonnes", "Échanges entre Matrix et Vector3D", geometryMatrixRows);
            addProbe(2, "geometry-rectangle-points", "Points du rectangle", "Coins, dimensions et copies indépendantes", geometryRectanglePoints);
            addProbe(2, "geometry-display-matrix", "Transformation affine", "Cisaillement, coordonnées composées, limites et pixels", geometryDisplayMatrix);
            addProbe(2, "geometry-timeline-matrix", "Matrice de timeline", "Lecture et réassignation d’un clip SWF", geometryTimelineMatrix);
            addProbe(2, "geometry-color-transform", "Transformation de couleur", "Copies, alpha et composition de la hiérarchie", geometryColorTransform);
        }

        private function affineParts(value:Matrix):String
        {
            return [value.a, value.b, value.c, value.d, value.tx, value.ty].join(",");
        }

        private function geometryMatrixRows():String
        {
            var value:Matrix = new Matrix(2, 3, 5, 7, 11, 13);
            var components:Vector3D = new Vector3D(0, 0, 0, 77);
            value.copyRowTo(0, components);
            var row:String = [components.x, components.y, components.z, components.w].join(",");
            value.copyColumnTo(2, components);
            var column:String = [components.x, components.y, components.z, components.w].join(",");
            value.copyRowTo(2, components);
            var bottom:String = [components.x, components.y, components.z, components.w].join(",");
            value.copyRowFrom(1, new Vector3D(17, 19, 23));
            value.copyColumnFrom(0, new Vector3D(29, 31, 37));
            var invalid:int = 0;
            try { value.copyColumnTo(3, components); }
            catch (error:Error) { invalid = error.errorID; }
            check(row == "2,5,11,77" && column == "11,13,1,77" && bottom == "0,0,1,77" &&
                invalid == 0 && affineParts(value) == "29,17,31,19,37,23" && value.toString() == "(a=29, b=17, c=31, d=19, tx=37, ty=23)",
                [row, column, bottom, affineParts(value), invalid, value.toString()].join(" / "));
            return [row, column, bottom, invalid].join(" / ");
        }

        private function geometryRectanglePoints():String
        {
            var bounds:Rectangle = new Rectangle(2, 3, 8, 9);
            var oldCorner:Point = bounds.bottomRight;
            bounds.topLeft = new Point(4, 5);
            var first:String = bounds.toString();
            oldCorner.x = 100;
            bounds.bottomRight = new Point(17, 21);
            var second:String = bounds.size.toString();
            bounds.size = new Point(6, 12);
            check(first == "(x=4, y=5, w=6, h=7)" && second == "(x=13, y=16)" &&
                bounds.toString() == "(x=4, y=5, w=6, h=12)" && bounds.bottomRight.equals(new Point(10, 17)),
                [first, second, bounds.toString(), bounds.bottomRight.toString()].join(" / "));
            return "Coins et dimensions se mettent à jour dans les deux sens";
        }

        private function geometryDisplayMatrix():String
        {
            var parent:Sprite = new Sprite();
            var child:Shape = new Shape();
            child.graphics.beginFill(0x369176);
            child.graphics.drawRect(0, 0, 8, 6);
            child.graphics.endFill();
            parent.addChild(child);
            parent.transform.matrix = new Matrix(1.5, 0, 0, 2, 11, 13);
            var source:Matrix = new Matrix(2, 0.5, 0.75, 1, 6, 9);
            child.transform.matrix = source;
            source.tx = 200;
            var copy:Matrix = child.transform.matrix;
            copy.tx = 300;
            addChild(parent);
            var local:String;
            var global:String;
            var extent:String;
            var moved:String;
            var origin:Point;
            var pixels:BitmapData = new BitmapData(46, 34, true, 0);
            try
            {
                local = affineParts(child.transform.matrix);
                global = affineParts(child.transform.concatenatedMatrix);
                extent = child.transform.pixelBounds.toString();
                origin = child.localToGlobal(new Point(2, 2));
                child.x = 10;
                moved = affineParts(child.transform.matrix);
                pixels.draw(parent);
            }
            finally { removeChild(parent); }
            var inside:uint = pixels.getPixel32(17, 13);
            var outside:uint = pixels.getPixel32(6, 13);
            pixels.dispose();
            check(child.transform is Transform && child.transform.matrix3D == null && local == "2,0.5,0.75,1,6,9" &&
                global == "3,1,1.125,2,20,31" && extent == "(x=20, y=31, w=31, h=20)" &&
                moved == "2,0.5,0.75,1,10,9" && origin.equals(new Point(28.25, 37)) &&
                inside == 0xFF369176 && outside == 0,
                [local, global, extent, moved, origin.toString(), inside.toString(16), outside.toString(16)].join(" / "));
            return extent;
        }

        private function geometryTimelineMatrix():String
        {
            var clip:MovieClip = getChildByName("nativeTimeline") as MovieClip;
            var original:Matrix = clip.transform.matrix;
            var read:String;
            var changed:String;
            try
            {
                clip.transform.matrix = new Matrix(1, 0.25, 0.5, 2, 36, 24);
                clip.gotoAndStop(30);
                read = affineParts(clip.transform.matrix);
                clip.y = 31;
                changed = affineParts(clip.transform.matrix);
            }
            finally
            {
                clip.transform.matrix = original;
                clip.gotoAndPlay(1);
            }
            check(affineParts(original) == "1,0,0,1,448,290" && read == "1,0.25,0.5,2,36,24" &&
                changed == "1,0.25,0.5,2,36,31", [affineParts(original), read, changed].join(" / "));
            return "La matrice du clip reste cohérente au changement d’image";
        }

        private function geometryColorTransform():String
        {
            var container:Sprite = new Sprite();
            var parent:Sprite = new Sprite();
            var child:Shape = new Shape();
            child.graphics.beginFill(0x806040);
            child.graphics.drawRect(1, 1, 10, 10);
            child.graphics.endFill();
            parent.addChild(child);
            container.addChild(parent);
            parent.transform.colorTransform = new ColorTransform(0.5, 0.75, 1, 1, 4, 8, 0, 0);
            var input:ColorTransform = new ColorTransform(1, 0.5, 0.5, 0.75, 10, 20, 30, 0);
            child.transform.colorTransform = input;
            input.redOffset = 200;
            var local:ColorTransform = child.transform.colorTransform;
            local.redOffset = 150;
            child.alpha = 0.5;
            var detached:ColorTransform = child.transform.concatenatedColorTransform;
            var composite:ColorTransform;
            var pixels:BitmapData = new BitmapData(13, 13, true, 0);
            addChild(container);
            try
            {
                composite = child.transform.concatenatedColorTransform;
                pixels.draw(container);
            }
            finally { removeChild(container); }
            var pixel:uint = pixels.getPixel32(5, 5);
            pixels.dispose();
            check(detached.redMultiplier == 1 && detached.redOffset == 10 && child.transform.colorTransform.redOffset == 10 &&
                child.transform.colorTransform.alphaMultiplier == 0.5 &&
                composite.redMultiplier == 0.5 && composite.greenMultiplier == 0.375 && composite.blueMultiplier == 0.5 &&
                composite.alphaMultiplier == 0.5 && composite.redOffset == 9 && composite.greenOffset == 23 &&
                composite.blueOffset == 30 && Math.abs(int(pixel >>> 24) - 128) <= 1 && Math.abs(int((pixel >>> 16) & 255) - 73) <= 2 &&
                Math.abs(int((pixel >>> 8) & 255) - 59) <= 2 && Math.abs(int(pixel & 255) - 62) <= 2,
                composite.toString() + " / " + child.transform.colorTransform.toString() + " / " + pixel.toString(16));
            return composite.toString() + " / " + pixel.toString(16);
        }
