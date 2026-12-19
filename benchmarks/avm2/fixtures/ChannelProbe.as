package {
    import flash.display.Sprite;
    import flash.events.Event;
    import flash.external.ExternalInterface;
    import flash.system.Worker;
    import flash.system.WorkerDomain;
    import flash.system.MessageChannel;
    import flash.utils.ByteArray;
    public class ChannelProbe extends Sprite {
        private var child:Worker;
        private var input:MessageChannel;
        private var output:MessageChannel;
        private var bytes:ByteArray;
        public function ChannelProbe() {
            if (Worker.current.isPrimordial) {
                child = WorkerDomain.current.createWorker(loaderInfo.bytes);
                input = child.createMessageChannel(Worker.current);
                output = Worker.current.createMessageChannel(child);
                child.setSharedProperty("mainToWorker", output);
                child.setSharedProperty("workerToMain", input);
                bytes = new ByteArray();
                bytes.writeByte(19);
                bytes.shareable = true;
                child.setSharedProperty("counter", bytes);
                input.addEventListener("channelMessage", response);
                child.start();
                output.send(21);
            } else {
                input = Worker.current.getSharedProperty("mainToWorker") as MessageChannel;
                output = Worker.current.getSharedProperty("workerToMain") as MessageChannel;
                bytes = Worker.current.getSharedProperty("counter") as ByteArray;
                input.addEventListener("channelMessage", answer);
            }
        }
        private function answer(event:Event):void {
            bytes[0] = int(bytes[0]) + 2;
            output.send(int(input.receive()));
        }
        private function response(event:Event):void {
            var n:int = int(input.receive());
            child.terminate();
            ExternalInterface.call("result", n + int(bytes[0]));
        }
    }
}
