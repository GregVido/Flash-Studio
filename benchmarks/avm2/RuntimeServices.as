        private function addRuntimeJobs():void
        {
            addProbe(1, "runtime-atomic", "ByteArray · accès atomique", "Comparaison, échange et conservation de la position", atomicProbe);
            addProbe(1, "runtime-encoding", "Encodage par défaut", "Isolation entre les tableaux existants et les suivants", encodingDefaultProbe);
            addProbe(1, "runtime-share", "Octets partagés", "Conservation du contenu et de la position lors du partage", shareableProbe);
            addProbe(1, "runtime-notify", "Notifications XML", "Observation des modifications d’un descendant et désinscription", xmlNotifyProbe);
            addProbe(1, "runtime-amf", "AMF3 · objet externe", "Alias, contrat de lecture et références répétées", externalRecordProbe);
            addProbe(1, "runtime-timer", "Cycle de vie du minuteur", "Démarrage, reconfiguration et remise à zéro", timerStateProbe);
            addProbe(1, "runtime-xml", "XML · espaces de noms", "Renommage et propagation aux vues existantes", namespaceEditProbe);
            addProbe(1, "runtime-actions", "Automatisation", "Coordonnées, molette et code clavier", automationProbe);
            addProbe(1, "runtime-capture", "Événement de capture", "Copie de l’URL et de la somme sans l’horodatage de la source", captureEventProbe);
            addProbe(1, "runtime-print", "Options d’impression", "Choix du mode bitmap sans ouvrir le dialogue", printOptionsProbe);
            addProbe(1, "runtime-error", "Erreurs de droits", "Message et deux niveaux d’identifiants", managerErrorProbe);
        }

        private function atomicProbe():String
        {
            var bytes:ByteArray = new ByteArray();
            bytes.endian = Endian.LITTLE_ENDIAN;
            bytes.writeInt(318);
            var prior:int = bytes.atomicCompareAndSwapIntAt(0, 318, -77);
            check(prior == 318 && bytes.position == 4, "Valeur précédente ou position incorrecte");
            check(bytes.atomicCompareAndSwapIntAt(0, 318, 7) == -77, "Échec de comparaison ignoré");
            check(bytes.atomicCompareAndSwapLength(9, 2) == 4 && bytes.length == 4, "Longueur modifiée sans accord");
            check(bytes.atomicCompareAndSwapLength(4, 8) == 4 && bytes.length == 8, "Échange de longueur incorrect");
            bytes.position = 0;
            check(bytes.readInt() == -77 && bytes.readInt() == 0, "Extension ou contenu incorrect");
            return "318 → −77 · 4 → 8 octets";
        }

        private function shareableProbe():String
        {
            var bytes:ByteArray = new ByteArray();
            bytes.writeInt(923);
            var disabled:Boolean = false;
            try
            {
                check(!bytes.shareable, "Le partage doit être désactivé au départ");
                bytes.shareable = true;
                check(bytes.shareable, "Activation du partage ignorée");
            }
            catch (reason:ArgumentError)
            {
                // Flash Player 30+ explicitly rejects sharing. Never accept a silent no-op.
                check(reason.errorID == 3806, "Refus inattendu · " + reason.errorID);
                disabled = true;
            }
            check(bytes.position == 4 && bytes.length == 4, "Position ou longueur altérée");
            bytes.position = 0;
            check(bytes.readInt() == 923, "Perte du contenu");
            return disabled ? "Refus #3806 · contenu intact" : "Partage activé · contenu intact";
        }

        private var changesObserved:int = 0;
        private function xmlChange(current:*, command:String, target:*, value:*, detail:*):void
        {
            if (command == "nodeAdded") changesObserved++;
        }

        private function xmlNotifyProbe():String
        {
            var root:XML = new XML("<root><leaf/></root>");
            var item:XML = root.child("leaf")[0];
            changesObserved = 0;
            root.setNotification(xmlChange);
            check(root.notification() != null, "Fonction absente");
            item.appendChild(new XML("<first/>"));
            root.setNotification(null);
            check(changesObserved == 1, "Notification absente ou répétée");
            item.appendChild(new XML("<second/>"));
            check(changesObserved == 1, "Notification après désinscription");
            return "Une notification pour deux ajouts";
        }

        private function encodingDefaultProbe():String
        {
            var source:Class = ByteArray;
            var initial:uint = source.defaultObjectEncoding;
            var old:ByteArray = new ByteArray();
            source.defaultObjectEncoding = ObjectEncoding.AMF0;
            var next:ByteArray = new ByteArray();
            source.defaultObjectEncoding = initial;
            check(old.objectEncoding == initial && next.objectEncoding == 0, "Encodage partagé entre instances");
            return "AMF0 et AMF3 isolés";
        }

        private function externalRecordProbe():String
        {
            registerClassAlias("lab:record", ExternalRecord);
            check(getClassByAlias("lab:record") === ExternalRecord, "Alias non résolu");
            var item:ExternalRecord = new ExternalRecord();
            item.number = -1234;
            item.label = "élément";
            var bytes:ByteArray = new ByteArray();
            bytes.writeObject([item, item]);
            bytes.position = 0;
            var list:Array = bytes.readObject() as Array;
            check(list[0] is IExternalizable && list[0] === list[1], "Référence externe perdue");
            check(list[0].number == -1234 && list[0].label == "élément" && bytes.bytesAvailable == 0, "Charge utile AMF3 incorrecte");
            return "Référence conservée · " + bytes.length + " octets";
        }

        private function timerStateProbe():String
        {
            var clock:Timer = new Timer(250, 4);
            clock.start();
            clock.delay = 500;
            clock.repeatCount = 3;
            var active:Boolean = clock.running;
            clock.stop();
            clock.reset();
            check(active && !clock.running && clock.currentCount == 0 && clock.delay == 500 && clock.repeatCount == 3, "Minuteur incohérent");
            return "500 ms · 3 répétitions";
        }

        private function namespaceEditProbe():String
        {
            var root:XML = new XML("<root><leaf>abc</leaf></root>");
            var link:XMLList = root.child("leaf");
            var item:XML = link[0];
            var ns:Namespace = new Namespace("a", "urn:measure");
            root.addNamespace(ns);
            link.setLocalName("changed");
            item.setNamespace(ns);
            check(item.localName() == "changed" && item.name().uri == "urn:measure", "Nom qualifié incorrect");
            link.setName(new QName("", "ready"));
            root.removeNamespace(ns);
            check(root.child("ready").toString() == "abc" && item.localName() == "ready", "Alias XML désynchronisé");
            return "leaf → a:changed → ready";
        }

        private function automationProbe():String
        {
            var key:KeyboardAutomationAction = new KeyboardAutomationAction("keyDown", 65);
            var mouse:MouseAutomationAction = new MouseAutomationAction("mouseWheel", 11.5, 6, -2);
            key.keyCode = 66;
            mouse.stageY = 9;
            check(key.type == "keyDown" && key.keyCode == 66 && mouse.type == "mouseWheel" &&
                mouse.stageX == 11.5 && mouse.stageY == 9 && mouse.delta == -2, "Action modifiée");
            return "B · (11,5 / 9) · −2";
        }

        private function captureEventProbe():String
        {
            var event:StageCaptureEvent = new StageCaptureEvent("capture", true, true, "sample.png", 123, 80.5);
            var copy:StageCaptureEvent = event.clone() as StageCaptureEvent;
            check(copy !== event && copy.url == "sample.png" && copy.checksum == 123 && copy.bubbles && copy.cancelable, "Copie incomplète");
            check(event.pts == 80.5 && copy.pts == 0 && copy.toString().indexOf("StageCaptureEvent") >= 0, "Horodatage ou classe de la copie");
            return "sample.png · 123 · 80,5 → 0";
        }

        private function printOptionsProbe():String
        {
            var options:PrintJobOptions = new PrintJobOptions(true);
            check(options.printAsBitmap, "Option du constructeur ignorée");
            options.printAsBitmap = false;
            check(!options.printAsBitmap, "Option non modifiable");
            return "Bitmap activé puis désactivé";
        }

        private function managerErrorProbe():String
        {
            var error:DRMManagerError = new DRMManagerError("sample", 123, 45);
            check(error.errorID == 123 && error.subErrorID == 45 && error.message == "sample", "Mauvais code d’erreur");
            check(error.toString() == "DRMManagerError: 'sample', error ID:'123', subErrorID:'45'", "Description incorrecte");
            return error.toString();
        }
