        private function addSpriteDraggingJobs():void
        {
            addProbe(2, "input-drag-detached", "Glisser-déposer hors scène", "Limites, points tactiles absents et cible initiale", detachedDragProbe);
            addProbe(2, "input-touch-mode", "Modes de saisie tactile", "Détection du périphérique et retour à la souris", touchModeProbe);
        }

        private function detachedDragProbe():String
        {
            var sprite:Sprite = new Sprite();
            sprite.x = 32;
            sprite.y = 18;
            check(sprite.dropTarget == null, "Cible initiale d’un sprite détaché");
            sprite.startDrag(true, new Rectangle(2, 4, 8, 10));
            sprite.stopDrag();
            sprite.startTouchDrag(4321, false);
            sprite.stopTouchDrag(4321);
            check(sprite.x == 32 && sprite.y == 18, "Sprite détaché déplacé à " + sprite.x + ", " + sprite.y);
            return "Cible initiale vide et coordonnées inchangées hors de la liste d’affichage";
        }

        private function touchModeProbe():String
        {
            var mode:String = Multitouch.inputMode;
            cleanup = function():void { Multitouch.inputMode = mode; };
            Multitouch.inputMode = MultitouchInputMode.NONE;
            check(Multitouch.inputMode == MultitouchInputMode.NONE, "Retour à la souris");
            check(typeof Multitouch.supportsTouchEvents == "boolean" && typeof Multitouch.supportsGestureEvents == "boolean",
                "Types des capacités tactiles");
            if (Multitouch.supportsTouchEvents)
            {
                Multitouch.inputMode = MultitouchInputMode.TOUCH_POINT;
                check(Multitouch.maxTouchPoints > 0 && Multitouch.inputMode == MultitouchInputMode.TOUCH_POINT,
                    "Mode tactile et nombre de contacts");
            }
            if (!Multitouch.supportsGestureEvents) check(Multitouch.supportedGestures == null, "Liste des gestes indisponibles");
            return "Mode souris et capacités tactiles cohérents avec le périphérique";
        }
