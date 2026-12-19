package {
    import flash.display.Sprite;
    import flash.display.Shape;
    import flash.events.Event;
    import flash.events.KeyboardEvent;
    import flash.events.MouseEvent;
    import flash.text.TextField;
    import flash.text.TextFormat;
    import flash.utils.getTimer;

    // All coordinates, simulation and drawing live in the movie.
    public class OrbitHop extends Sprite {
        private var haze:Shape = new Shape();
        private var dust:Shape = new Shape();
        private var feet:Shape = new Shape();
        private var halo:Shape = new Shape();
        private var rings:Shape = new Shape();
        private var landing:int;
        private var impact:Number;
        private var muted:Boolean;
        private var soundKey:Boolean;
        private var hop:HopTone = new HopTone();
        private var gem:GemTone = new GemTone();
        private var landSound:Touchdown = new Touchdown();
        private var portal:GateTone = new GateTone();
        private var respawn:FallTone = new FallTone();
        private var land:Sprite = new Sprite();
        private var sky:Sprite = new Sprite();
        private var player:Sprite = new Sprite();
        private var jet:Shape = new Shape();
        private var face:Sprite = new Sprite();
        private var gate:Sprite = new Sprite();
        private var banner:Sprite = new Sprite();
        private var spark:Shape = new Shape();
        private var pads:Array = [];
        private var cells:Array = [];
        private var collected:int;
        private var sector:int;
        private var px:Number;
        private var py:Number;
        private var vx:Number;
        private var vy:Number;
        private var floorIndex:int;
        private var grace:int;
        private var queued:int;
        private var held:Boolean;
        private var leftKey:Boolean;
        private var rightKey:Boolean;
        private var won:Boolean;
        private var tick:int;
        private var phase:int;
        private var last:int;
        private var carry:Number = 0;
        private var pulse:int;
        private var score:TextField;
        private var mission:TextField;
        private var hint:TextField;
        private var accent:uint;
        private var languageFR:Boolean;

        public function OrbitHop() {
            if (stage) init(null);
            else addEventListener(Event.ADDED_TO_STAGE,init);
        }

        private function init(e:Event):void {
            removeEventListener(Event.ADDED_TO_STAGE,init);
            languageFR = loaderInfo.parameters["lang"] == "fr";
            addChild(sky);
            addChild(haze);
            addChild(land);
            addChild(dust);
            addChild(rings);
            addChild(halo);
            addChild(gate);
            addChild(spark);
            addChild(player);
            drawRobot();
            box(graphics,0,0,960,540,0,0x0C1731,1);
            score = caption(this,"",760,24,176,23,0xFFE2A1,true);
            mission = caption(this,"",28,24,460,24,0xFFFFFF,true);
            hint = caption(this,"",27,492,915,17,0xE2EEFF,true);
            addChild(banner);
            stage.addEventListener(KeyboardEvent.KEY_DOWN,press);
            stage.addEventListener(KeyboardEvent.KEY_UP,release);
            stage.addEventListener(Event.DEACTIVATE,blur);
            stage.addEventListener(MouseEvent.MOUSE_DOWN,tap);
            addEventListener(Event.ENTER_FRAME,render);
            restart();
        }

        private function caption(host:Sprite,word:String,xp:int,yp:int,w:int,size:int,color:uint,bold:Boolean):TextField {
            var f:TextField = new TextField();
            f.defaultTextFormat = new TextFormat("Arial",size,color,bold);
            f.width = w;
            f.height = size + 22;
            f.selectable = false;
            f.mouseEnabled = false;
            f.x = xp;
            f.y = yp;
            f.text = word;
            host.addChild(f);
            return f;
        }

        private function box(g:*,x0:Number,y0:Number,w:Number,h:Number,r:Number,c:uint,a:Number):void {
            g.beginFill(c,a);
            g.drawRoundRect(x0,y0,w,h,r,r);
            g.endFill();
        }

        private function orb(g:*,x0:Number,y0:Number,r:Number,c:uint,a:Number):void {
            g.beginFill(c,a);
            g.drawCircle(x0,y0,r);
            g.endFill();
        }

        private function drawRobot():void {
            player.addChild(jet);
            player.addChild(face);
            var g:* = face.graphics;
            box(g,-10,-15,20,13,6,0x809BFA,1);
            box(g,-6,-12,12,4,3,0xFFAB5B,1);
            box(g,-2,-46,4,11,2,0xC5D8FD,1);
            orb(g,0,-46,4,0xFFAE50,1);
            box(g,-22,-32,44,13,6,0x6683EB,1);
            box(g,-18,-39,36,26,12,0xEFF9FF,1);
            box(g,-15,-36,30,20,10,0x11223F,1);
            box(g,-7,-31,5,9,5,0x4FFCE0,1);
            box(g,6,-31,5,9,5,0x4FFCE0,1);
            box(g,-17,-14,5,10,5,0xD6EEFF,1);
            box(g,12,-14,5,10,5,0xD6EEFF,1);
            face.addChild(feet);
            box(feet.graphics,-12,-5,9,5,4,0xE6F3FF,1);
            box(feet.graphics,3,-5,9,5,4,0xE6F3FF,1);
            box(g,-10,-35,7,2,2,0xC4F9FF,.45);
            orb(g,-1,-47,1.8,0xFFFFCE,1);
            orb(halo.graphics,0,0,17,0x0C1628,.42);
            halo.scaleY=.18;
            orb(jet.graphics,0,0,9,0x5CFFE1,0.25);
            box(jet.graphics,-3,-5,6,16,6,0x5CFFE1,1);
        }

        private function background():void {
            var g:* = sky.graphics;
            g.clear();
            var colors:Array = [0x303975,0x204F69,0x582D65];
            var warm:Array = [0xFFA36C,0x71F9DB,0xFF8FBD];
            var i:int;
            for (i=0;i<32;i++) {
                box(g,0,i*17,960,18,0,colors[sector],(i+2)/34);
            }
            for (i=1;i<110;i++) {
                orb(g,(i*193)%958,(i*i*73)%341,0.7+(i%4)*0.35,0xD2EAFF,0.25+(i%7)*0.1);
            }
            for (i=0;i<5;i++) {
                orb(g,690,178,153-i*15,warm[sector],0.037);
            }
            orb(g,690,178,86,warm[sector],1);
            orb(g,707,193,70,0xFC577C,0.29);
            orb(g,654,150,13,0xFFDC97,0.49);
            orb(g,678,135,6,0xFFDC97,0.49);
            g.lineStyle(5,0xFFE8B7,0.82);
            g.moveTo(606,181);
            g.curveTo(486,276,756,179);
            g.curveTo(885,127,774,141);
            g.lineStyle();
            for(var layer:int=0;layer<3;layer++) {
                g.beginFill([0x29315E,0x192449,0x101833][layer],1);
                g.moveTo(0,540);
                for (i=0;i<16;i++){
                    g.lineTo(i*70,310+layer*67-Math.cos(i*2.15+layer+sector)*40);
                }
                g.lineTo(960,540);
                g.endFill();
            }
            // Silhouettes and signal lights sit on a separate parallax plane.
            var far:* = haze.graphics;
            far.clear();
            for(i=0;i<28;i++){
                var bx:int=41*i-45;
                var top:int=387+(i*i*31+sector*47)%73;
                box(far,bx,top,38,478-top,5,0x111937,.8);
                box(far,bx+19,top-12,2,13,1,0x31426A,.85);
                orb(far,bx+20,top-13,2,accent,.8);
                for(var row:int=0;row<3;row++){
                    box(far,bx+6,top+7+row*7,8+(i*row)%11,3,1,accent,.12+(i+row)%3*.13);
                }
            }
            for(i=0;i<14;i++){
                var sx:int=(i*167+135)%1010;
                var sy:int=65+(i*i*47)%207;
                box(far,sx-4,sy,9,1,1,0xDEFFFF,.8);
                box(far,sx,sy-4,1,9,1,0xDEFFFF,.8);
            }
            box(g,0,480,960,60,0,0x091229,0.83);
            box(g,21,17,257,46,22,0x0B182F,0.93);
            box(g,733,17,206,46,22,0x0B182F,0.93);
        }

        private function restart():void {
            sector = 0;
            won = false;
            banner.visible = false;
            last = getTimer();
            tick = 0;
            blur(null);
            loadSector();
        }

        private function loadSector():void {
            while (land.numChildren > 0) land.removeChildAt(0);
            phase = 0;
            pulse = 0;
            landing = 0;
            dust.graphics.clear();
            pads = [];
            cells = [];
            collected = 0;
            accent = [0x40F4D1,0xFFE285,0xE3A0FF][sector];
            background();
            mission.text = " ORBIT HOP    /    0"+(sector+1);
            // Platform tuples are left, top, width, horizontal travel and collectible.
            var levels:Array = [
                [[30,415,157,0,0],[237,342,132,0,1],[438,271,122,0,1],[636,345,106,0,1],[805,263,128,0,0]],
                [[24,410,134,0,0],[207,324,113,30,1],[402,242,104,0,1],[590,329,128,50,1],[811,251,119,0,0]],
                [[26,398,122,0,0],[219,314,99,36,1],[402,230,96,0,1],[575,333,96,43,0],[732,258,79,0,1],[850,180,87,0,0]]
            ];
            var seq:Array = levels[sector];
            for (var i:int=0;i<seq.length;i++) {
                var a:Array = seq[i];
                makePad(a[0],a[1],a[2],a[3],a[4]);
            }
            gate.x = pads[pads.length-1].x + pads[pads.length-1].width0/2;
            gate.y = pads[pads.length-1].y-34;
            rings.x=gate.x; rings.y=gate.y;
            rings.graphics.clear();
            for(var k:int=0;k<12;k++) {
                var angle:Number=k*Math.PI/6;
                orb(rings.graphics,41*Math.cos(angle),41*Math.sin(angle),k%3==0?3:1.6,accent,0.85);
            }
            refresh();
            spawn();
        }

        private function makePad(x0:int,y0:int,w:int,travel:int,gem:int):void {
            var body:Sprite = new Sprite();
            body.x = x0; body.y = y0;
            var g:* = body.graphics;
            box(g,6,6,w-12,31,14,0x0B1125,1);
            box(g,16,28,w-32,15,12,0x141E3A,1);
            box(g,0,0,w,24,12,0x334775,1);
            box(g,0,0,w,8,7,accent,1);
            box(g,4,1,w-8,2,2,0xFFFFFF,0.64);
            for (var j:int=12;j<w-15;j+=14) {
                box(g,j,14,8,4,3,0x111D3D,1);
            }
            box(g,w/2-12,33,24,4,4,accent,0.72);
            if(travel>0){
                // The dashed rail shows how far a moving platform can travel.
                for(var mark:int=-travel;mark<=w+travel;mark+=12)
                    box(land.graphics,x0+mark,y0+12,6,2,1,0xFFCB82,.68);
                box(g,9,26,9,5,2,0xFFAB54,1);
                box(g,w-18,26,9,5,2,0xFFAB54,1);
            }
            pads.push({x:x0,y:y0,startX:x0,width0:w,travel:travel,body:body});
            if(gem){
                var item:Sprite=new Sprite();
                orb(item.graphics,0,0,24,0xFFB05F,0.13);
                orb(item.graphics,0,0,17,0xFFB05F,0.22);
                box(item.graphics,-10,-10,20,20,5,0xFFD379,1);
                box(item.graphics,-6,-6,9,9,3,0xFFFAE3,1);
                box(item.graphics,-8,6,15,2,2,0xF99245,1);
                box(item.graphics,6,-8,2,13,2,0xFFF9BD,1);
                orb(item.graphics,0,-18,2,0xFFF2C8,1);
                item.x = w/2;
                item.y = -43;
                item.rotation = 45;
                body.addChild(item);
                cells.push(item);
            }
            land.addChild(body);
        }

        private function refresh():void {
            score.text = (languageFR ? "ÉNERGIE   " : "ENERGY    ")+collected+" / 3";
            var open:Boolean = collected==3;
            var g:* = gate.graphics;
            g.clear();
            var color:uint = open ? accent : 0x879DDF;
            orb(g,0,0,37,color,0.19);
            orb(g,0,0,31,color,1);
            orb(g,0,0,26,0x17224A,1);
            if(open){
                g.lineStyle(5,color,1);
                g.moveTo(-5,-10);g.lineTo(6,0);g.lineTo(-5,10);g.lineStyle();
                hint.text = languageFR ? "PORTAIL OUVERT   /   Traverse l’anneau" : "PORTAL OPEN   /   Enter the ring";
            } else {
                box(g,-6,-11,12,15,10,color,1);
                box(g,-3,-8,6,12,4,0x17224A,1);
                box(g,-10,-2,20,13,5,color,1);
                hint.text = languageFR ? "Récupère les 3 cristaux pour ouvrir le portail.     ←   →   Déplacement      Espace   Saut" :
                    "Collect the 3 crystals to open the portal.     ←   →   Move      Space   Jump";
            }
        }

        private function spawn():void {
            px=84; py=pads[0].y; vx=0; vy=0; floorIndex=0;
            queued=0; grace=6;
            player.x=px; player.y=py;
        }

        private function press(e:KeyboardEvent):void {
            var k:int=e.keyCode;
            if(k==77){
                if(!soundKey)muted=!muted;
                soundKey=true;
                return;
            }
            if(k==82){restart();return;}
            if(k==37 || k==65 || k==81) leftKey=true;
            if(k==39 || k==68) rightKey=true;
            if(k==38 || k==32 || k==87 || k==90){
                if(!held) {
                    if(won) restart();
                    else queued=8;
                }
                held=true;
            }
        }
        private function release(e:KeyboardEvent):void {
            var k:int=e.keyCode;
            if(k==77)soundKey=false;
            if(k==37 || k==65 || k==81) leftKey=false;
            if(k==39 || k==68) rightKey=false;
            if(k==38 || k==32 || k==87 || k==90) held=false;
        }
        private function blur(e:Event):void {
            leftKey=false;rightKey=false;held=false;queued=0;soundKey=false;
        }
        private function tap(e:MouseEvent):void {
            if(won) restart();
            else queued=8;
        }

        private function step():void {
            tick++;
            phase++;
            var i:int;
            var pad:Object;
            var platformSpeed:Number=0;
            if(landing>0)landing--;
            for (i=0;i<pads.length;i++) {
                pad=pads[i];
                if(pad.travel>0) {
                    var anchor:Number=pad.x;
                    pad.x=pad.startX+Math.sin(phase*0.026+i)*pad.travel;
                    pad.body.x=pad.x;
                    if(floorIndex==i) {
                        platformSpeed=pad.x-anchor;
                        px+=platformSpeed;
                    }
                }
            }

            var target:Number=0;
            if(rightKey)target+=5.2;
            if(leftKey)target-=5.2;
            // Strong ground braking, lighter steering and drag while airborne.
            var response:Number=floorIndex>=0 ? (target==0 ? .43 : .32) : .20;
            vx+=(target-vx)*response;
            px=Math.max(14,Math.min(946,px+vx));
            if(floorIndex>=0)grace=6;
            else if(grace>0)grace--;
            if(queued>0 && grace>0) {
                vx+=platformSpeed;
                vy=-12.3;
                landing=0;
                if(!muted)hop.play();
                grace=0;
                queued=0;
            }
            if(queued>0)queued--;
            var prev:Number=py;
            // Hold jump to feather the descent with the thruster.
            var gliding:Boolean=held && vy>0;
            vy=Math.min(gliding ? 6.5 : 15,vy+(gliding ? .42 : .58));
            py+=vy;
            floorIndex=-1;
            // A platform catches the feet only when crossing its top on descent.
            if(vy>=0) {
                for(i=0;i<pads.length;i++) {
                    pad=pads[i];
                    if(prev<=pad.y && py>=pad.y && px>pad.x-9 && px<pad.x+pad.width0+9) {
                        if(vy>3){
                            impact=Math.min(1,vy/12);
                            landing=13;
                            dust.x=px;
                            dust.y=pad.y;
                            if(!muted)landSound.play();
                        }
                        py=pad.y;vy=0;floorIndex=i;break;
                    }
                }
            }
            if(py>570){
                if(!muted)respawn.play();
                spawn();
            }

            for(i=0;i<cells.length;i++){
                var cell:Sprite=cells[i];
                if(cell.visible){
                    cell.y=-41+Math.sin(phase*0.06+i)*5;
                    cell.rotation=45+8*Math.sin(phase*.07+i);
                    if(Math.abs(cell.parent.x+cell.x-px)<30 && Math.abs(cell.parent.y+cell.y-py+22)<38) {
                        cell.visible=false;
                        collected++;
                        if(!muted)gem.play();
                        spark.x=cell.parent.x+cell.x;
                        spark.y=cell.parent.y+cell.y;
                        pulse=21;
                        refresh();
                    }
                }
            }
            if(collected==3 && Math.abs(px-gate.x)<28 && Math.abs(py-gate.y-30)<45){
                if(!muted)portal.play();
                if(sector<2) {sector++;loadSector();}
                else finish();
            }
            if(pulse>0)pulse--;
        }

        private function finish():void {
            won=true;
            banner.visible=true;
            if(banner.numChildren==0){
                box(banner.graphics,0,0,960,540,0,0x03081C,0.65);
                box(banner.graphics,210,157,540,217,40,0x152746,1);
                box(banner.graphics,246,193,54,6,6,0x40F4D1,1);
                caption(banner,languageFR?"Mission accomplie !":"Mission complete!",245,217,490,40,0xEEEEFF,true);
                caption(banner,languageFR?"9 cristaux   /   Espace pour rejouer":"9 crystals   /   Space to play again",246,291,470,22,0x40F4D1,true);
            }
        }

        private function render(e:Event):void {
            var now:int=getTimer();
            carry+=Math.min(80,now-last);
            last=now;
            while(carry>=1000/60){
                if(!won)step();
                carry-=1000/60;
            }
            player.x=px;
            player.y=py;
            face.y=1.6*Math.sin(tick*0.09);
            face.rotation=vx*1.6;
            haze.x=24-px*.05;
            feet.rotation=floorIndex>=0 ? Math.sin(tick*.47)*vx*2.7 : -vx;
            var squash:Number=landing>5 ? Math.sin((13-landing)*Math.PI/8)*impact*.21 : 0;
            face.scaleX=1+squash;
            face.scaleY=1-squash;
            halo.visible=floorIndex>=0;
            halo.x=px;
            halo.y=py+2;
            rings.rotation=phase*(collected==3 ? 2 : .38);
            jet.visible=vy<0 || (held && vy>0);
            if(landing>0 || dust.visible)dust.graphics.clear();
            dust.visible=landing>0;
            if(landing>0){
                var age:Number=(13-landing)/13;
                for(var fleck:int=0;fleck<8;fleck++){
                    var dx:Number=(7+(16+3*(fleck%4))*age)*(fleck<4 ? -1 : 1);
                    var dy:Number=-Math.sin(age*Math.PI)*(5+(fleck%3)*6)*impact;
                    orb(dust.graphics,dx,dy,2.7*(1-age),accent,1-age);
                }
            }
            jet.scaleY=0.85+Math.sin(tick*1.4)*0.23;
            gate.scaleX=1+Math.sin(tick*0.07)*0.05;
            gate.scaleY=gate.scaleX;
            if(pulse>0){
                spark.graphics.clear();
                var radius:Number=9+(21-pulse)*1.8;
                for(var i:int=0;i<8;i++){
                    var a:Number=i*Math.PI/4+tick*.03;
                    orb(spark.graphics,Math.cos(a)*radius,Math.sin(a)*radius,pulse/5,0xFFE593,1);
                }
            } else if(spark.visible)spark.graphics.clear();
            spark.visible=pulse>0;
        }
    }
}
