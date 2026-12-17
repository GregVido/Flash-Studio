        private function addInputFocusJobs():void
        {
            addProbe(2, "input-focus-flags", "Focus et tabulation", "Valeurs initiales, bouton, saisie et héritage", inputFocusFlags);
            addProbe(2, "input-focus-events", "Événements de tabulation", "Propagation, erreurs et options de Stage", inputFocusEvents);
        }

        private function inputFocusFlags():String
        {
            var container:Sprite = new Sprite();
            var field:TextField = new TextField();
            var button:SimpleButton = new SimpleButton();
            container.addChild(field);
            container.addChild(button);
            check(container.tabChildren && !container.tabEnabled && !container.doubleClickEnabled && container.tabIndex == -1 &&
                container.focusRect == null && !container.needsSoftKeyboard && !container.requestSoftKeyboard() &&
                container.softKeyboardInputAreaOfInterest == null && button.tabEnabled && !field.tabEnabled,
                "Options initiales du clavier et des objets interactifs");
            container.buttonMode = true;
            field.type = "input";
            check(container.tabEnabled && field.tabEnabled, "Bouton ou champ actif");
            container.tabEnabled = false;
            container.tabChildren = false;
            container.focusRect = true;
            container.doubleClickEnabled = true;
            var area:Rectangle = new Rectangle(1, 2, 3, 4);
            container.softKeyboardInputAreaOfInterest = area;
            check(!container.tabEnabled && field.tabEnabled && container.focusRect === true &&
                container.doubleClickEnabled && container.softKeyboardInputAreaOfInterest === area, "Options explicites");
            container.focusRect = 1;
            check(container.focusRect === false, "Valeur de focus non booléenne");
            return "Navigation activée pour un bouton ou un champ de saisie, valeurs explicites conservées";
        }

        private function inputFocusEvents():String
        {
            var parentView:Sprite = new Sprite();
            var child:Sprite = new Sprite();
            parentView.addChild(child);
            var events:Array = [];
            var listener:Function = function(event:Event):void
            {
                if (event.target === child && event.currentTarget === parentView) events.push(event.type);
            };
            parentView.addEventListener(Event.TAB_CHILDREN_CHANGE, listener);
            parentView.addEventListener(Event.TAB_ENABLED_CHANGE, listener);
            parentView.addEventListener(Event.TAB_INDEX_CHANGE, listener);
            child.tabChildren = false;
            child.tabEnabled = true;
            child.tabIndex = 0;
            var badIndex:int = 0, stageIndex:int = 0, stageRectangle:int = 0;
            try { child.tabIndex = -4; } catch (error:Error) { badIndex = error.errorID; }
            try { stage.tabIndex = 2; } catch (error2:Error) { stageIndex = error2.errorID; }
            try { stage.focusRect = true; } catch (error3:Error) { stageRectangle = error3.errorID; }
            var old:Boolean = stage.stageFocusRect;
            stage.stageFocusRect = false;
            var succeeded:Boolean = !stage.stageFocusRect;
            stage.stageFocusRect = old;
            check(events.join(",") == "tabChildrenChange,tabEnabledChange,tabIndexChange" &&
                badIndex == 2027 && stageIndex == 2071 && stageRectangle == 2071 && child.tabIndex == 0 && succeeded,
                [events.join(","), badIndex, stageIndex, stageRectangle, child.tabIndex, succeeded].join(" / "));
            return "Événements remontés aux parents, erreurs Flash 2027 et 2071, rectangle de scène réglable";
        }
