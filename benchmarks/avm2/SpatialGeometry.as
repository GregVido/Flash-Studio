        private function addSpatialGeometryJobs():void
        {
            addProbe(3, "geometry-3d-point-at", "Orientation vers une cible", "Base 3D, arguments facultatifs et cas dégénérés", geometryPointAt);
            addProbe(3, "geometry-3d-point-towards", "Interpolation orientée", "Orientation et position intermédiaires", geometryPointTowards);
            addProbe(3, "geometry-3d-relative", "Repères 3D relatifs", "Composition d’objets imbriqués et changement de repère", geometryRelative3D);
            addProbe(3, "geometry-3d-bound-matrix", "Matrice 3D d’un objet", "Mutation de la matrice et pixels obtenus", geometryBoundMatrix3D);
            addProbe(3, "geometry-3d-vector-string", "Format des vecteurs", "Conversion d’un Vector3D et comparaison du format", geometryVectorString);
            addProbe(3, "geometry-display-projection", "Projection des objets d’affichage", "Projection perspective, retour sur le plan local et rotation Z", geometryDisplayProjection);
        }

        private function geometryDisplayProjection():String
        {
            var parentClip:Sprite = new Sprite();
            var child:Sprite = new Sprite();
            parentClip.x = 100;
            parentClip.y = 90;
            child.x = 50;
            child.y = 15;
            child.scaleX = 2;
            child.scaleY = 3;
            parentClip.addChild(child);
            var input:Vector3D = new Vector3D(20, 10, 0);
            var detached:Point = child.local3DToGlobal(input);
            check(detached != null && detached.x == 0 && detached.y == 0, "Projection d’un sprite 2D détaché");
            addChild(parentClip);
            try
            {
                var plane:Point = child.local3DToGlobal(input);
                var projected:Point = child.local3DToGlobal(new Vector3D(20, 10, 55, 7));
                check(plane.x == 190 && plane.y == 135 && Math.abs(projected.x - 208) < 0.3 &&
                    Math.abs(projected.y - 145.5) < 0.3, "Projection du plan et d’un point en profondeur");
                parentClip.z = 60;
                child.z = 90;
                parentClip.rotationY = 30;
                child.rotationX = 30;
                plane = child.local3DToGlobal(input);
                var local:Vector3D = child.globalToLocal3D(plane);
                check(Math.abs(plane.x - 260) < 0.35 && Math.abs(plane.y - 150.5) < 0.35 &&
                    Math.abs(local.x - 20) < 0.15 && Math.abs(local.y - 10) < 0.15 &&
                    local.z == 0 && local.w == 1, "Projection de deux transformations et trajet inverse");
                child.rotationZ = 450;
                plane = child.local3DToGlobal(input);
                local = child.globalToLocal3D(plane);
                check(child.rotation == 450 && child.rotationZ == 450 &&
                    Math.abs(local.x - 20) < 0.2 && Math.abs(local.y - 10) < 0.2, "Rotation Z et projection réversible");
                var refused:Boolean = false;
                try { child.globalToLocal3D(null); }
                catch (error:TypeError) { refused = error.errorID == 2007; }
                check(refused, "Point manquant refusé");
            }
            finally { removeChild(parentClip); }
            var removed:Point = child.local3DToGlobal(input);
            var origin:Vector3D = child.globalToLocal3D(new Point(120, 160));
            check(removed != null && removed.x == 0 && removed.y == 0 &&
                origin.x == 0 && origin.y == 0 && origin.z == 0 && origin.w == 1, "Projection d’un sprite 3D détaché");
            return "Coordonnées de scène et locales comparées sur des sprites imbriqués";
        }

        private function geometryRaw(matrix:Matrix3D):String
        {
            if (matrix == null) return "null";
            var result:Array = [];
            for each (var component:Number in matrix.rawData) result.push(Math.round(component * 10000) / 10000);
            return result.join(",");
        }

        private function geometryPointAt():String
        {
            var matrix:Matrix3D = new Matrix3D();
            matrix.appendScale(3, 5, 7);
            matrix.pointAt(new Vector3D(1, 2, 3), new Vector3D(4, 2, 7), new Vector3D(0, -1, 0));
            var explicit:String = geometryRaw(matrix);
            matrix.pointAt(new Vector3D(), Vector3D.Z_AXIS, new Vector3D(0, -1, 0));
            var coincident:String = geometryRaw(matrix);
            matrix.pointAt(new Vector3D(), Vector3D.Y_AXIS, Vector3D.Y_AXIS);
            var parallel:String = geometryRaw(matrix);
            matrix.identity();
            matrix.pointAt(Vector3D.Z_AXIS, Vector3D.Z_AXIS, new Vector3D(0, -1, 0));
            var forward:String = geometryRaw(matrix);
            matrix.identity();
            matrix.pointAt(Vector3D.X_AXIS, Vector3D.Z_AXIS, new Vector3D(0, -1, 0));
            var right:String = geometryRaw(matrix);
            matrix.identity();
            matrix.pointAt(new Vector3D(0, 0, 10), new Vector3D(0, 0, -1), Vector3D.Y_AXIS);
            var reversed:String = geometryRaw(matrix);
            matrix.identity();
            matrix.appendTranslation(4, 2, 6);
            matrix.pointAt(new Vector3D(4, 2, 16), Vector3D.Z_AXIS, new Vector3D(0, -1, 0));
            var translated:String = geometryRaw(matrix);
            matrix.identity();
            matrix.pointAt(Vector3D.Z_AXIS);
            var defaults:String = geometryRaw(matrix);
            check(explicit == "3.4729,1.297,2.1818,0,-0.3698,5.0023,-1.1095,0,0.3412,2.2697,5.7304,0,0,0,0,1" &&
                coincident == explicit && parallel == explicit && forward == "1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1" &&
                right == "0,0,-1,0,0,1,0,0,1,0,0,0,0,0,0,1" && reversed == "1,0,0,0,0,-1,0,0,0,0,-1,0,0,0,0,1" &&
                translated == "1,0,0,0,0,1,0,0,0,0,1,0,4,2,6,1" &&
                defaults == "1,0,0,0,0,0,1,0,0,-1,0,0,0,0,0,1",
                [explicit, coincident, parallel, forward, right, reversed, translated, defaults].join(" / "));
            return "Orientation, échelle et origine vérifiées, axes indéterminés conservés";
        }

        private function geometryPointTowards():String
        {
            var source:Matrix3D = new Matrix3D();
            source.appendTranslation(4, 2, 6);
            var origin:Vector3D = new Vector3D(10, 4, 8);
            var target:Vector3D = new Vector3D(14, 4, 8);
            var start:Matrix3D = Utils3D.pointTowards(0, source, origin, target, Vector3D.Y_AXIS);
            var middle:Matrix3D = Utils3D.pointTowards(0.5, source, origin, target, Vector3D.Y_AXIS);
            var last:Matrix3D = Utils3D.pointTowards(1, source, origin, target, Vector3D.Y_AXIS);
            var initial:String = "1,0,0,0,0,1,0,0,0,0,1,0,4,2,6,1";
            check(geometryRaw(source) == initial && geometryRaw(start) == initial && source !== start &&
                geometryRaw(middle) == "0.7787,-0.1618,0.6062,0,0.6239,0.0977,-0.7754,0,0.0663,0.982,0.1771,0,4,2,6,1" &&
                geometryRaw(last) == "0.5456,0.4534,0.7048,0,0.4954,-0.8528,0.1651,0,0.676,0.2591,-0.6899,0,4,2,6,1",
                [geometryRaw(source), geometryRaw(start), geometryRaw(middle), geometryRaw(last)].join(" / "));
            source.prependScale(2, 3, 5);
            var scaled:String = geometryRaw(source);
            var destination:Vector3D = new Vector3D(8, 4, 7);
            var below:String = geometryRaw(Utils3D.pointTowards(-0.5, source, destination));
            var half:String = geometryRaw(Utils3D.pointTowards(0.5, source, destination));
            var above:String = geometryRaw(Utils3D.pointTowards(1.5, source, destination));
            var unchanged:String = geometryRaw(Utils3D.pointTowards(1, source, source.position));
            check(geometryRaw(source) == scaled && unchanged == scaled && below == initial &&
                half == "0.7729,-0.1959,-0.6035,0,0.4575,0.8311,0.3163,0,0.4396,-0.5206,0.732,0,4,2,6,1" &&
                above == "0.2425,0,-0.9701,0,0.8729,0.4364,0.2182,0,0.4234,-0.8997,0.1059,0,4,2,6,1",
                [scaled, unchanged, below, half, above].join(" / "));
            source.identity();
            source.prependScale(2, 3, 5);
            source.appendRotation(38, new Vector3D(1, 2, -1));
            source.appendTranslation(4, -2, 9);
            var identity:Matrix3D = new Matrix3D();
            var before:Matrix3D = Matrix3D.interpolate(source, identity, -0.5);
            var between:Matrix3D = Matrix3D.interpolate(source, identity, 0.5);
            var after:Matrix3D = Matrix3D.interpolate(source, identity, 1.5);
            check(geometryRaw(before) == "0.7546,-0.0976,-0.6489,0,0.3665,0.883,0.2933,0,0.5443,-0.4591,0.702,0,4,-2,9,1" &&
                geometryRaw(between) == "0.9359,-0.0919,-0.3401,0,0.1621,0.9694,0.1842,0,0.3128,-0.2275,0.9222,0,2,-1,4.5,1" &&
                geometryRaw(after) == geometryRaw(identity),
                [geometryRaw(before), geometryRaw(between), geometryRaw(after)].join(" / "));
            return "Interpolation des rotations sans échelle, fraction bornée, orientation indéterminée sans effet";
        }

        private function geometryRelative3D():String
        {
            var container:Sprite = new Sprite();
            container.x = 8;
            container.y = 11;
            container.z = 30;
            var a:Sprite = new Sprite();
            a.x = 13;
            a.y = 19;
            a.z = 4;
            container.addChild(a);
            var b:Sprite = new Sprite();
            b.x = 5;
            b.y = 7;
            b.z = 2;
            container.addChild(b);
            var detached:String = geometryRaw(a.transform.getRelativeMatrix3D(b));
            var report:String;
            addChild(container);
            try
            {
                var sibling:String = geometryRaw(a.transform.getRelativeMatrix3D(b));
                var parent:String = geometryRaw(a.transform.getRelativeMatrix3D(container));
                var scene:String = geometryRaw(a.transform.getRelativeMatrix3D(stage));
                var rootMatrix:String = geometryRaw(a.transform.getRelativeMatrix3D(this));
                var mode:String = stage.scaleMode;
                stage.scaleMode = StageScaleMode.NO_SCALE;
                var unscaled:String = geometryRaw(a.transform.getRelativeMatrix3D(stage));
                stage.scaleMode = mode;
                var identical:String = geometryRaw(a.transform.getRelativeMatrix3D(a));
                var missing:String = "";
                try { missing = geometryRaw(a.transform.getRelativeMatrix3D(null)); }
                catch (error:Error) { missing = "Error #" + error.errorID; }
                var flat:Shape = new Shape();
                flat.x = 3;
                addChild(flat);
                var flatResult:String = geometryRaw(flat.transform.getRelativeMatrix3D(stage));
                removeChild(flat);
                container.addChild(flat);
                var flatChildResult:String = geometryRaw(flat.transform.getRelativeMatrix3D(stage));
                container.removeChild(flat);
                b.rotation = 90;
                var rotated:String = geometryRaw(a.transform.getRelativeMatrix3D(b));
                var identity:String = "1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1";
                check(detached == identity && identical == identity &&
                    sibling == "1,0,0,0,0,1,0,0,0,0,1,0,8,12,2,1" && parent == "1,0,0,0,0,1,0,0,0,0,1,0,13,19,4,1" &&
                    rootMatrix == "1,0,0,0,0,1,0,0,0,0,1,0,21,30,34,1" &&
                    scene == "0.2,0,0,0,0,0.2,0,0,0,0,1,0,4.2,6,34,1" && unscaled == scene &&
                    missing == "Error #2007" && flatResult == "null" && flatChildResult == "null" &&
                    rotated == "0,-1,0,0,1,0,0,0,0,0,1,0,12,-8,2,1",
                    [detached, sibling, parent, scene, identical, missing, flatResult, flatChildResult, rootMatrix, unscaled, rotated].join(" / "));
                report = "Translations relatives, rotation du repère cible et échelle de scène vérifiées";
            }
            finally { removeChild(container); }
            return report;
        }

        private function geometryVectorString():String
        {
            var value:Vector3D = new Vector3D(-1.5, 2, 0, 7);
            check(value.toString() == "Vector3D(-1.5, 2, 0)", value.toString());
            return value.toString();
        }

        private function geometryBoundMatrix3D():String
        {
            var container:Sprite = new Sprite();
            var shape:Shape = new Shape();
            shape.graphics.beginFill(0x2A8D67);
            shape.graphics.drawRect(0, 0, 8, 8);
            shape.graphics.endFill();
            container.addChild(shape);
            var matrix:Matrix3D = new Matrix3D();
            matrix.appendTranslation(4, 6, 0);
            shape.transform.matrix3D = matrix;
            var attached:Matrix3D = shape.transform.matrix3D;
            var reference:Boolean = attached === matrix;
            var other:Shape = new Shape();
            var shared:int = 0;
            try { other.transform.matrix3D = matrix; }
            catch (error:Error) { shared = error.errorID; }
            matrix.appendTranslation(6, 0, 0);
            attached.appendTranslation(0, 5, 0);
            var samples:BitmapData = new BitmapData(28, 26, true, 0);
            samples.draw(container);
            var atNew:uint = samples.getPixel32(14, 14), atOld:uint = samples.getPixel32(5, 7);
            samples.dispose();
            check(reference && geometryRaw(shape.transform.matrix3D) == "1,0,0,0,0,1,0,0,0,0,1,0,10,11,0,1" &&
                atNew == 0xFF2A8D67 && atOld == 0 && shared == 2189,
                [reference, geometryRaw(shape.transform.matrix3D), atNew.toString(16), atOld.toString(16), shared].join(" / "));
            return "Une mutation de la matrice déplace le dessin et la double affectation lève l’erreur 2189";
        }
