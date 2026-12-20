        private function addStreamingJobs():void
        {
            addProbe(4, "av-options", "Paramètres AV", "Réseau, sous-titres et adaptation du débit", avOptions);
            addProbe(4, "av-period", "Périodes AV", "Pistes, repères et index de période", avPeriod);
            addProbe(4, "av-range", "Intervalles vidéo", "Bornes inclusives et fusion d’intervalles", avRange);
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
