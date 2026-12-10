        private function addNetworkJobs():void
        {
            addProbe(5, "http", "HTTP · URLLoader", "GET et validation du contenu JSON", httpProbe, true, true, 4500);
            addProbe(5, "post", "HTTP · corps de requête", "POST d’un corps connu avec vérification de l’écho", postProbe, true, true, 4500);
            addProbe(5, "stream", "HTTP · URLStream", "Lecture d’un Type UInt réseau et de données binaires", streamProbe, true, true, 4500);
            addProbe(5, "loader", "HTTP · image externe", "Loader, événement COMPLETE et bitmap 8 × 8", loaderProbe, true, true, 4500);
            addProbe(5, "socket", "TCP · Socket", "Écho d’un message binaire auprès du service local", socketProbe, true, true, 5500);
            addProbe(5, "xmlsocket", "TCP · XMLSocket", "Trame XMLSocket et terminaison nulle", xmlSocketProbe, true, true, 5500);
            addProbe(5, "netconnection", "NetConnection local", "Connexion en mode local, sans serveur RTMP", netConnectionProbe, true, true);
            addProbe(5, "localconnection", "LocalConnection", "Échange entre deux connexions temporaires dans le lecteur", localConnectionProbe, true, true);
        }

        private function connectErrors(target:IEventDispatcher):void
        {
            var job:Object = activeJob;
            var connectionError:Function = function(event:ErrorEvent):void
            {
                if (activeJob === job)
                    finish("skip", "Accès local indisponible · " + event.text);
            };
            target.addEventListener(IOErrorEvent.IO_ERROR, connectionError);
            target.addEventListener(SecurityErrorEvent.SECURITY_ERROR, connectionError);
        }

        private function httpProbe():void
        {
            var loader:URLLoader = new URLLoader();
            connectErrors(loader);
            var job:Object = activeJob;
            loader.addEventListener(Event.COMPLETE, function(event:Event):void
            {
                if (activeJob !== job) return;
                attempt(function():void { checkHttp(loader); }, jobFailed);
            });
            cleanup = function():void { loader.close(); };
            loader.load(new URLRequest(NETWORK + "/probe.json"));
        }

        private function checkHttp(loader:URLLoader):void
        {
            var message:Object = JSON.parse(String(loader.data));
            check(message.lab == "avm2" && message.checksum == 48127 && message.text == "Écho", "Réponse JSON inattendue");
            finish("pass", "JSON UTF-8 et témoin 48127 vérifiés");
        }

        private function postProbe():void
        {
            var loader:URLLoader = new URLLoader();
            var request:URLRequest = new URLRequest(NETWORK + "/echo");
            request.method = URLRequestMethod.POST;
            request.contentType = "text/plain";
            request.data = "flashstudio-avm2:48127";
            connectErrors(loader);
            var job:Object = activeJob;
            loader.addEventListener(Event.COMPLETE, function(event:Event):void
            {
                if (activeJob === job)
                    finish(loader.data == request.data ? "pass" : "fail", "Écho POST · " + String(loader.data).length + " octets");
            });
            cleanup = function():void { loader.close(); };
            loader.load(request);
        }

        private function streamProbe():void
        {
            var stream:URLStream = new URLStream();
            connectErrors(stream);
            var job:Object = activeJob;
            stream.addEventListener(Event.COMPLETE, function(event:Event):void
            {
                if (activeJob !== job) return;
                attempt(function():void { checkStream(stream); }, jobFailed);
            });
            cleanup = function():void { stream.close(); };
            stream.load(new URLRequest(NETWORK + "/probe.bin"));
        }

        private function checkStream(stream:URLStream):void
        {
            var magic:uint = stream.readUnsignedInt();
            var text:String = stream.readUTFBytes(stream.bytesAvailable);
            check(magic == 0x464C4142 && text == "sample", "Réponse binaire inattendue");
            finish("pass", "Signature 0x" + magic.toString(16) + " · " + text);
        }

        private function loaderProbe():void
        {
            var loader:Loader = new Loader();
            connectErrors(loader.contentLoaderInfo);
            var job:Object = activeJob;
            loader.contentLoaderInfo.addEventListener(Event.COMPLETE, function(event:Event):void
            {
                if (activeJob !== job) return;
                var width:Number = loader.content.width;
                var height:Number = loader.content.height;
                finish(width == 8 && height == 8 ? "pass" : "fail", width + " × " + height + " px");
            });
            cleanup = function():void { loader.unloadAndStop(); };
            loader.load(new URLRequest(NETWORK + "/probe.png"));
        }

        private function socketProbe():void
        {
            var socket:Socket = new Socket();
            var job:Object = activeJob;
            var received:ByteArray = new ByteArray();
            connectErrors(socket);
            socket.addEventListener(Event.CONNECT, function(event:Event):void
            {
                socket.writeUnsignedInt(0x464C4142);
                socket.writeUTFBytes("sample");
                socket.flush();
            });
            socket.addEventListener(ProgressEvent.SOCKET_DATA, function(event:ProgressEvent):void
            {
                if (activeJob !== job) return;
                socket.readBytes(received, received.length);
                if (received.length < 10) return;
                received.position = 0;
                var correct:Boolean = received.readUnsignedInt() == 0x464C4142 && received.readUTFBytes(6) == "sample";
                finish(correct ? "pass" : "fail", "Écho TCP de " + received.length + " octets");
            });
            cleanup = function():void { if (socket.connected) socket.close(); };
            Security.loadPolicyFile("xmlsocket://127.0.0.1:8766");
            socket.connect("127.0.0.1", 8766);
        }

        private function xmlSocketProbe():void
        {
            var socket:XMLSocket = new XMLSocket();
            var job:Object = activeJob;
            connectErrors(socket);
            socket.addEventListener(Event.CONNECT, function(event:Event):void { socket.send("<flashlab id='48127'/>"); });
            socket.addEventListener(DataEvent.DATA, function(event:DataEvent):void
            {
                if (activeJob === job)
                    finish(event.data == "<flashlab id='48127'/>" ? "pass" : "fail", "Trame XMLSocket reçue");
            });
            cleanup = function():void { if (socket.connected) socket.close(); };
            Security.loadPolicyFile("xmlsocket://127.0.0.1:8767");
            socket.connect("127.0.0.1", 8767);
        }

        private function netConnectionProbe():void
        {
            var connection:NetConnection = new NetConnection();
            var job:Object = activeJob;
            connectErrors(connection);
            connection.addEventListener(NetStatusEvent.NET_STATUS, function(event:NetStatusEvent):void
            {
                if (activeJob === job)
                    finish(event.info.code == "NetConnection.Connect.Success" ? "pass" : "fail", String(event.info.code));
            });
            cleanup = function():void { connection.close(); };
            connection.connect(null);
        }

        private function localConnectionProbe():void
        {
            var receiver:LocalConnection = new LocalConnection();
            var sender:LocalConnection = new LocalConnection();
            var job:Object = activeJob;
            var address:String = "flashstudio-lab-" + getTimer() + "-" + uint(Math.random() * 1000000);
            connectErrors(receiver);
            connectErrors(sender);
            receiver.client = {observe:function(value:int):void
            {
                if (activeJob === job)
                    finish(value == 48127 ? "pass" : "fail", "Message " + value + " reçu dans le lecteur");
            }};
            cleanup = function():void { receiver.close(); };
            receiver.connect(address);
            sender.send(address, "observe", 48127);
        }
