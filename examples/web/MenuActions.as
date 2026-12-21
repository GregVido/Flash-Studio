package {
    import flash.display.Sprite;
    import flash.events.ContextMenuEvent;
    import flash.events.MouseEvent;
    import flash.text.TextField;
    import flash.ui.ContextMenu;
    import flash.ui.ContextMenuItem;

    // Right-click the card. The command belongs to its parent, not the painted child.
    public class MenuActions extends Sprite {
        private var card:Sprite = new Sprite();
        private var spot:Sprite = new Sprite();
        private var label:TextField = new TextField();
        private var action:ContextMenuItem = new ContextMenuItem("Increment");
        private var count:int = 0;
        private var opened:int = 0;

        public function MenuActions() {
            graphics.beginFill(0x102038);
            graphics.drawRect(0, 0, 960, 540);
            addChild(card);
            card.addChild(spot);
            spot.graphics.beginFill(0x116958);
            spot.graphics.drawRect(40, 40, 400, 200);
            label.width = 390;
            label.textColor = 0xffffff;
            label.x = 60;
            label.y = 90;
            label.mouseEnabled = false;
            card.addChild(label);
            var menu:ContextMenu = new ContextMenu();
            menu.hideBuiltInItems();
            menu.customItems.push(new ContextMenuItem("Disabled action", false, false));
            menu.customItems.push(new ContextMenuItem("Hidden action", false, true, false));
            menu.customItems.push(action);
            var reset:ContextMenuItem = new ContextMenuItem("Reset count", true);
            menu.customItems.push(reset);
            menu.addEventListener(ContextMenuEvent.MENU_SELECT, prepare);
            action.addEventListener(ContextMenuEvent.MENU_ITEM_SELECT, increment);
            reset.addEventListener(ContextMenuEvent.MENU_ITEM_SELECT, clearCount);
            card.contextMenu = menu;
            label.text = "Right-click the green card";
            var blocked:Sprite = new Sprite();
            blocked.graphics.beginFill(0x9c3546);
            blocked.graphics.drawRect(40, 260, 400, 110);
            blocked.addEventListener(MouseEvent.CONTEXT_MENU, cancelMenu);
            addChild(blocked);
        }

        private function cancelMenu(e:MouseEvent):void {
            e.preventDefault();
            label.text = "Cancelled";
        }

        private function prepare(e:ContextMenuEvent):void {
            opened++;
            action.caption = "Increment " + (count + 1);
            if (e.contextMenuOwner !== card || e.mouseTarget !== spot) action.caption = "Wrong target";
        }

        private function increment(e:ContextMenuEvent):void {
            if (e.contextMenuOwner === card && e.mouseTarget === spot && e.target === action && e.currentTarget === action) {
                count++;
                label.text = "Count " + count + " / opened " + opened;
            } else label.text = "Incorrect event";
        }

        private function clearCount(e:ContextMenuEvent):void {
            count = 0;
            label.text = "Reset";
        }
    }
}
