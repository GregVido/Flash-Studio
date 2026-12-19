        private function addEventJobs():void
        {
            addProbe(2, "event-mouse", "Événement souris", "Touches, coordonnées locales et scène, annulation et copie", mouseEventProbe);
            addProbe(2, "event-key-focus", "Clavier et focus", "Codes de touche, localisation et objet lié", keyFocusEventProbe);
            addProbe(2, "event-families", "Héritage des événements", "Plein écran, données texte et identifiants d’erreur", eventFamiliesProbe);
            addProbe(2, "event-data", "Événements de flux et synchronisation", "Données, références conservées et propriétés modifiables", eventDataProbe);
            addProbe(2, "event-clone-catalog", "Clonage du catalogue", "Copie et héritage des événements du SDK", eventCatalogCloneProbe);
            addProbe(2, "event-buffer-clone", "Copie des événements de calcul", "Références des pixels et des octets, propriétés indépendantes", eventBufferCloneProbe);
            addProbe(2, "event-av-state", "État de lecture et vidéo", "Valeur typée, champs constants et copie héritée", eventPlaybackProbe);
            addProbe(2, "event-status-copy", "État et erreurs de licence", "Texte, code, sous-code et indicateur local", eventStatusCopyProbe);
            addProbe(2, "event-touch-gesture", "Tactile et gestes", "Contact, pression et transformation", touchGestureEventProbe);
            addProbe(2, "event-geolocation", "Données de localisation", "Latitude, longitude et deux axes de précision", geolocationEventProbe, false, true);
            addProbe(2, "event-redispatch", "Redistribution d’un événement", "Cibles indépendantes, copie, propagation et affichage", redispatchEventProbe);
            addProbe(2, "event-stage-render", "Invalidation de la scène", "Deux demandes produisent un seul événement RENDER", stageRenderEventProbe, true, true, 2500);
            addProbe(2, "event-uncaught", "Erreur de gestionnaire", "Annoncer et annuler une vraie erreur asynchrone", uncaughtEventProbe, true, false, 2500);
            addProbe(2, "loader-info", "Métadonnées du SWF", "Dimensions nominales, version, cadence et contenu du lecteur", swfLoaderInfoProbe);
        }

        private function mouseEventProbe():String
        {
            var container:Sprite = new Sprite();
            var target:Sprite = new Sprite();
            container.x = 10;
            container.y = 6;
            target.x = 25;
            target.y = 30;
            container.addChild(target);
            addChild(container);
            var received:MouseEvent;
            container.addEventListener(MouseEvent.MOUSE_DOWN, function(event:MouseEvent):void
            {
                received = event;
                event.preventDefault();
            });
            var original:MouseEvent = new MouseEvent(MouseEvent.MOUSE_DOWN, true, true, 3, 7, null, true, false, true, true, 2);
            var accepted:Boolean = target.dispatchEvent(original);
            var copy:MouseEvent = original.clone() as MouseEvent;
            removeChild(container);
            check(!accepted && received == original && original.isDefaultPrevented() && !copy.isDefaultPrevented(),
                "L’annulation, la remontée ou la copie de l’événement souris est incorrecte");
            check(original.stageX == 38 && original.stageY == 43 && copy.type == MouseEvent.MOUSE_DOWN &&
                copy.localX == 3 && copy.localY == 7 && copy.delta == 2 && copy.buttonDown && copy.ctrlKey && copy.shiftKey,
                "Coordonnées ou champs de l’événement souris incorrects · " + original.stageX + "," + original.stageY +
                " · " + copy.formatToString("MouseEvent", "type", "localX", "localY", "delta", "buttonDown", "ctrlKey", "shiftKey"));
            return "Coordonnées locales (3,7), scène (38,43), boutons et touches vérifiés";
        }

        private function keyFocusEventProbe():String
        {
            var key:KeyboardEvent = new KeyboardEvent(KeyboardEvent.KEY_DOWN, true, true, 65, 65, 2, true, false, true);
            var target:Sprite = new Sprite();
            var focus:FocusEvent = new FocusEvent(FocusEvent.FOCUS_IN, true, false, target, true, 9);
            var keyCopy:KeyboardEvent = key.clone() as KeyboardEvent;
            var focusCopy:FocusEvent = focus.clone() as FocusEvent;
            key.charCode = 66;
            focus.relatedObject = null;
            check(keyCopy.charCode == 65 && keyCopy.keyLocation == 2 && keyCopy.keyCode == 65 &&
                keyCopy.ctrlKey && keyCopy.shiftKey && key.charCode == 66 &&
                focusCopy.relatedObject == target && focusCopy.shiftKey && focusCopy.keyCode == 9,
                "Clonage clavier, emplacement ou focus incorrect");
            return "Touche A localisée et prochain objet de focus conservé";
        }

        private function eventFamiliesProbe():String
        {
            var full:FullScreenEvent = new FullScreenEvent(FullScreenEvent.FULL_SCREEN, false, false, true, true);
            var failure:IOErrorEvent = new IOErrorEvent(IOErrorEvent.IO_ERROR, false, true, "lecture", 2032);
            var data:DataEvent = new DataEvent(DataEvent.DATA, false, false, "début");
            var errorCopy:IOErrorEvent = failure.clone() as IOErrorEvent;
            var fullCopy:FullScreenEvent = full.clone() as FullScreenEvent;
            data.data = "suite";
            check(full is ActivityEvent && fullCopy.fullScreen && fullCopy.interactive &&
                failure is TextEvent && errorCopy.errorID == 2032 && errorCopy.text == "lecture" &&
                getQualifiedClassName(errorCopy) == "flash.events::IOErrorEvent" && data.data == "suite",
                "Héritage, identifiant d’erreur ou données texte incorrects");
            return "FullScreenEvent et IOErrorEvent conservent leurs données et leur type natif";
        }

        private function eventDataProbe():String
        {
            var changes:Array = [{code:"change", name:"score"}];
            var sync:SyncEvent = new SyncEvent(SyncEvent.SYNC, false, false, changes);
            var pending:OutputProgressEvent = new OutputProgressEvent(OutputProgressEvent.OUTPUT_PROGRESS, false, false, 32, 96);
            var network:NetDataEvent = new NetDataEvent(NetDataEvent.MEDIA_TYPE_DATA, false, false, 2.5, changes[0]);
            var progressCopy:OutputProgressEvent = pending.clone() as OutputProgressEvent;
            var syncCopy:SyncEvent = sync.clone() as SyncEvent;
            var packet:NetDataEvent = network.clone() as NetDataEvent;
            pending.bytesPending = 8;
            check(syncCopy.changeList[0].name == "score" && packet.timestamp == 2.5 && packet.info.name == "score" &&
                progressCopy.bytesPending == 32 && progressCopy.bytesTotal == 96 && pending.bytesPending == 8,
                "La synchronisation, les données réseau ou la progression ont changé à la copie");
            return "Données reçues, progression 32/96 et timestamp 2,5 vérifiés";
        }

        private function eventBufferCloneProbe():String
        {
            var pixels:BitmapData = new BitmapData(2, 1, true, 0);
            var bytes:ByteArray = new ByteArray();
            var original:ShaderEvent = new ShaderEvent("complete", true, false, pixels, bytes);
            var copy:ShaderEvent = original.clone() as ShaderEvent;
            original.bitmapData = null;
            original.byteArray = null;
            bytes.writeByte(5);
            check(copy != original && copy.bubbles && copy.bitmapData === pixels &&
                copy.byteArray === bytes && copy.byteArray.length == 1, "Tampons perdus à la copie");
            pixels.dispose();
            var gesture:TransformGestureEvent = new TransformGestureEvent("gesturePan");
            gesture.velocity = 3.4;
            var reset:TransformGestureEvent = gesture.clone() as TransformGestureEvent;
            check(gesture.velocity == 3.4 && isNaN(reset.velocity), "Vitesse transitoire recopiée");
            return "Tampons partagés, propriétés indépendantes et vitesse réinitialisée";
        }

        private function eventPlaybackProbe():String
        {
            var dictionary:Dictionary = new Dictionary();
            var packet:AVDictionaryDataEvent = new AVDictionaryDataEvent("packet", true, true, dictionary, 38.5);
            var state:AVPlayStateEvent = new AVPlayStateEvent("play", false, false, 2);
            var availability:StageVideoAvailabilityEvent = new StageVideoAvailabilityEvent("video", false, false, "unavailable");
            var copy:Event = packet.clone();
            check(packet.time == 38.5 && packet.dictionary === dictionary && state.playState.state == 2 &&
                new AVPlayState(42).state == 42 && availability.driver == null && availability.reason == null,
                "Valeurs audio ou vidéo incorrectes");
            check(getQualifiedClassName(copy) == "flash.events::Event" && copy.type == "packet" &&
                copy.bubbles && copy.cancelable && !("dictionary" in copy) &&
                new EventDispatcher(this).toString() == "[object EventDispatcher]", "Copie de base incorrecte");
            return "Horodatage, état, pilote et classe de la copie vérifiés";
        }

        private function eventStatusCopyProbe():String
        {
            var source:DRMErrorEvent = new DRMErrorEvent("drmError", false, false, "test", 1001, 15, null, true, false);
            var failure:DRMErrorEvent = source.clone() as DRMErrorEvent;
            var status:DRMStatusEvent = new DRMStatusEvent("drmStatus", false, false, null, null, true);
            var copy:DRMStatusEvent = status.clone() as DRMStatusEvent;
            status.isLocal = false;
            check(failure.errorID == 1001 && failure.subErrorID == 15 && failure.text == "test" &&
                failure.contentData == null && copy.contentData == null && copy.isLocal && !status.isLocal,
                "Données d’erreur ou état local incorrects");
            var missing:int = 0;
            var empty:int = 0;
            try { new DRMMetadataEvent("metadata", false, false, null); }
            catch (noData:ArgumentError) { missing = noData.errorID; }
            try { new DRMMetadataEvent("metadata", false, false, new ByteArray()); }
            catch (noBytes:ArgumentError) { empty = noBytes.errorID; }
            check(missing == 2004 && empty == 3314, "Métadonnées absentes ou vides acceptées");
            return "Codes 1001 et 15 et copie indépendante du statut local";
        }

        private function touchGestureEventProbe():String
        {
            var touch:TouchEvent = new TouchEvent(TouchEvent.TOUCH_BEGIN, true, true, 17, true, 3, 4, 10, 11, 0.5);
            var motion:TransformGestureEvent = new TransformGestureEvent(TransformGestureEvent.GESTURE_ZOOM,
                true, false, GesturePhase.UPDATE, 9, 8, 2, 3, 4, 5, 6);
            var contact:TouchEvent = touch.clone() as TouchEvent;
            var gesture:TransformGestureEvent = motion.clone() as TransformGestureEvent;
            check(contact.touchPointID == 17 && contact.isPrimaryTouchPoint && contact.pressure == 0.5 &&
                contact.localY == 4 && contact.sizeX == 10 && gesture is GestureEvent && gesture.phase == GesturePhase.UPDATE &&
                gesture.scaleY == 3 && gesture.rotation == 4 && gesture.offsetY == 6,
                "Les données tactiles ou géométriques ont changé");
            return "Contact 17, pression 0,5, zoom et rotation conservés";
        }

        private function geolocationEventProbe():void
        {
            var eventType:Class;
            try { eventType = getDefinitionByName("flash.events.GeolocationEvent") as Class; }
            catch (error:ReferenceError)
            {
                finish("skip", "Type GeolocationEvent indisponible dans ce lecteur.");
                return;
            }
            var event:Object = new eventType("update", false, false, 48, 2, 50, 8, 9);
            var copy:Object = event.clone();
            check(copy.latitude == 48 && copy.longitude == 2 && copy.altitude == 50 &&
                copy.horizontalAccuracy == 8 && copy.verticalAccuracy == 9, "Position et précision de la copie incorrectes");
            finish("pass", "Position (48,2) et précisions 8 m et 9 m conservées");
        }

        private function redispatchEventProbe():String
        {
            var first:EventDispatcher = new EventDispatcher();
            var second:EventDispatcher = new EventDispatcher();
            var record:Object = {};
            first.addEventListener("captureProbe", function(event:Event):void { record.first = event; });
            second.addEventListener("captureProbe", function(event:Event):void { record.second = event; });
            var original:Event = new Event("captureProbe", false, true);
            first.dispatchEvent(original);
            second.dispatchEvent(original);
            var message:String = original.formatToString("Probe", "type", "cancelable");
            check(record.first == original && record.second != original && record.second.target == second &&
                original.target == first && message.indexOf("type=\"captureProbe\"") >= 0 &&
                message.indexOf("cancelable=true") >= 0, "La redistribution doit conserver la première cible");
            return "Deux objets distincts avec leurs cibles d’origine";
        }

        private function stageRenderEventProbe():void
        {
            var target:Sprite = new Sprite();
            target.x = 244;
            target.y = 610;
            target.graphics.beginFill(0x53E8CE);
            target.graphics.drawRect(0, 0, 6, 6);
            target.graphics.endFill();
            var count:int = 0;
            var onRender:Function = function(event:Event):void
            {
                if (event.target != target || event.currentTarget != target || event.bubbles)
                {
                    finish("fail", "Cible ou propagation incorrecte pour RENDER.");
                    return;
                }
                count++;
            };
            addChild(target);
            target.addEventListener(Event.RENDER, onRender);
            cleanup = function():void { target.removeEventListener(Event.RENDER, onRender); removeChild(target); };
            stage.invalidate();
            stage.invalidate();
            check(count == 0, "RENDER doit attendre l’actualisation de la scène");
            defer(function():void
            {
                if (count == 0) finish("skip", "Le lecteur n’a émis aucun événement RENDER pendant la mesure.");
                else finish(count == 1 ? "pass" : "fail", "Événements RENDER reçus · " + count);
            }, 250);
        }

        private function uncaughtEventProbe():void
        {
            var info:UncaughtErrorEvents = loaderInfo.uncaughtErrorEvents;
            var onError:Function = function(event:UncaughtErrorEvent):void
            {
                event.preventDefault();
                var failure:Error = event.error as Error;
                var ok:Boolean = event.isDefaultPrevented() && failure != null && failure.message == "lab-event-error";
                finish(ok ? "pass" : "fail", "Objet Error reçu et comportement par défaut annulé");
            };
            info.addEventListener(UncaughtErrorEvent.UNCAUGHT_ERROR, onError);
            cleanup = function():void { info.removeEventListener(UncaughtErrorEvent.UNCAUGHT_ERROR, onError); };
            defer(throwTestEventError, 1);
        }

        private function throwTestEventError():void { throw new Error("lab-event-error"); }

        private function swfLoaderInfoProbe():String
        {
            var info:LoaderInfo = loaderInfo;
            check(info is EventDispatcher && info.loader == null && info.content == this &&
                info.width == 1120 && info.height == 700 && info.frameRate == 60 &&
                info.actionScriptVersion == 3 && info.swfVersion >= 9 &&
                info.applicationDomain != null && info.contentType == "application/x-shockwave-flash",
                "Métadonnées nominales du SWF incorrectes");
            return "SWF AS3 de 1 120 × 700 px, 60 i/s et domaine associé";
        }
