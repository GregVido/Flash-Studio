        private function addStorageJobs():void
        {
            addProbe(1, "shared-mutations", "Stockage local partagé", "Identité, mise à jour, suppression et vidage", sharedMutationsProbe);
            addProbe(1, "shared-encoding", "Encodage du stockage", "Taille sur disque, AMF0 et AMF3", sharedEncodingProbe);
            addProbe(1, "shared-scope", "Portée du stockage", "Séparation par chemin et refus d’un chemin étranger au film", sharedScopeProbe);
            addProbe(1, "shared-persist", "Persistance du graphe AMF", "Objet cyclique, références partagées, date et données binaires", sharedPersistProbe);
        }

        private function sharedMutationsProbe():String
        {
            var store:SharedObject = SharedObject.getLocal("StudioLabLocalMutations");
            var same:SharedObject = SharedObject.getLocal("StudioLabLocalMutations");
            store.clear();
            try
            {
                check(store === same && store is EventDispatcher && store.size == 0, "Identité, héritage ou taille initiale incorrects · " + store.size);
                store.setProperty("message", "été");
                store.setProperty("count", 0);
                store.setProperty("tree", {level:1});
                same.data.tree.level = 2;
                store.setDirty("tree");
                store.setProperty("message", null);
                check(same.data.hasOwnProperty("message") && same.data.message === null &&
                    same.data.hasOwnProperty("count") && same.data.count == 0 &&
                    same.data.tree.level == 2 && store.size > 0 && store.flush() == SharedObjectFlushStatus.FLUSHED,
                    "Les mutations ou la sauvegarde locale ne sont pas visibles · " + same.data.message + "," + same.data.hasOwnProperty("message"));
                delete store.data.message;
                check(!same.data.hasOwnProperty("message"), "La suppression du champ n’est pas visible");
                store.clear();
                check(!same.data.hasOwnProperty("tree") && same.size == 0, "Le vidage ne remet pas l’objet à zéro");
            }
            finally { store.clear(); }
            return "Référence commune, champs modifiés puis supprimés et fichier vidé";
        }

        private function sharedEncodingProbe():String
        {
            var previous:uint = SharedObject.defaultObjectEncoding;
            var amf0:SharedObject;
            var amf3:SharedObject;
            var oldSize:uint;
            var newSize:uint;
            try
            {
                SharedObject.defaultObjectEncoding = ObjectEncoding.AMF0;
                amf0 = SharedObject.getLocal("StudioLabAmfZero");
                SharedObject.defaultObjectEncoding = ObjectEncoding.AMF3;
                amf3 = SharedObject.getLocal("StudioLabAmfNext");
                amf0.clear();
                amf3.clear();
                check(amf0.objectEncoding == 0 && amf3.objectEncoding == 3, "Valeurs d’encodage par défaut incorrectes · " + amf0.objectEncoding + "," + amf3.objectEncoding);
                amf0.setProperty("score", 8);
                amf3.setProperty("score", 8);
                oldSize = amf0.size;
                newSize = amf3.size;
                check(oldSize == 55 && newSize == 47 && amf0.flush() == "flushed" && amf3.flush() == "flushed",
                    "Taille ou sauvegarde du fichier partagé · " + oldSize + "," + newSize);
            }
            finally
            {
                if (amf0) amf0.clear();
                if (amf3) amf3.clear();
                SharedObject.defaultObjectEncoding = previous;
            }
            return "Taille sérialisée · AMF0 " + oldSize + " octets · AMF3 " + newSize + " octets";
        }

        private function sharedScopeProbe():String
        {
            var byMovie:SharedObject = SharedObject.getLocal("StudioLabScopedLocal");
            var byOrigin:SharedObject = SharedObject.getLocal("StudioLabScopedLocal", "/");
            try
            {
                byMovie.setProperty("slot", "film");
                byOrigin.setProperty("slot", "racine");
                var invalid:Boolean = false;
                try { SharedObject.getLocal("StudioLabScopedLocal", "/StudioLabUnrelatedPath"); }
                catch (error:Error) { invalid = true; }
                var secureRejected:Boolean = loaderInfo.url.indexOf("https:") == 0;
                if (!secureRejected)
                {
                    try { SharedObject.getLocal("StudioLabSecure", null, true); }
                    catch (error:Error) { secureRejected = error.errorID == 2134; }
                }
                check(byMovie !== byOrigin && byMovie.data.slot == "film" && byOrigin.data.slot == "racine" && invalid && secureRejected,
                    "Isolation ou validation du chemin local incorrecte");
            }
            finally { byMovie.clear(); byOrigin.clear(); }
            return "Deux portées indépendantes pour un même nom, chemin étranger refusé";
        }

        private function sharedPersistProbe():String
        {
            var store:SharedObject = SharedObject.getLocal("StudioLabPersistGraph");
            var restored:Boolean = store.data.graph != null;
            if (!restored)
            {
                var binary:ByteArray = new ByteArray();
                binary.writeUnsignedInt(0x10203040);
                var node:Object = {accent:"été", binary:binary, date:new Date(946684800000)};
                node.self = node;
                store.setProperty("graph", node);
                store.setProperty("alias", node);
            }
            var graph:Object = store.data.graph;
            var bytes:ByteArray = graph.binary as ByteArray;
            bytes.position = 0;
            check(graph === store.data.alias && graph.self === graph && graph.date is Date && graph.date.time == 946684800000 &&
                graph.accent == "été" && bytes.readUnsignedInt() == 0x10203040 && store.flush() == "flushed",
                "Le graphe partagé ou les données binaires sont altérés");
            return (restored ? "Graphe relu" : "Graphe créé") + " · références, date UTC, accents et quatre octets conservés";
        }
