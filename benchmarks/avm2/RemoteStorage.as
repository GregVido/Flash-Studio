        private function addRemoteStorageJobs():void
        {
            addProbe(5, "rtmp-shared0", "SharedObject distant · AMF0", "Abonnement, envoi, callback, mise à jour et suppression distante", remoteStorage0, true, false, 6500);
            addProbe(5, "rtmp-shared3", "SharedObject distant · AMF3", "Synchronisation, notification et réabonnement à un objet persistant", remoteStorage3, true, false, 6500);
        }

        private function remoteStorage0():void { remoteStorageProbe(ObjectEncoding.AMF0); }
        private function remoteStorage3():void { remoteStorageProbe(ObjectEncoding.AMF3); }

        private function remoteStorageProbe(encoding:uint):void
        {
            var uri:String = "rtmp://127.0.0.1:19352/lab";
            var name:String = "StudioLabSync" + encoding + "_" + uint(Math.random() * 0x7FFFFFFF);
            var transport:NetConnection = new NetConnection();
            var peer:NetConnection = new NetConnection();
            var store:SharedObject = SharedObject.getRemote(name, uri, true);
            var state:Object = {job:activeJob, store:store, transport:transport, peer:peer, name:name,
                phase:0, connections:0, callback:false, acknowledged:false, changed:false, removed:false};
            transport.objectEncoding = encoding;
            peer.objectEncoding = encoding;
            var readonly:Boolean = false;
            try { store.objectEncoding = encoding; }
            catch (error:ReferenceError) { readonly = true; }
            check(readonly, "L’encodage d’un objet distant doit venir de NetConnection");
            store.client = {labSharedEcho:function(value:String, number:uint):void
            {
                if (activeJob !== state.job) return;
                state.callback = value == "été partagé" && number == 48127;
                finishRemoteStorage(state);
            }};
            cleanup = function():void { store.close(); transport.close(); peer.close(); };
            var status:Function = function(event:NetStatusEvent):void
            {
                if (activeJob !== state.job) return;
                if (event.info.level == "error") finish("fail", "Connexion ou objet partagé · " + event.info.code);
                else if (event.info.code == "NetConnection.Connect.Success" && ++state.connections == 2)
                    store.connect(transport);
            };
            store.addEventListener(SyncEvent.SYNC, function(event:SyncEvent):void { remoteStorageSync(state, event); });
            store.addEventListener(NetStatusEvent.NET_STATUS, status);
            transport.addEventListener(NetStatusEvent.NET_STATUS, status);
            peer.addEventListener(NetStatusEvent.NET_STATUS, status);
            defer(function():void
            {
                if (activeJob === state.job)
                    finish("fail", "Synchronisation incomplète · " + [state.connections, state.phase, state.acknowledged,
                        state.callback, state.changed, state.removed].join(","));
            }, 5500);
            transport.connect(uri);
            peer.connect(uri);
        }

        private function remoteStorageSync(state:Object, event:SyncEvent):void
        {
            if (activeJob !== state.job) return;
            var store:SharedObject = state.store;
            if (state.phase == 0)
            {
                state.phase = 1;
                store.setProperty("score", 48127);
                return;
            }
            if (state.phase == 2)
            {
                if (store.data.score != 48127 || store.data.held != "repris" || store.data.hasOwnProperty("transient"))
                    finish("fail", "La réouverture n’a pas restauré les données du serveur");
                else
                    finish("pass", "Abonnement, acquittement, callback, modification, suppression et réouverture vérifiés");
                return;
            }
            for each (var change:Object in event.changeList)
            {
                if (change.code == "success" && change.name == "score" && !state.acknowledged)
                {
                    state.acknowledged = true;
                    store.send("labSharedEcho", "été partagé", 48127);
                    state.peer.call("lab.sharedPeer", new Responder(function(result:Object):void
                    {
                        if (activeJob === state.job && result !== true) finish("fail", "Le second client ne voit pas la mise à jour");
                    }, function(error:Object):void
                    {
                        if (activeJob === state.job) finish("fail", "Le second client a échoué · " + error.description);
                    }), state.name);
                }
                if (change.code == "change" && change.name == "transient" && store.data.transient == "échange")
                    state.changed = true;
                if (change.code == "delete" && change.name == "transient" && !store.data.hasOwnProperty("transient"))
                    state.removed = true;
            }
            finishRemoteStorage(state);
        }

        private function finishRemoteStorage(state:Object):void
        {
            if (state.phase != 1 || !state.acknowledged || !state.callback || !state.changed || !state.removed) return;
            state.phase = 3;
            state.store.close();
            state.transport.close();
            state.peer.call("lab.sharedReopen", new Responder(function(result:Object):void
            {
                if (activeJob !== state.job) return;
                if (result !== true)
                {
                    finish("fail", "Le serveur n’a pas conservé l’objet après désabonnement");
                    return;
                }
                state.phase = 2;
                state.store.connect(state.peer);
            }, function(error:Object):void
            {
                if (activeJob === state.job) finish("fail", "Réabonnement refusé · " + error.description);
            }), state.name);
        }
