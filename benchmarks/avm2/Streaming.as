        private function addStreamingJobs():void
        {
            addProbe(4, "av-protection", "Accès au média", "Délai réseau et validation du conteneur", avProtection);
            addProbe(4, "av-player", "Lecteur TVSDK", "Lecteur, configuration et suivi des mesures", avPlayer);
            addProbe(4, "av-fit", "Cadrage 16:9", "Centrage dans un cadre 4:3 non aligné sur l’origine", avFit);
            addProbe(4, "av-stream", "Lecture adaptative", "État initial, volume et débit hors lecture", avStreamProbe);
            addProbe(4, "av-stage", "Surface vidéo", "Placement, zoom et détachement du flux", avStage);
            addProbe(4, "av-pcm", "Audio PCM", "Échantillons stéréo, position et fin du flux", avPCM);
            addProbe(4, "av-seek", "Déplacement temporel", "Type et positions de départ et d’arrivée", avSeek);
            addProbe(4, "av-placement", "Placement", "Fenêtre et comparaison des insertions", avPlacement);
            addProbe(4, "av-metadata", "Métadonnées", "Clonage, types et clés absentes", avMetadata);
            addProbe(4, "av-config", "Configuration TVSDK", "Débit, stratégie réseau et publicité", avConfig);
            addProbe(4, "av-options", "Paramètres AV", "Réseau, sous-titres et adaptation du débit", avOptions);
            addProbe(4, "av-period", "Périodes AV", "Pistes, repères et index de période", avPeriod);
            addProbe(4, "av-range", "Intervalles vidéo", "Bornes inclusives et fusion d’intervalles", avRange);
        }

        private function avMetadata():String
        {
            var type:Class = getDefinitionByName("com.adobe.tvsdk.mediacore.metadata.Metadata") as Class;
            var data:Object = new type();
            data.setValue("title","Studio");
            data.setObject("track",{language:"fr"});
            var other:Object = data.clone();
            data.setValue("title","Lab");
            check(other === data && other.getValue("title") == "Lab" && other.keySet.length == 2, "Référence partagée");
            check(data.getObject("track").language == "fr" && data.getObject("title") == null &&
                data.getValue("none") == "", "Type de valeur");
            return other.getValue("title") + " / " + data.getValue("title");
        }

        private function avConfig():String
        {
            var type:Class = getDefinitionByName("com.adobe.tvsdk.mediacore.system.NetworkConfiguration") as Class;
            var net:Object = new type();
            check(net.masterUpdateInterval == -1 && net.keepAlive && net.numFragmentsToTryBeforeError == 5, "Réseau");
            type = getDefinitionByName("com.adobe.tvsdk.mediacore.ABRControlParameters") as Class;
            var rate:Object = new type();
            check(rate.initialBitRate == 0 && rate.maxBitRate == 2147483647 && rate.policy == 1, "Débit");
            type = getDefinitionByName("com.adobe.tvsdk.mediacore.metadata.AdvertisingMetadata") as Class;
            var ads:Object = new type();
            check(ads.hasPreroll && ads.hasDelayAdLoading, "Préchargement");
            ads.preroll = false;
            check(!ads.hasPreroll && ads.clone() !== ads, "Copie des réglages");
            return net.numFragmentsToTryBeforeError + " / " + rate.maxBitRate;
        }

        private function avSeek():String
        {
            var type:Class = getDefinitionByName("com.adobe.tvsdk.mediacore.events.SeekEvent") as Class;
            var event:Object = new type(125,12.5,13,true);
            check(event.type == 125 && event.desiredPosition == 12.5 && event.actualPosition == 13 && event.isLocal, "Position");
            type = getDefinitionByName("com.adobe.tvsdk.mediacore.events.SizeAvailableEvent") as Class;
            var size:Object = new type(360,640);
            check(size.type == 126 && size.width == 640 && size.height == 360, "Dimensions");
            return size.width + " × " + size.height;
        }

        private function avPlacement():String
        {
            var type:Class = getDefinitionByName("com.adobe.tvsdk.mediacore.timeline.Placement") as Class;
            var unset:Object = new type();
            var point:Object = new type(1,5,0);
            var slot:Object = new type(1,7,3);
            check(!unset.isValid && point.isValid && slot.isValid && slot.range.end == 10, "Plage de placement");
            check(point.compareTo(slot) < 0 && slot.compareTo(point) > 0, "Ordre");
            return point.time + " / " + slot.range.end;
        }

        private function avPCM():String
        {
            var bytes:ByteArray = new ByteArray();
            bytes.endian = Endian.LITTLE_ENDIAN;
            for (var i:int = 0; i < 441; i++) {
                bytes.writeShort(8192);
                bytes.writeShort(-4096);
            }
            bytes.position = 0;
            var audio:Sound = new Sound();
            audio.loadPCMFromByteArray(bytes,441,"short",true,44100);
            var samples:ByteArray = new ByteArray();
            check(audio.length == 10 && bytes.position == 1764 && audio.bytesTotal == 1764, "Taille PCM");
            var count:int = audio.extract(samples,4,436);
            var last:int = audio.extract(samples,10);
            check(count == 4 && last == 1 && samples.length == 40,"Position de lecture");
            return count + " + " + last + " / " + audio.length + " ms";
        }

        private function avStage():String
        {
            if (!stage.stageVideos.length) return "Aucune surface matérielle";
            var surface:StageVideo = stage.stageVideos[0];
            var initial:Rectangle = surface.viewPort;
            surface.viewPort = new Rectangle(3,5,160,90);
            surface.zoom = new Point(2,2);
            surface.pan = new Point(0.5,0);
            check(surface.viewPort.width == 160 && surface.zoom.x == 2 && surface.pan.x == 0.5, "Zone vidéo");
            surface.attachNetStream(null);
            surface.zoom = new Point(1,1);
            surface.pan = new Point(0,0);
            if (initial) surface.viewPort = initial;
            return "160 × 90";
        }

        private function avStreamProbe():String
        {
            var src:AVSegmentedSource = new AVSegmentedSource();
            var stream:AVStream = new AVStream(src);
            check(src.getTimeline() == null && src.getTrackCount(0,"audio") == 0, "Source vierge");
            check(src.setBandwidth(42000).result == 6 && src.getPerceivedBandwidth() == 0, "Débit hors lecture");
            check(stream.playState.state == 0 && stream.time == 0 && stream.volume == 1, "État initial");
            stream.volume = 0.25;
            check(stream.volume == 0.25 && stream.bufferLength == 0 && stream.pause().result == 0, "Lecture");
            stream.dispose();
            src.dispose();
            return "Volume 25 %";
        }

        private function avFit():String
        {
            var type:Class = getDefinitionByName("com.adobe.tvsdk.mediacore.view.MaintainAspectRatioScalePolicy") as Class;
            var policy:Object = new type();
            var rect:Rectangle = policy.adjust(new Rectangle(10,20,400,300),160,90);
            check(rect.x == 10 && rect.y == 57.5 && rect.width == 400 && rect.height == 225, "Format large");
            var portrait:Rectangle = policy.adjust(new Rectangle(0,0,320,240),100,200);
            check(portrait.x == 100 && portrait.height == 240 && portrait.width == 120, "Portrait");
            return "400 × 225 · y = 57,5";
        }

        private function avPlayer():String
        {
            var type:Class = getDefinitionByName("com.adobe.tvsdk.mediacore.PSDK") as Class;
            var sdk:Object = type["pSDK"];
            var player:Object = sdk.createMediaPlayer(sdk.createDispatcher());
            check(player.status == 0 && player.volume == 1 && player.currentItem == null, "Lecteur inactif");
            check(player.bufferControlParameters.initialBufferTime == 2000 &&
                player.bufferControlParameters.playBufferTime == 30000, "Tampons");
            var config:Object = sdk.createDefaultMediaPlayerItemConfig();
            check(config.useHardwareDecoder && config.adTags[0] == "#EXT-X-CUE", "Configuration");
            var qos:Object = sdk.createQOSProvider();
            qos.attachMediaPlayer(player);
            check(player.playbackMetrics.bufferLength == 0 && player.currentTimeUpdateInterval == 250, "Mesures");
            qos.detachMediaPlayer();
            player.release();
            return "2 s / 30 s";
        }

        private function avProtection():String
        {
            var type:Class = getDefinitionByName("flash.net.drm.DRMManager") as Class;
            var content:Class = getDefinitionByName("flash.net.drm.DRMContentData") as Class;
            check(type["networkIdleTimeout"] == 120000, "Délai réseau");
            var code:int = 0;
            try { var invalid:Object = new content(new ByteArray()); }
            catch(err:Error) { code = err.errorID; }
            check(code == 3314, "Données vides");
            return "120 s · #3314";
        }

        private function avOptions():String
        {
            var net:AVNetworkingParams = new AVNetworkingParams();
            var cap:AVCaptionStyle = new AVCaptionStyle();
            var mic:MicrophoneEnhancedOptions = new MicrophoneEnhancedOptions();
            check(net.readSetCookieHeader && !net.forceNativeNetworking && !net.useCookieHeaderForAllRequests &&
                net.appendRandomQueryParameter == "" && cap.bottomInset == "0", "Paramètres par défaut");
            check(mic.mode == "fullDuplex" && mic.echoPath == 128 && mic.isVoiceDetected == -1, "Options du micro");
            var rate:AVABRParameters = new AVABRParameters("moderate", 256000, 128000, 512000);
            rate.maxBitsPerSecond = 768000;
            cap.fontColor = "green";
            check(rate.maxBitsPerSecond == 768000 && cap.fontColor == "green", "Écriture des propriétés");
            return rate.policy + " / " + rate.maxBitsPerSecond;
        }

        private function avPeriod():String
        {
            var info:AVPeriodInfo = new AVPeriodInfo(1,3,6,2,7,3,5,13,true,2);
            var timeline:AVTimeline = new AVTimeline("vod",3,6,1,1,3,5,true);
            var cue:AVCuePoint = new AVCuePoint(new Dictionary(),2.5);
            var track:AVTrackInfo = new AVTrackInfo("FR","fra",true,false,false,true,"",4);
            var result:AVInsertionResult = new AVInsertionResult(0,2,true);
            check(info.virtualStartTime == timeline.virtualStartTime && info.lastCuePointIndex == 7 &&
                timeline.complete && timeline.lastSubscribedTagIndex == 5 && cue.localTime == 2.5, "Période ou repère");
            check(track.pid == 4 && track.language == "fra" && result.periodIndex == 2 &&
                result.insertedBeforeReadHead && result.result == 0, "Insertion");
            return track.language + " / " + info.duration;
        }

        private function avRange():String
        {
            var range:Class = getDefinitionByName("com.adobe.tvsdk.mediacore.utils.TimeRange") as Class;
            var first:Object = new range(4,3);
            var next:Object = new range(7,5);
            check(first.contains(7) && first.intersects(next) && first.compareTo(next) < 0, "Bornes");
            first.expandTimeRange(next);
            check(first.begin == 4 && first.end == 12 && first.duration == 8, "Fusion");
            return first.begin + " / " + first.end;
        }
