package {
    import flash.display.Sprite;
    import flash.external.ExternalInterface;
    import flash.text.TextField;
    import flash.text.TextFormat;
    import flash.utils.getTimer;
    import flash.utils.setTimeout;

    public final class OrbitMath extends Sprite {
        include "Runner.as"

        public function OrbitMath() {
            startBench("Orbit math", "4,194,304 softened gravity calculations   /   7 timed batches");
        }

        private function force(x:Number, y:Number, z:Number):Number {
            var r:Number = x * x + y * y + z * z + 0.125;
            var w:Number = 1.0 / Math.sqrt(r);
            return (x + 2.0 * y + 3.0 * z) * w * w * w;
        }

        private function runWork():void {
            var result:Number = 0;
            var t:int = getTimer();
            for (var i:int = 0; i < 4194304; i++) {
                result += force((i & 255) / 128.0 - 1, (i >> 8 & 127) / 64.0 - 1, (i >> 15) / 128.0);
            }
            var ms:int = getTimer() - t;
            if (iteration > 0) timings.push(ms);
            signature += String(Math.round(result * 1000)) + "/";
            graphics.beginFill(0x44F5D2);
            graphics.drawRoundRect(38 + iteration * 111, 206, 100, 194, 14, 14);
            graphics.endFill();
            label(45 + iteration * 111, 284, 18, 0x081522, ms + " ms");
            output.text = "Warm-up + " + iteration + " / 7";
            iteration++;
            if (iteration < 8) setTimeout(runWork, 60);
            else complete("Time in ms     " + timings.join("    "));
        }
    }
}
