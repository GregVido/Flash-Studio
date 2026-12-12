        private function addTimelineJobs():void
        {
            addProbe(2, "timeline-scenes", "Catalogue de scènes", "Décalages, étiquettes homonymes et tableaux indépendants", timelineScenes);
            addProbe(2, "timeline-navigation", "Navigation entre scènes", "Images relatives, lecture, limites et ArgumentError", timelineNavigation);
            addProbe(2, "timeline-callbacks", "Scripts d’image", "Ordre des callbacks, saut et suppression d’un script", timelineCallbacks);
            addProbe(2, "timeline-dynamic", "Clip créé par script", "Scène par défaut, lecture et constructeur FrameLabel", timelineDynamic);
        }

        private function timelineScenes():String
        {
            gotoAndStop(1, "Ouverture");
            var all:Array = scenes;
            var first:Scene = all[0] as Scene;
            var second:Scene = all[1] as Scene;
            var left:FrameLabel = first.labels[1] as FrameLabel;
            var right:FrameLabel = second.labels[0] as FrameLabel;
            check(currentScene.name == "Ouverture" && totalFrames == 8 && framesLoaded == 8 && first.name == "Ouverture" &&
                first.numFrames == 3 && second.name == "Suite" && second.numFrames == 3 && all[2].numFrames == 2 &&
                left.name == "repère" && left.frame == 3 && right.name == "repère" && right.frame == 1,
                "Catalogue ou offsets de scènes incorrects");
            all.pop();
            var copy:Array = currentLabels;
            copy.pop();
            check(scenes.length == 3 && currentLabels.length == 2 && currentLabel == "départ",
                "Catalogue après mutation · " + [scenes.length, currentLabels.length, currentFrameLabel, currentLabel].join("|"));
            var child:MovieClip = getChildByName("nativeTimeline") as MovieClip;
            child.gotoAndStop("pose");
            check(child.currentFrame == 30 && child.currentLabels.length == 2 && child.currentFrameLabel == "pose",
                "Le sprite perd une étiquette FrameLabel");
            child.gotoAndPlay(1);
            return "Trois scènes totalisent huit images et les deux étiquettes repère restent distinctes";
        }

        private function timelineNavigation():String
        {
            var signature:Array = [];
            try
            {
                gotoAndPlay("repère", "Suite");
                signature.push(currentFrame, currentScene.name, isPlaying);
                gotoAndStop(3);
                signature.push(currentFrame, currentScene.name);
                nextFrame();
                signature.push(currentFrame, currentScene.name, currentLabel);
                prevScene();
                signature.push(currentFrame, currentScene.name);
                nextScene();
                signature.push(currentFrame, currentScene.name);
                var invalid:int = 0;
                try { gotoAndStop("absent"); } catch (error:ArgumentError) { invalid++; }
                try { gotoAndStop(1, "Absente"); } catch (error:ArgumentError) { invalid++; }
                signature.push(invalid);
            }
            finally { gotoAndStop(1, "Ouverture"); }
            check(signature.join("|") == "1|Suite|true|3|Suite|1|Conclusion|pause|1|Suite|1|Conclusion|2",
                "Sauts de scène · " + signature.join("|"));
            return "Sauts par nom et numéro, changement de scène et erreurs de destination vérifiés";
        }

        private function timelineCallbacks():String
        {
            var child:MovieClip = getChildByName("nativeTimeline") as MovieClip;
            var order:Array = [];
            child.gotoAndStop(1);
            child.addFrameScript(4, function():void
            {
                order.push("entrée " + child.currentFrame);
                child.gotoAndStop(6);
                order.push("fin " + child.currentFrame);
            }, 5, function():void { order.push("cible " + child.currentFrame); });
            try
            {
                child.gotoAndStop(5);
                check(child.currentFrame == 6 && order.join("|") == "entrée 5|fin 5|cible 6", "Ordre observé · " + order.join("|"));
                child.addFrameScript(4, null, 5, null);
                child.gotoAndStop(5);
                check(child.currentFrame == 5 && order.length == 3, "Un script retiré est encore exécuté");
            }
            finally { child.addFrameScript(4, null, 5, null); child.gotoAndPlay(1); }
            return "Le saut demandé dans un script respecte l’ordre des callbacks";
        }

        private function timelineDynamic():String
        {
            var child:MovieClip = new MovieClip();
            var created:FrameLabel = new FrameLabel("exemple", 7);
            var eventCount:int = 0;
            created.addEventListener("probe", function(event:Event):void { if (event.target === created) eventCount++; });
            created.dispatchEvent(new Event("probe"));
            var signature:Array = [child.currentFrame, child.totalFrames, child.framesLoaded, child.scenes.length,
                child.currentScene.numFrames, child.currentScene.name, child.isPlaying];
            child.play();
            signature.push(child.isPlaying);
            child.stop();
            signature.push(child.isPlaying, created.name, created.frame, eventCount);
            check(signature.join("|") == "0|1|1|1|1||false|false|false|exemple|7|1",
                "Clip scripté · " + signature.join("|"));
            return "Le clip d’une image et le FrameLabel construit exposent les API natives";
        }
