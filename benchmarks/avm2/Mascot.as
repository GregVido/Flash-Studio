        private var robot:Sprite;
        private var robotBody:Sprite;
        private var robotEyes:Shape;
        private var robotArm:Shape;
        private var robotShadow:Shape;
        private var robotThruster:Shape;
        private var robotWaveUntil:int;

        private function addRobot():void
        {
            if (!robot) buildRobot();
            sidebar.addChild(robot);
        }

        private function robotPlate(host:Sprite, x:Number, y:Number, w:Number, h:Number, color:uint, radius:Number):Shape
        {
            var plate:Shape = new Shape();
            plate.graphics.beginFill(color);
            plate.graphics.drawRoundRect(0, 0, w, h, radius, radius);
            plate.graphics.endFill();
            plate.x = x;
            plate.y = y;
            host.addChild(plate);
            return plate;
        }

        private function buildRobot():void
        {
            robot = new Sprite();
            robot.name = "robotMascot";
            robot.x = 105;
            robot.y = 539;
            robot.buttonMode = true;
            robot.mouseChildren = false;
            robot.addEventListener(MouseEvent.CLICK, waveRobot);
            robotShadow = new Shape();
            robotShadow.graphics.beginFill(0x080F1A, 0.65);
            robotShadow.graphics.drawEllipse(-31, -5, 62, 10);
            robotShadow.graphics.endFill();
            robotShadow.y = 49;
            robot.addChild(robotShadow);

            robotBody = new Sprite();
            robot.addChild(robotBody);
            robotThruster = robotPlate(robotBody, -6, 25, 12, 16, AQUA, 11);
            robotPlate(robotBody, -10, 22, 20, 7, BLUE, 5);
            robotPlate(robotBody, -22, 0, 44, 25, BORDER, 14);
            robotPlate(robotBody, -19, 2, 38, 20, 0x233754, 12);
            robotPlate(robotBody, -6, 10, 12, 4, AMBER, 4);
            robotPlate(robotBody, -31, 4, 9, 15, BLUE, 7);
            robotArm = robotPlate(robotBody, 23, 5, 8, 24, BLUE, 8);

            robotPlate(robotBody, -2, -40, 4, 10, BLUE, 3);
            robotPlate(robotBody, -4, -44, 8, 8, AMBER, 8);
            robotPlate(robotBody, -35, -24, 11, 19, BLUE, 8);
            robotPlate(robotBody, 24, -24, 11, 19, BLUE, 8);
            robotPlate(robotBody, -30, -32, 60, 35, AQUA, 18);
            robotPlate(robotBody, -26, -28, 52, 27, 0x0B192B, 14);
            robotPlate(robotBody, -20, -25, 40, 2, 0x21425C, 2);
            robotEyes = new Shape();
            robotEyes.graphics.beginFill(AQUA);
            robotEyes.graphics.drawRoundRect(-13, -4, 7, 9, 6, 6);
            robotEyes.graphics.drawRoundRect(6, -4, 7, 9, 6, 6);
            robotEyes.graphics.endFill();
            robotEyes.y = -15;
            robotBody.addChild(robotEyes);
        }

        private function waveRobot(event:MouseEvent):void { robotWaveUntil = getTimer() + 1800; }

        private function animateRobot(milliseconds:int):void
        {
            if (!robot) return;
            var phase:Number = milliseconds * 0.0035;
            var hover:Number = Math.sin(phase);
            var blink:Number = (milliseconds % 3600) / 3600;
            robotBody.y = hover * 4;
            robotShadow.scaleX = 0.94 + hover * 0.10;
            robotThruster.alpha = 0.55 + 0.19 * Math.sin(phase * 2.4);
            robotEyes.scaleY = blink > 0.95 ? 0.12 + Math.abs(blink - 0.975) * 35 : 1;
            robotArm.rotation = milliseconds < robotWaveUntil ? -148 + 27 * Math.sin(phase * 5) : -10 - 8 * hover;
        }
