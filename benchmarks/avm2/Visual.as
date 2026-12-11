        private var orbitGuides:Shape;

        private function animate(event:Event):void
        {
            now = getTimer();
            frameCount++;
            var elapsed:int = now - fpsStart;
            if (elapsed >= 500)
            {
                var rate:Number = frameCount * 1000 / elapsed;
                measuredFps = rate;
                fpsText.text = rate.toFixed(1) + " i/s · cible 60";
                var bytes:Number = memoryUsage();
                memoryText.text = bytes >= 0 ? "Mémoire · " + (bytes / 1048576).toFixed(1) + " Mio" : "Mémoire · indisponible";
                samples.push(rate);
                if (samples.length > 42) samples.shift();
                fpsStart = now;
                frameCount = 0;
            }
            if (art)
                drawOrbit(art.graphics, now / 1000);
            animateRobot(now);
        }

        private function drawOrbitGuides(g:*):void
        {
            for (var i:int = 0; i < 8; i++)
            {
                g.lineStyle(1, BORDER, 0.6 - i * 0.055);
                g.drawEllipse(-184 + i * 15, -72 + i * 5, 368 - i * 30, 144 - i * 10);
            }
        }

        private function drawOrbit(g:*, time:Number):void
        {
            g.clear();
            var i:int;
            var turn:Number = 0.454 + time * 0.646;
            var tilt:Number = 0.419 + time * 0.227;
            var cosTurn:Number = Math.cos(turn), sinTurn:Number = Math.sin(turn);
            var cosTilt:Number = Math.cos(tilt), sinTilt:Number = Math.sin(tilt);
            var points:Array = [];
            var front:Array = [0, 1, 3, 2, 0];
            var back:Array = [4, 5, 7, 6, 4];
            for (i = 0; i < 8; i++)
            {
                var vx:Number = i & 1 ? 46 : -46, vy:Number = i & 2 ? 46 : -46, vz:Number = i & 4 ? 46 : -46;
                var xTurn:Number = vx * cosTurn + vz * sinTurn;
                var zTurn:Number = vz * cosTurn - vx * sinTurn;
                var yTilt:Number = vy * cosTilt - zTurn * sinTilt;
                var projection:Number = 220 / (220 + vy * sinTilt + zTurn * cosTilt);
                points.push(new Point(xTurn * projection, yTilt * projection));
            }
            g.lineStyle(1, BLUE, 0.8);
            outlineCube(g, points, back);
            g.lineStyle(2, AQUA, 0.95);
            outlineCube(g, points, front);
            g.lineStyle(1, AQUA, 0.56);
            for (i = 0; i < 4; i++)
            {
                g.moveTo(points[i].x, points[i].y);
                g.lineTo(points[i + 4].x, points[i + 4].y);
            }
            g.lineStyle();
            for (i = 0; i < 3; i++)
            {
                var angle:Number = time * (0.72 + i * 0.09) + i * 2.094;
                var x:Number = Math.cos(angle) * (139 + i * 13);
                var y:Number = Math.sin(angle) * (44 + i * 6);
                g.beginFill(i == 1 ? AMBER : AQUA, 0.14);
                g.drawCircle(x, y, 13);
                g.endFill();
                g.beginFill(i == 1 ? AMBER : AQUA);
                g.drawCircle(x, y, 3.5);
                g.endFill();
            }
            g.lineStyle(1, BLUE, 0.75);
            for (i = 0; i < samples.length; i++)
            {
                var sx:Number = -216 + i * 3.4;
                var sy:Number = 96 - Math.min(75, Number(samples[i])) * 0.3;
                if (i == 0) g.moveTo(sx, sy);
                else g.lineTo(sx, sy);
            }
            g.lineStyle();
        }

        private function outlineCube(g:*, points:Array, indices:Array):void
        {
            g.moveTo(points[indices[0]].x, points[indices[0]].y);
            for (var i:int = 1; i < indices.length; i++)
                g.lineTo(points[indices[i]].x, points[indices[i]].y);
        }
