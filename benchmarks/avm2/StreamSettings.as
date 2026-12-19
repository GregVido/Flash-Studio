        private function stereoProbe():String
        {
            var mix:SoundTransform = new SoundTransform(0.75, 0.5);
            check(Math.abs(mix.leftToLeft - Math.sqrt(0.5)) < 0.00001 &&
                Math.abs(mix.rightToRight - Math.sqrt(1.5)) < 0.00001, "Coefficients de panoramique incorrects");
            mix.leftToRight = 0.25;
            mix.rightToLeft = 0.125;
            check(mix.pan == 0, "Routage croisé sans recentrage");
            var sprite:Sprite = new Sprite();
            sprite.soundTransform = mix;
            mix.pan = -0.5;
            var saved:SoundTransform = sprite.soundTransform;
            check(mix.leftToRight == 0 && mix.rightToLeft == 0 && saved.leftToRight == 0.25 &&
                saved.rightToLeft == 0.12 && saved.volume == 0.75, "Matrice partagée ou écrasée");
            return "Quatre coefficients et copie indépendante";
        }

        private function videoSettingsProbe():String
        {
            var base:VideoStreamSettings = new VideoStreamSettings();
            var avc:H264VideoStreamSettings = new H264VideoStreamSettings();
            check(base.codec == VideoCodec.SORENSON && base.fps == -1 && base.quality == -1 &&
                avc.codec == VideoCodec.H264AVC && avc.profile == H264Profile.BASELINE &&
                avc.level == H264Level.LEVEL_2_1, "Profil de capture par défaut");
            avc.setProfileLevel(H264Profile.MAIN, H264Level.LEVEL_3_1);
            avc.setMode(320, 180, 25);
            avc.setKeyFrameInterval(30);
            avc.setQuality(20000, 88);
            check(avc.width == 320 && avc.height == 180 && avc.fps == 25 && avc.keyFrameInterval == 30 &&
                avc.bandwidth == 20000 && avc.quality == 88 && avc.profile == "main" && avc.level == "3.1", "Réglages H.264 perdus");
            avc.setMode(30000, 0, 100);
            avc.setKeyFrameInterval(900);
            avc.setQuality(-5, 150);
            var video:Video = new Video();
            video.deblocking = 20;
            check(avc.width == 1920 && avc.height == 1 && avc.fps == 60 &&
                avc.keyFrameInterval == 300 && avc.bandwidth == 0 && avc.quality == 100 && video.deblocking == 7,
                "Limites de la capture");
            return "Sorenson et H.264 · limites de taille, cadence et débit";
        }

        private function streamInfoProbe():String
        {
            var net:NetConnection = new NetConnection();
            net.connect(null);
            var stream:NetStream = new NetStream(net);
            var monitor:NetMonitor = new NetMonitor();
            try
            {
                check(monitor.listStreams().indexOf(stream) >= 0, "Flux absent du moniteur");
                stream.bufferTime = 0.25;
                stream.bufferTimeMax = 4;
                stream.inBufferSeek = true;
                var info:NetStreamInfo = stream.info;
                check(stream.bufferTimeMax == 4 && !stream.inBufferSeek && info.audioBufferByteLength == 0 &&
                    info.videoBufferByteLength == 0 && info.dataBufferByteLength == 0 &&
                    info.currentBytesPerSecond == 0 && info.maxBytesPerSecond == 0 &&
                    info.audioLossRate == 0 && info.videoLossRate == 0, "Compte initial des octets");
                var socket:Socket = new Socket();
                socket.objectEncoding = ObjectEncoding.AMF0;
                check(socket.objectEncoding == 0 && LocalConnection.isSupported, "Mode de transmission incorrect");
            }
            finally { stream.close(); net.close(); }
            return "Flux local détecté, débit initial nul et AMF0";
        }
