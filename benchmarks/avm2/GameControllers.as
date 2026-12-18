        private function addGameControllerJobs():void
        {
            addProbe(2, "input-gamepad-inventory", "Périphériques de jeu", "Inventaire, limites d’indice et identité du type", gameControllerProbe);
            addProbe(2, "input-gamepad-event", "Notifications de manette", "Clonage, cible et retrait d’un écouteur", gameControllerEventProbe);
        }

        private function gameControllerProbe():String
        {
            var input:GameInput = new GameInput();
            var deviceCount:int = GameInput.numDevices;
            check(input is EventDispatcher && typeof GameInput.isSupported == "boolean" && deviceCount >= 0,
                "Détection du service de manettes");
            var errorId:int = 0;
            try { GameInput.getDeviceAt(-1); } catch (error:Error) { errorId = error.errorID; }
            check(errorId == 1506 && GameInputDevice.MAX_BUFFER_SIZE == 32000, "Indice hors limites et taille maximale du cache");
            for (var index:int = 0; index < deviceCount; index++)
            {
                var device:GameInputDevice = GameInput.getDeviceAt(index);
                check(device != null && device.id != null && device.name != null && device.numControls >= 0, "Manette invalide");
                if (device.numControls == 0) continue;
                var control:GameInputControl = device.getControlAt(0);
                check(control.device === device && control.maxValue >= control.minValue, "Commande sans périphérique ni plage");
            }
            return deviceCount + " manette(s), indices et types contrôlés";
        }

        private function gameControllerEventProbe():String
        {
            var input:GameInput = new GameInput();
            var event:GameInputEvent = new GameInputEvent(GameInputEvent.DEVICE_UNUSABLE);
            var clone:Event = event.clone();
            var calls:int = 0;
            var observe:Function = function(received:GameInputEvent):void
            {
                if (received.currentTarget === input && received.target === input && received.device == null) calls++;
            };
            input.addEventListener(event.type, observe);
            input.dispatchEvent(event);
            input.removeEventListener(event.type, observe);
            input.dispatchEvent(event);
            check(calls == 1 && clone !== event && !(clone is GameInputEvent) && clone.type == event.type, "Distribution ou clonage de GameInputEvent");
            return "Clonage hérité de Event, cible correcte et écouteur retiré";
        }
