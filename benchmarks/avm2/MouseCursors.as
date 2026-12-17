        private function addMouseCursorJobs():void
        {
            addProbe(2, "input-cursor-data", "Trames de curseur", "Cadence, point chaud et références bitmap", mouseCursorDataProbe);
            addProbe(2, "input-native-cursors", "Curseurs natifs et personnalisés", "Sélection, désenregistrement et erreurs Flash", mouseCursorProbe);
        }

        private function mouseCursorDataProbe():String
        {
            var value:MouseCursorData = new MouseCursorData();
            check(value.data == null && value.frameRate == 0 && value.hotSpot.equals(new Point()), "Valeurs initiales de curseur");
            var frames:Vector.<BitmapData> = new Vector.<BitmapData>();
            var pixels:BitmapData = new BitmapData(12, 12, true, 0xFF2468AC);
            frames.push(pixels);
            value.data = frames;
            var spot:Point = new Point(2, 3);
            value.hotSpot = spot;
            value.frameRate = 12.5;
            spot.x = 8;
            var snapshot:Point = value.hotSpot;
            snapshot.y = 7;
            check(value.data === frames && value.data[0] === pixels && value.frameRate == 12.5 &&
                value.hotSpot.equals(new Point(2, 3)), "Copie du point chaud, référence des trames ou cadence");
            value.frameRate = -4;
            var rejected:int = 0;
            try { value.hotSpot = null; } catch (error:Error) { rejected = error.errorID; }
            pixels.dispose();
            check(value.frameRate == 0 && rejected == 2007, "Valeurs hors limites de MouseCursorData");
            return "Trames conservées, point chaud copié et cadence négative ramenée à zéro";
        }

        private function mouseCursorProbe():String
        {
            var saved:String = Mouse.cursor;
            var name:String = "studioLabCursor";
            var data:MouseCursorData = new MouseCursorData();
            var frames:Vector.<BitmapData> = new Vector.<BitmapData>();
            frames.push(new BitmapData(12, 12, true, 0xFF2468AC));
            frames.push(new BitmapData(16, 16, true, 0xFF6538AA));
            data.data = frames;
            data.frameRate = 12;
            cleanup = function():void
            {
                Mouse.unregisterCursor(name);
                Mouse.cursor = saved;
                for each (var frame:BitmapData in frames) frame.dispose();
            };
            Mouse.cursor = MouseCursor.IBEAM;
            check(Mouse.cursor == "ibeam" && typeof Mouse.supportsCursor == "boolean" &&
                typeof Mouse.supportsNativeCursor == "boolean", "Curseur prédéfini et capacités");
            Mouse.registerCursor(name, data);
            Mouse.cursor = name;
            check(Mouse.cursor == name, "Activation du curseur personnalisé");
            Mouse.unregisterCursor(name);
            var invalid:int = 0;
            try { Mouse.cursor = name; } catch (error:Error) { invalid = error.errorID; }
            check(Mouse.cursor == MouseCursor.AUTO && invalid == 2008, "Désenregistrement et repli");
            var large:BitmapData = new BitmapData(40, 40);
            frames.push(large);
            var rejected:int = 0;
            try { Mouse.registerCursor(name, data); }
            catch (oversize:Error) { rejected = oversize.errorID; }
            check(rejected == 2004, "Un bitmap de plus de 32 pixels a été accepté");
            return "Curseurs prédéfinis, trames animées enregistrées, retour à auto et erreurs 2004 et 2008";
        }
