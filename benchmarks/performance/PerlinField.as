package {
    import flash.display.Sprite;
    import flash.external.ExternalInterface;
    import flash.text.TextField;
    import flash.text.TextFormat;
    import flash.utils.getTimer;
    import flash.utils.setTimeout;
    import flash.display.Bitmap;
    import flash.display.BitmapData;

    public final class PerlinField extends Sprite {
        include "Runner.as"

        private var pixels:BitmapData = new BitmapData(1024, 576, false, 0);

        public function PerlinField() {
            startBench("Perlin field", "1,024 × 576 pixels   /   5 octaves   /   3 RGB channels");
            var preview:Bitmap = new Bitmap(pixels);
            preview.scaleX = 0.5;
            preview.scaleY = 0.5;
            preview.x = 224;
            preview.y = 158;
            addChild(preview);
        }

        private function runWork():void {
            var t:int = getTimer();
            pixels.perlinNoise(84, 48, 5, 314 + iteration, false, true, 7, false);
            var ms:int = getTimer() - t;
            if (iteration > 0) timings.push(ms);
            // Verify a grid after timing, including the final row and column.
            var hash:uint = 17;
            for (var j:int = 0; j < 256; j++) {
                hash = uint(hash * 31 + pixels.getPixel(Math.round((j % 16) * 1023 / 15), Math.round(int(j / 16) * 575 / 15)));
            }
            signature += String(hash) + "/";
            output.text = "Warm-up + " + iteration + " / 7";
            iteration++;
            if (iteration < 8) setTimeout(runWork, 60);
            else complete("Time in ms     " + timings.join("    "));
        }
    }
}
