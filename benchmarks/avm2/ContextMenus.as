        private function addContextMenuJobs():void
        {
            addProbe(2, "context-menu-options", "Options du menu contextuel", "Valeurs initiales et contrôle des commandes", menuOptionsProbe);
            addProbe(2, "context-menu-clone", "Copie du menu contextuel", "Entrées, options et écouteurs indépendants", menuCloneProbe);
            addProbe(2, "context-menu-events", "Événements du menu contextuel", "Menu attaché, propriétaire et cible du clic", menuEventsProbe);
        }

        private function menuBuiltInSignature(items:ContextMenuBuiltInItems):String
        {
            return [items.forwardAndBack, items.loop, items.play, items.print, items.quality, items.rewind, items.save, items.zoom].join(",");
        }

        private function menuClipboardSignature(items:ContextMenuClipboardItems):String
        {
            return [items.clear, items.copy, items.cut, items.paste, items.selectAll].join(",");
        }

        private function menuOptionsProbe():String
        {
            var menu:ContextMenu = new ContextMenu();
            var built:ContextMenuBuiltInItems = menu.builtInItems;
            var clipboard:ContextMenuClipboardItems = menu.clipboardItems;
            check(ContextMenu.isSupported && menu.customItems.length == 0 && menu.link == null && !menu.clipboardMenu,
                "Valeurs initiales du menu");
            check(menuBuiltInSignature(built) == "true,true,true,true,true,true,true,true" &&
                menuClipboardSignature(clipboard) == "false,false,false,false,true", "Commandes initiales");
            menu.hideBuiltInItems();
            check(menu.builtInItems === built && menuBuiltInSignature(built) == "false,false,false,false,false,false,false,false",
                "Réglages masqués sur le même objet");
            built.zoom = true;
            clipboard.cut = true;
            clipboard.clear = true;
            var builtCopy:ContextMenuBuiltInItems = built.clone();
            var clipboardCopy:ContextMenuClipboardItems = clipboard.clone();
            check(builtCopy !== built && menuBuiltInSignature(builtCopy) == "false,false,false,false,false,false,false,true" &&
                clipboardCopy !== clipboard && menuClipboardSignature(clipboardCopy) == "true,false,true,false,true",
                "Copies indépendantes des commandes");
            menu.customItems = null;
            check(menu.customItems == null, "Suppression du tableau d’entrées");
            return "Options initiales, masquage, réactivation et copies vérifiés";
        }

        private function menuCloneProbe():String
        {
            var menu:ContextMenu = new ContextMenu();
            var item:ContextMenuItem = new ContextMenuItem("Inspecter", true, false, false);
            var second:ContextMenuItem = new ContextMenuItem("Afficher les mesures");
            second.addEventListener(ContextMenuEvent.MENU_ITEM_SELECT, menuUnusedListener);
            menu.customItems.push(item, second);
            menu.clipboardMenu = true;
            menu.clipboardItems.copy = true;
            menu.builtInItems.zoom = false;
            menu.link = new URLRequest("https://example.invalid/info");
            var copy:ContextMenu = menu.clone() as ContextMenu;
            var firstCopy:ContextMenuItem = copy.customItems[0] as ContextMenuItem;
            var secondCopy:ContextMenuItem = copy.customItems[1] as ContextMenuItem;
            check(copy !== menu && copy.customItems !== menu.customItems && firstCopy !== item && secondCopy !== second &&
                !secondCopy.hasEventListener(ContextMenuEvent.MENU_ITEM_SELECT), "Clonage des entrées ou des écouteurs");
            check(firstCopy.caption == "Inspecter" && firstCopy.separatorBefore && !firstCopy.enabled && !firstCopy.visible &&
                secondCopy.caption == "Afficher les mesures" && !secondCopy.separatorBefore && secondCopy.enabled && secondCopy.visible,
                "Valeurs des entrées clonées");
            check(copy.clipboardMenu && copy.clipboardItems !== menu.clipboardItems && copy.clipboardItems.copy &&
                copy.builtInItems !== menu.builtInItems && !copy.builtInItems.zoom && copy.link === menu.link, "Options du clone");
            firstCopy.caption = "Modifier";
            check(item.caption == "Inspecter", "Le clone a changé l’original");
            return "Entrées, états et options copiés, lien URL partagé, écouteurs absents du clone";
        }

        private function menuUnusedListener(event:ContextMenuEvent):void {}

        private function menuEventsProbe():String
        {
            var holder:Sprite = new Sprite();
            var clicked:SimpleButton = new SimpleButton();
            var field:TextField = new TextField();
            var menu:ContextMenu = new ContextMenu();
            var item:ContextMenuItem = new ContextMenuItem("Inspecter");
            holder.addChild(clicked);
            holder.addChild(field);
            check(holder.contextMenu == null && clicked.contextMenu == null && field.contextMenu == null, "Menu initial");
            holder.contextMenu = menu;
            clicked.contextMenu = menu;
            field.contextMenu = menu;
            var oldDefault:Boolean = stage.showDefaultContextMenu;
            var stageMenuError:int = 0;
            try { stage.contextMenu = menu; }
            catch (error:Error) { stageMenuError = error.errorID; }
            stage.showDefaultContextMenu = false;
            var defaultsHidden:Boolean = !stage.showDefaultContextMenu;
            stage.showDefaultContextMenu = oldDefault;
            check(holder.contextMenu === menu && clicked.contextMenu === menu && field.contextMenu === menu &&
                stage.contextMenu == null && stageMenuError == 2071 && defaultsHidden, "Menus sur les objets d’affichage");
            var opening:ContextMenuEvent = new ContextMenuEvent(ContextMenuEvent.MENU_SELECT, false, false, clicked, holder);
            var selection:ContextMenuEvent = new ContextMenuEvent(ContextMenuEvent.MENU_ITEM_SELECT, false, false, clicked, holder);
            var copied:ContextMenuEvent = opening.clone() as ContextMenuEvent;
            check(copied !== opening && copied.contextMenuOwner === holder && copied.mouseTarget === clicked &&
                !copied.isMouseTargetInaccessible && !copied.bubbles, "Données clonées de l’événement");
            var received:Array = [];
            var listener:Function = function(event:ContextMenuEvent):void
            {
                if (event.mouseTarget === clicked && event.contextMenuOwner === holder && event.currentTarget === event.target)
                    received.push(event.target === menu ? "menu" : "item");
            };
            menu.addEventListener(ContextMenuEvent.MENU_SELECT, listener);
            item.addEventListener(ContextMenuEvent.MENU_ITEM_SELECT, listener);
            menu.dispatchEvent(opening);
            item.dispatchEvent(selection);
            check(received.join(",") == "menu,item", received.join(","));
            field.contextMenu = null;
            check(field.contextMenu == null && holder.contextMenu === menu, "Détachement d’un menu");
            return "Menus sur les objets interactifs, erreur 2071 sur la scène, cibles et ordre des événements vérifiés";
        }
