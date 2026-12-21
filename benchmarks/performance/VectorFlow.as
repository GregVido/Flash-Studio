package {
    import flash.display.Sprite;
    import flash.external.ExternalInterface;
    import flash.text.TextField;
    import flash.text.TextFormat;
    import flash.utils.getTimer;
    import flash.utils.setTimeout;
    import flash.events.Event;

    public final class VectorFlow extends Sprite {
        include "Runner.as"

        private var items:Array = [];
        private var last:int;

        public function VectorFlow() {
            startBench("Vector flow", "3,072 moving sprites   /   120 measured frames   /   target 60 fps");
        }

        private function runWork():void {
            var palette:Array = [0x44F5D2, 0x7F9BFF, 0xFF983D, 0xE2E9FF];
            for (var i:int = 0; i < 3072; i++) {
                var dot:Sprite = new Sprite();
                dot.graphics.beginFill(palette[i % 4], 0.78);
                dot.graphics.drawCircle(0, 0, 2 + i % 6);
                dot.graphics.endFill();
                addChild(dot);
                items.push(dot);
            }
            output.text = "Animating…";
            addEventListener(Event.ENTER_FRAME, tick);
        }

        private function tick(event:Event):void {
            var now:int = getTimer();
            if (iteration > 30) timings.push(now - last);
            last = now;
            if (iteration == 150) {
                removeEventListener(Event.ENTER_FRAME, tick);
                var elapsed:int = 0;
                for (var j:int = 0; j < timings.length; j++) elapsed += timings[j];
                var checksum:int = 0;
                for (j = 0; j < items.length; j++) checksum += int(items[j].x) + int(items[j].y) * 31;
                signature = String(checksum);
                complete("120 frames     /     " + Math.round(1200000 / elapsed) / 10 + " fps");
                return;
            }
            for (var i:int = 0; i < 3072; i++) {
                var dot:Sprite = items[i];
                dot.x = 48 + (i * 43 + iteration * (2 + i % 7)) % 864;
                dot.y = 302 + Math.round(130 * Math.sin(i * 0.08 + iteration * 0.045 + dot.x * 0.003));
            }
            iteration++;
        }
    }
}
