        private function addNetworkJobs():void
        {
            addProbe(5, "http", "HTTP · URLLoader", "GET et validation du contenu JSON", httpProbe, true, true, 4500);
            addProbe(5, "post", "HTTP · corps de requête", "POST d’un corps connu avec vérification de l’écho", postProbe, true, true, 4500);
            addProbe(5, "stream", "HTTP · URLStream", "Lecture d’un Type UInt réseau et de données binaires", streamProbe, true, true, 4500);
            addProbe(5, "loader", "HTTP · image externe", "Loader, événement COMPLETE et bitmap 8 × 8", loaderProbe, true, true, 4500);
            addProbe(5, "socket", "TCP · Socket", "Écho d’un message binaire auprès du service local", socketProbe, true, true, 5500);
            addProbe(5, "xmlsocket", "TCP · XMLSocket", "Trame XMLSocket et terminaison nulle", xmlSocketProbe, true, true, 5500);
            addProbe(5, "netconnection", "NetConnection local", "Connexion en mode local, sans serveur RTMP", netConnectionProbe, true, true);
            addProbe(5, "netstream", "Vidéo HTTP · NetStream", "Métadonnées, affichage, pause, recherche et reprise d’un MP4", netStreamProbe, true, true, 7000);
            addProbe(5, "video-texture", "Vidéo HTTP · Stage3D", "Décodage MP4 vers VideoTexture et dimensions de la trame", videoTextureProbe, true, true, 7000);
            addProbe(5, "appendbytes", "Vidéo FLV · appendBytes", "En-tête et balises fragmentés, lecture et fin de séquence", appendBytesProbe, true, true, 7000);
            addProbe(5, "rtmp", "Vidéo · RTMP", "Connexion à une source RTMP et lecture d’un flux FLV réel", rtmpProbe, true, true, 12000);
            addProbe(5, "amf-http0", "NetConnection · AMF0", "Requête HTTP, en-tête, résultat et faute du service", amfHttp0, true, true, 5000);
            addProbe(5, "amf-http3", "NetConnection · AMF3", "Enveloppe HTTP AMF3 et résultat du service", amfHttp3, true, true, 5000);
            addProbe(5, "flv-legacy", "Vidéo FLV · Sorenson et MP3", "Décodage des deux pistes d’un FLV historique", legacyFlv, true, true, 9000);
            addProbe(5, "flv-screen", "Vidéo FLV · Screen Video et Nellymoser", "Décodage de deux codecs Flash historiques", screenFlv, true, true, 9000);
            addProbe(5, "rtmp-publish", "RTMP · Publication", "Capture vidéo et audio, envoi au serveur RTMP et fermeture du flux", publishProbe, true, true, 15000);
            addProbe(5, "rtmp-amf0", "RTMP · Appels AMF0", "Appel, callback distant et erreur sur une session RTMP", rtmpAmf0, true, true, 7000);
            addProbe(5, "rtmp-amf3", "RTMP · Appels AMF3", "Commande étendue avec objet et résultat multibloc", rtmpAmf3, true, true, 7000);
            addRemoteStorageJobs();
            addProbe(5, "rtmp-record-append", "RTMP · Enregistrer puis ajouter", "Deux publications et vérification des pistes ajoutées au premier enregistrement", recordAppendProbe, true, true, 20000);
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
            check(stream.length == (stream.diskCacheEnabled ? 10 : 0) && stream.bytesAvailable == 10, "Taille du flux HTTP");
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

        private function netStreamProbe():void
        {
            var connection:NetConnection = new NetConnection();
            var stream:NetStream;
            var video:Video = new Video(64, 48);
            var job:Object = activeJob;
            var result:Object = {started:false, metadata:null, sought:false};
            video.x = 1060;
            video.y = 630;
            addChild(video);
            cleanup = function():void
            {
                video.attachNetStream(null);
                removeChild(video);
                if (stream) stream.close();
                connection.close();
            };
            connection.addEventListener(NetStatusEvent.NET_STATUS, function(event:NetStatusEvent):void
            {
                if (activeJob !== job || event.info.code != "NetConnection.Connect.Success") return;
                stream = new NetStream(connection);
                stream.soundTransform = new SoundTransform(0);
                stream.checkPolicyFile = true;
                stream.client = {onMetaData:function(info:Object):void
                {
                    if (activeJob !== job) return;
                    result.metadata = info;
                    seekTestVideo(stream, result);
                }};
                stream.addEventListener(NetStatusEvent.NET_STATUS, function(status:NetStatusEvent):void
                {
                    if (activeJob === job)
                        testVideoEvent(stream, video, result, status.info.code, job);
                });
                video.attachNetStream(stream);
                stream.play(NETWORK + "/probe.mp4");
            });
            connection.connect(null);
        }

        private function seekTestVideo(stream:NetStream, result:Object):void
        {
            if (!result.started || !result.metadata || result.sought) return;
            result.sought = true;
            stream.pause();
            stream.seek(0.75);
        }

        private function testVideoEvent(stream:NetStream, video:Video, result:Object, code:String, job:Object):void
        {
            if (code == "NetStream.Play.Start")
            {
                result.started = true;
                seekTestVideo(stream, result);
            }
            else if (code == "NetStream.Seek.Notify")
            {
                if (result.metadata.width != 64 || result.metadata.height != 48 || result.metadata.duration < 1.8)
                {
                    finish("fail", "Métadonnées de la vidéo inattendues");
                    return;
                }
                setTimeout(function():void
                {
                    if (activeJob === job) testVideoPause(stream, job);
                }, 180);
            }
            else if (code == "NetStream.Play.Stop")
            {
                var correct:Boolean = result.sought && video.videoWidth == 64 && video.videoHeight == 48;
                finish(correct ? "pass" : "fail", "Flux " + video.videoWidth + " × " + video.videoHeight + " · " + stream.time.toFixed(2) + " s");
            }
            else if (code == "NetStream.Play.StreamNotFound" || code == "NetStream.Play.Failed")
                finish("fail", code);
        }

        private function testVideoPause(stream:NetStream, job:Object):void
        {
            // Flash Player can report Seek.Notify before updating the presentation clock.
            var elapsed:Number = stream.time;
            if (Math.abs(elapsed - 0.75) > 0.125)
            {
                finish("fail", "Recherche à 0,75 s · position " + elapsed.toFixed(3) + " s");
                return;
            }
            setTimeout(function():void
            {
                if (activeJob !== job) return;
                if (Math.abs(stream.time - elapsed) > 0.05)
                    finish("fail", "La vidéo avance de " + (stream.time - elapsed).toFixed(3) + " s pendant la pause");
                else
                    stream.resume();
            }, 180);
        }

        private function amfHttp0():void { amfHttpProbe(ObjectEncoding.AMF0); }

        private function amfHttp3():void { amfHttpProbe(ObjectEncoding.AMF3); }

        private function amfHttpProbe(encoding:uint):void
        {
            var connection:NetConnection = new NetConnection();
            var job:Object = activeJob;
            connection.objectEncoding = encoding;
            cleanup = function():void { connection.close(); };
            connectErrors(connection);
            connection.connect(NETWORK + "/amf");
            connection.addHeader("labTrace", true, "lab-packet");
            connection.call("lab.echo", new Responder(function(result:Object):void
            {
                if (activeJob !== job) return;
                if (!(result is Array) || result.length != 2 || result[0] != 48127 || result[1].message != "Écho AMF")
                {
                    finish("fail", "Le service AMF a renvoyé un résultat inattendu.");
                    return;
                }
                connection.call("lab.missing", new Responder(function(value:Object):void
                {
                    if (activeJob === job) finish("fail", "Le service devait renvoyer une faute.");
                }, function(value:Object):void
                {
                    if (activeJob === job)
                        finish(value == "unknown method" ? "pass" : "fail", "Résultat AMF et faute distante · " + value);
                }));
            }, function(error:Object):void
            {
                if (activeJob === job)
                    finish("fail", "Appel AMF refusé · " + (error.description || error));
            }), 48127, {message:"Écho AMF"});
        }

        private function legacyFlv():void { flvProbe(false, "probe-legacy.flv"); }

        private function screenFlv():void { flvProbe(false, "probe-screen.flv"); }

        private function appendBytesProbe():void { flvProbe(true); }

        private function rtmpProbe():void { flvProbe(false); }

        private function flvProbe(append:Boolean, legacy:String = null):void
        {
            var connection:NetConnection = new NetConnection();
            var video:Video = new Video(64, 48);
            var stream:NetStream;
            var job:Object = activeJob;
            var loader:URLLoader = new URLLoader();
            var result:Object = {metadata:null, started:false, codes:[], remote:!append && legacy == null};
            video.x = 1060;
            video.y = 630;
            addChild(video);
            connectErrors(loader);
            if (!append) connection.objectEncoding = ObjectEncoding.AMF0;
            cleanup = function():void
            {
                video.attachNetStream(null);
                removeChild(video);
                if (stream) stream.close();
                connection.close();
            };
            connection.addEventListener(NetStatusEvent.NET_STATUS, function(event:NetStatusEvent):void
            {
                if (activeJob !== job) return;
                if (event.info.level == "error")
                {
                    finish("fail", event.info.code + " · " + (event.info.description || ""));
                    return;
                }
                if (event.info.code != "NetConnection.Connect.Success") return;
                stream = new NetStream(connection);
                stream.soundTransform = new SoundTransform(0);
                stream.bufferTime = 0.15;
                stream.client = {onMetaData:function(info:Object):void { result.metadata = info; },
                    onSeekPoint:function(...point):void { result.seekArguments = point; },
                    onPlayStatus:function(info:Object):void {}};
                stream.addEventListener(NetStatusEvent.NET_STATUS, function(status:NetStatusEvent):void
                {
                    if (activeJob === job)
                        testFlvEvent(stream, video, result, status, job);
                });
                video.attachNetStream(stream);
                if (append)
                {
                    loader.dataFormat = URLLoaderDataFormat.BINARY;
                    loader.addEventListener(Event.COMPLETE, function(done:Event):void
                    {
                        if (activeJob !== job) return;
                        stream.play(null);
                        setTimeout(function():void
                        {
                            if (activeJob !== job) return;
                            attempt(function():void { feedFlv(stream, ByteArray(loader.data), job); }, jobFailed);
                            if (activeJob !== job) return;
                            if (!result.started)
                            {
                                result.started = true;
                                waitForFlvFrames(stream, video, result, job, 0);
                            }
                        }, 100);
                    });
                    loader.load(new URLRequest(NETWORK + "/probe-legacy.flv"));
                }
                else if (legacy)
                {
                    stream.play(NETWORK + "/" + legacy);
                }
                else
                {
                    check(connection.protocol == "rtmp", "Le protocole de connexion est incorrect");
                    stream.play("lab", -1);
                }
            });
            connection.connect(append || legacy ? null : "rtmp://127.0.0.1:19350/live");
        }

        private function feedFlv(stream:NetStream, data:ByteArray, job:Object):void
        {
            data.position = 0;
            var header:ByteArray = new ByteArray();
            var rest:ByteArray = new ByteArray();
            data.readBytes(header, 0, 5);
            data.readBytes(rest);
            stream.appendBytes(header);
            stream.appendBytes(rest);
            setTimeout(function():void
            {
                if (activeJob === job) stream.appendBytesAction(NetStreamAppendBytesAction.END_SEQUENCE);
            }, 550);
        }

        private function testFlvEvent(stream:NetStream, video:Video, result:Object, event:NetStatusEvent, job:Object):void
        {
            result.codes.push(event.info.code);
            if (event.info.level == "error")
            {
                finish("fail", event.info.code + " · " + (event.info.description || ""));
                return;
            }
            if (event.info.code != "NetStream.Play.Start" || result.started) return;
            result.started = true;
            waitForFlvFrames(stream, video, result, job, 0);
        }

        private function waitForFlvFrames(stream:NetStream, video:Video, result:Object, job:Object, attempts:int):void
        {
            if (stream.time >= 0.6 && stream.decodedFrames >= 3 || stream.currentFPS > 0 && attempts >= 4)
            {
                var traffic:NetStreamInfo = stream.info;
                var counted:Boolean = result.remote ? traffic.audioByteCount > 0 && traffic.videoByteCount > 0 :
                    traffic.audioByteCount == 0 && traffic.videoByteCount == 0;
                var correct:Boolean = counted &&
                    traffic.maxBytesPerSecond >= traffic.currentBytesPerSecond &&
                    video.videoWidth == 64 && video.videoHeight == 48 &&
                    (!result.metadata || result.metadata.width == 64 && result.metadata.height == 48) &&
                    stream.videoCodec > 0 && stream.audioCodec > 0;
                finish(correct ? "pass" : "fail", video.videoWidth + " × " + video.videoHeight + " · " +
                    stream.decodedFrames + " images · " + stream.currentFPS.toFixed(1) + " i/s · codecs " +
                    stream.videoCodec + "/" + stream.audioCodec + " · " + traffic.videoByteCount + " octets vidéo · " + traffic.audioByteCount + " audio" +
                    (result.seekArguments == null ? "" : " · onSeekPoint(" + result.seekArguments.join(", ") + ")"));
            }
            else if (attempts >= 35)
                finish("fail", "Position " + stream.time.toFixed(3) + " s · " + stream.decodedFrames + " images · " +
                    video.videoWidth + " × " + video.videoHeight + " · " + stream.currentFPS.toFixed(1) +
                    " i/s · tampon " + stream.bufferLength.toFixed(3) + " · " +
                    result.codes.join(", "));
            else
                setTimeout(function():void
                {
                    if (activeJob === job) waitForFlvFrames(stream, video, result, job, attempts + 1);
                }, 100);
        }

        private function publishProbe():void
        {
            var job:Object = activeJob;
            var loader:URLLoader = new URLLoader();
            connectErrors(loader);
            loader.addEventListener(Event.COMPLETE, function(event:Event):void
            {
                if (activeJob !== job) return;
                if (JSON.parse(String(loader.data)).ready) publishCaptureProbe();
                else finish("skip", "Récepteur RTMP de test indisponible.");
            });
            loader.load(new URLRequest(NETWORK + "/publish.json"));
        }

        private function publishCaptureProbe():void
        {
            var camera:Camera = Camera.getCamera();
            var microphone:Microphone = Microphone.getMicrophone();
            if (!camera || !microphone)
            {
                finish("skip", "Caméra et microphone nécessaires à ce scénario.");
                return;
            }
            camera.setMode(160, 120, 12);
            microphone.rate = 44;
            var connection:NetConnection = new NetConnection();
            var stream:NetStream;
            var job:Object = activeJob;
            connection.objectEncoding = ObjectEncoding.AMF0;
            cleanup = function():void { if (stream) stream.close(); connection.close(); };
            connection.addEventListener(NetStatusEvent.NET_STATUS, function(event:NetStatusEvent):void
            {
                if (activeJob !== job) return;
                if (event.info.level == "error") finish("fail", String(event.info.code));
                if (event.info.code != "NetConnection.Connect.Success") return;
                stream = new NetStream(connection);
                var settings:H264VideoStreamSettings = new H264VideoStreamSettings();
                settings.setProfileLevel(H264Profile.MAIN, H264Level.LEVEL_3_1);
                settings.setMode(160, 120, 12);
                settings.setKeyFrameInterval(12);
                settings.setQuality(20000, 80);
                stream.videoStreamSettings = settings;
                stream.attachCamera(camera);
                stream.attachAudio(microphone);
                stream.addEventListener(NetStatusEvent.NET_STATUS, function(event:NetStatusEvent):void
                {
                    if (activeJob === job) checkPublication(stream, event, job);
                });
                stream.publish("lab", "live");
            });
            connection.connect("rtmp://127.0.0.1:19351/live");
        }

        private function checkPublication(stream:NetStream, event:NetStatusEvent, job:Object):void
        {
            if (event.info.code == "NetStream.Publish.Start")
                setTimeout(function():void
                {
                    if (activeJob !== job) return;
                    if (stream.time < 0.25) finish("fail", "L’horloge de publication n’avance pas.");
                    else stream.publish(null);
                }, 650);
            else if (event.info.code == "NetStream.Unpublish.Success")
                finish("pass", "Le serveur RTMP a reçu et fermé le flux.");
            else if (event.info.level == "error")
                finish("fail", event.info.code + " · " + (event.info.description || ""));
        }

        private function rtmpAmf0():void { rtmpCallProbe(ObjectEncoding.AMF0); }

        private function rtmpAmf3():void { rtmpCallProbe(ObjectEncoding.AMF3); }

        private var rtmpNotice:String;

        public function labNotice(value:String):uint
        {
            rtmpNotice = value;
            return 763;
        }

        private function rtmpCallProbe(encoding:uint):void
        {
            var connection:NetConnection = new NetConnection();
            var job:Object = activeJob;
            var message:String = new Array(260).join("Écho");
            rtmpNotice = null;
            connection.objectEncoding = encoding;
            connection.client = this;
            cleanup = function():void { connection.close(); };
            connection.addEventListener(NetStatusEvent.NET_STATUS, function(event:NetStatusEvent):void
            {
                if (activeJob !== job) return;
                if (event.info.level == "error")
                {
                    finish("fail", "Connexion RTMP · " + event.info.code);
                    return;
                }
                if (event.info.code == "NetConnection.Connect.Success")
                    testRtmpCall(connection, message, job);
            });
            connection.connect("rtmp://127.0.0.1:19352/lab");
        }

        private function testRtmpCall(connection:NetConnection, message:String, job:Object):void
        {
            connection.call("lab.echo", new Responder(function(reply:Object):void
            {
                if (activeJob !== job) return;
                if (reply.token != 48127 || reply.message != message || rtmpNotice != "RTMP local")
                {
                    finish("fail", "Valeur AMF ou callback distant inattendu.");
                    return;
                }
                connection.call("lab.error", new Responder(function(value:Object):void
                {
                    if (activeJob === job) finish("fail", "La commande devait échouer.");
                }, function(value:Object):void
                {
                    if (activeJob === job)
                        finish(value.code == "NetConnection.Call.Failed" && value.description == "RTMP fixture fault" ?
                            "pass" : "fail", "Objet, callback distant et erreur RTMP vérifiés");
                }));
            }, function(error:Object):void
            {
                if (activeJob === job) finish("fail", "Appel RTMP refusé · " + error.description);
            }), {token:48127, message:message});
        }

        private function recordAppendProbe():void
        {
            var job:Object = activeJob;
            var loader:URLLoader = new URLLoader();
            connectErrors(loader);
            loader.addEventListener(Event.COMPLETE, function(event:Event):void
            {
                if (activeJob !== job) return;
                if (!JSON.parse(String(loader.data)).recording)
                    finish("skip", "Enregistreur RTMP de test indisponible.");
                else
                    runRecordAppend(job);
            });
            loader.load(new URLRequest(NETWORK + "/publish.json"));
        }

        private function runRecordAppend(job:Object):void
        {
            var camera:Camera = Camera.getCamera();
            var microphone:Microphone = Microphone.getMicrophone();
            if (!camera || !microphone)
            {
                finish("skip", "Caméra et microphone nécessaires à ce scénario.");
                return;
            }
            camera.setMode(160, 120, 12);
            microphone.rate = 44;
            var connection:NetConnection = new NetConnection();
            var stream:NetStream;
            var state:Object = {appending:false, recordStarts:0, recordStops:0};
            connection.objectEncoding = ObjectEncoding.AMF3;
            cleanup = function():void { if (stream) stream.close(); connection.close(); };
            connection.addEventListener(NetStatusEvent.NET_STATUS, function(event:NetStatusEvent):void
            {
                if (activeJob !== job) return;
                if (event.info.level == "error") finish("fail", String(event.info.code));
                if (event.info.code != "NetConnection.Connect.Success") return;
                stream = new NetStream(connection);
                stream.attachCamera(camera);
                stream.attachAudio(microphone);
                stream.addEventListener(NetStatusEvent.NET_STATUS, function(event:NetStatusEvent):void
                {
                    if (activeJob !== job) return;
                    if (event.info.code == "NetStream.Record.Start") state.recordStarts++;
                    if (event.info.code == "NetStream.Record.Stop") state.recordStops++;
                    recordEvent(stream, event, job, state);
                });
                stream.publish("recorded", "record");
            });
            connection.connect("rtmp://127.0.0.1:19352/lab");
        }

        private function recordEvent(stream:NetStream, event:NetStatusEvent, job:Object, state:Object):void
        {
            if (event.info.level == "error")
            {
                finish("fail", event.info.code + " · " + event.info.description);
                return;
            }
            if (event.info.code == "NetStream.Publish.Start")
            {
                stream.send("labMarker", 48127);
                setTimeout(function():void { if (activeJob === job) stream.publish(null); }, 650);
                return;
            }
            if (event.info.code != "NetStream.Unpublish.Success") return;
            if (state.appending)
            {
                if (state.recordStarts == 2 && state.recordStops == 2) checkRecording(job);
                else finish("fail", "Événements de début ou de fin d’enregistrement manquants.");
            }
            else
            {
                state.appending = true;
                stream.publish("recorded", "append");
            }
        }

        private function checkRecording(job:Object):void
        {
            var loader:URLLoader = new URLLoader();
            connectErrors(loader);
            loader.addEventListener(Event.COMPLETE, function(event:Event):void
            {
                if (activeJob !== job) return;
                var sessions:Array = JSON.parse(String(loader.data)) as Array;
                if (!sessions || sessions.length != 2)
                {
                    finish("fail", "Le récepteur n’a pas terminé deux publications.");
                    return;
                }
                var first:Object = sessions[0];
                var second:Object = sessions[1];
                var modes:Boolean = first.mode == "record" && second.mode == "append";
                var tracks:Boolean = first.audio > 1 && first.video > 1 && second.audio > 1 && second.video > 1;
                var extended:Boolean = second.previousBytes == first.totalBytes &&
                    second.totalBytes > first.totalBytes && second.timestampBase > first.timestampBase;
                if (modes && tracks && extended && first.markers == 1 && second.markers == 1)
                    finish("pass", "Audio, vidéo et données AMF dans les deux segments · " +
                        first.totalBytes + " → " + second.totalBytes + " octets");
                else finish("fail", "Le récepteur n’a pas conservé les deux segments et leurs messages.");
            });
            loader.load(new URLRequest(NETWORK + "/recording.json"));
        }
