package {
    import flash.display.Sprite;
    import flash.display.Shape;
    import flash.events.Event;
    import flash.events.MouseEvent;
    import flash.events.KeyboardEvent;
    import flash.utils.getTimer;

    // A polar drawing instrument. Pointer position changes the geometry.
    public class Prism extends Sprite {
        private var chime:PrismTone = new PrismTone();
        private var muted:Boolean;
        private var soundKey:Boolean;
        private var ink:Shape = new Shape();
        private var theme:int=0;
        private var lastTime:int;
        private var active:Boolean=false;
        private var frequency:Number=5;
        private var spread:Number=68;

        public function Prism(){
            if(stage) init(null);
            else addEventListener(Event.ADDED_TO_STAGE,init);
        }

        private function init(e:Event):void {
            removeEventListener(Event.ADDED_TO_STAGE,init);
            graphics.beginFill(0x080D20);
            graphics.drawRect(0,0,960,540);
            graphics.endFill();
            for(var i:int=0;i<180;i++){
                graphics.beginFill(0x8CB2FF,0.18);
                graphics.drawCircle((41*i)%960,(i*i*31)%540,1.3);
                graphics.endFill();
            }
            addChild(ink);
            ink.x=480;
            ink.y=270;
            stage.addEventListener(MouseEvent.MOUSE_MOVE,move);
            stage.addEventListener(MouseEvent.MOUSE_DOWN,change);
            stage.addEventListener(KeyboardEvent.KEY_DOWN,audio);
            stage.addEventListener(KeyboardEvent.KEY_UP,audio);
            addEventListener(Event.ENTER_FRAME,draw);
        }

        private function move(e:MouseEvent):void {
            active=true;
            frequency=3+Math.floor(Math.max(0,Math.min(959,e.stageX))/120);
            spread=14+Math.max(0,Math.min(540,e.stageY))*0.155;
        }

        private function audio(e:KeyboardEvent):void {
            if(e.keyCode!=77)return;
            if(!soundKey && e.type==KeyboardEvent.KEY_DOWN)muted=!muted;
            soundKey=e.type==KeyboardEvent.KEY_DOWN;
        }

        private function change(e:MouseEvent):void {
            theme=(theme+1)%3;
            if(!muted)chime.play();
            move(e);
        }

        private function draw(e:Event):void {
            var now:int=getTimer();
            if(now-lastTime<29)return;
            lastTime=now;
            var time:Number=now*0.0007;
            var palettes:Array=[[0x51FFE0,0x3BA4FF,0xA883FF],[0xFFCA78,0xFF7987,0xFF47BE],[0xD4FF58,0x51FFE0,0xFFF9DC]];
            var colors:Array=palettes[theme];
            var g:* =ink.graphics;
            g.clear();
            if(!active)spread=61+14*Math.sin(time);
            var count:int=156;
            for(var k:int=0;k<16;k++){
                var angle:Number=k*0.054+time*0.19;
                g.lineStyle(2,colors[int(k/6)],0.8);
                for(var j:int=0;j<=count;j++){
                    var t:Number=Math.PI*2*j/count;
                    var r:Number=117+spread*Math.cos(frequency*t+Math.sin(time+k*0.12))+24*Math.sin(t*3+time+k*0.2);
                    var xp:Number=r*Math.cos(t+angle)*1.46;
                    var yp:Number=r*Math.sin(t+angle);
                    if(j==0)g.moveTo(xp,yp);
                    else g.lineTo(xp,yp);
                }
            }
        }
    }
}
