package {
    import flash.display.Sprite;
    import flash.external.ExternalInterface;
    import flash.text.TextField;
    import flash.text.TextFormat;
    import flash.utils.getTimer;
    import flash.utils.setTimeout;
    import flash.utils.ByteArray;

    public final class HeapArena extends Sprite {
        include "Runner.as"

        private var buffers:Array = [];

        public function HeapArena() {
            startBench("Byte arena", "16 buffers   /   8 MiB each   /   write and verify every 4 KiB page");
        }

        private function runWork():void {
            var sum:Number = 0;
            var t:int = getTimer();
            for (var i:int = 0; i < 16; i++) {
                var bytes:ByteArray = new ByteArray();
                bytes.length = 8388608;
                for (var p:int = 0; p < 8388608; p += 4096) {
                    bytes.position = p;
                    bytes.writeUnsignedInt(uint(p + i + 1));
                }
                buffers.push(bytes);
            }
            for (i = 0; i < 16; i++) {
                bytes = buffers[i];
                for (p = 0; p < 8388608; p += 4096) {
                    bytes.position = p;
                    sum += bytes.readUnsignedInt();
                }
            }
            timings.push(getTimer() - t);
            signature = String(sum);
            signal("held");
            for (i = 0; i < 16; i++) {
                graphics.beginFill(0x7F9BFF, 0.45 + i / 30);
                graphics.drawRoundRect(40 + i * 55, 188, 46, 218, 10, 10);
                graphics.endFill();
            }
            output.text = "128 MiB held     /     " + timings[0] + " ms";
            setTimeout(releaseBuffers, 1000);
        }

        private function releaseBuffers():void {
            for (var i:int = 0; i < buffers.length; i++) buffers[i].clear();
            buffers.length = 0;
            signal("released");
            setTimeout(finish, 1250);
        }

        private function finish():void {
            complete("16 buffers cleared     /     write and read " + timings[0] + " ms");
        }
    }
}
