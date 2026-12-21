package {
    import flash.display.Sprite;
    import flash.external.ExternalInterface;
    import flash.text.TextField;
    import flash.text.TextFormat;
    import flash.utils.getTimer;
    import flash.utils.setTimeout;
    import flash.display.BitmapData;
    import flash.geom.Rectangle;

    public final class AtlasMemory extends Sprite {
        include "Runner.as"

        private var sheets:Array = [];

        public function AtlasMemory() {
            startBench("Texture atlas", "32 RGBA bitmaps   /   1,024 × 1,024 pixels   /   128 MiB of pixels");
        }

        private function runWork():void {
            var area:Rectangle = new Rectangle(128, 128, 768, 768);
            var border:Rectangle = new Rectangle(0, 0, 1024, 1024);
            var sum:Number = 0;
            var t:int = getTimer();
            for (var i:int = 0; i < 32; i++) {
                var image:BitmapData = new BitmapData(1024, 1024, true, 0);
                image.fillRect(border, uint(0xFF112233 + i * 256));
                image.fillRect(area, uint(0xFF44C0A0 + i));
                sum += image.getPixel(0, 0) + image.getPixel(512, 512);
                sheets.push(image);
            }
            timings.push(getTimer() - t);
            signature = String(sum);
            signal("held");
            for (i = 0; i < 32; i++) {
                graphics.beginFill(0x44F5D2, 0.4 + i / 56);
                graphics.drawRoundRect(40 + i % 8 * 111, 170 + int(i / 8) * 70, 99, 58, 12, 12);
                graphics.endFill();
            }
            output.text = "128 MiB allocated     /     " + timings[0] + " ms";
            setTimeout(releaseSheets, 1000);
        }

        private function releaseSheets():void {
            for (var i:int = 0; i < sheets.length; i++) sheets[i].dispose();
            sheets.length = 0;
            signal("released");
            setTimeout(finish, 1250);
        }

        private function finish():void {
            complete("32 bitmaps disposed     /     allocation " + timings[0] + " ms");
        }
    }
}
