        // Shared by all documents. Only the workload itself is timed.
        private var heading:TextField;
        private var info:TextField;
        private var output:TextField;
        private var timings:Array = [];
        private var signature:String = "";
        private var iteration:int = 0;

        private function label(x:int, y:int, size:int, color:uint, text:String):TextField {
            var field:TextField = new TextField();
            field.defaultTextFormat = new TextFormat("_sans", size, color, true);
            field.x = x;
            field.y = y;
            field.width = 880;
            field.height = size * 2;
            field.selectable = false;
            field.text = text;
            addChild(field);
            return field;
        }

        private function startBench(title:String, description:String):void {
            graphics.beginFill(0x0B1221);
            graphics.drawRect(0, 0, 960, 540);
            graphics.endFill();
            heading = label(36, 24, 16, 0x45F5D0, "FLASH STUDIO     /     PERFORMANCE");
            label(34, 56, 38, 0xF5F8FF, title);
            info = label(36, 114, 18, 0xB4C4DE, description);
            output = label(36, 470, 23, 0xFFB067, "Preparing…");
            signal("ready");
            setTimeout(begin, 800);
        }

        private function signal(message:String):void {
            if (ExternalInterface.available) {
                try { ExternalInterface.call("benchMark", message); }
                catch (ignored:Error) {}
            }
        }

        private function begin():void {
            signal("start");
            runWork();
        }

        private function complete(result:String):void {
            output.text = result;
            signal("done|" + timings.join(",") + "|" + signature);
        }
