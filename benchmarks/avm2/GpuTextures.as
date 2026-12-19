        private function shaderFilterProbe():String
        {
            var kernel:Shader = new Shader(kernelProgram(true));
            var filter:ShaderFilter = new ShaderFilter(kernel);
            filter.leftExtension = 2;
            filter.rightExtension = 5;
            filter.topExtension = 1;
            filter.bottomExtension = 3;
            var input:BitmapData = new BitmapData(4, 4, true, 0xff556688);
            var output:BitmapData = new BitmapData(16, 16, true, 0xff0000ff);
            try
            {
                var bounds:Rectangle = input.generateFilterRect(input.rect, filter);
                check(filter.shader === kernel && bounds.equals(new Rectangle(-2, -1, 11, 8)), "Mauvaises limites du filtre");
                output.applyFilter(input, input.rect, new Point(4, 4), filter);
                check(output.getPixel32(2, 3) == 0xff556688 && output.getPixel32(4, 4) == 0xff556688 &&
                    output.getPixel32(7, 7) == 0 && output.getPixel32(1, 3) == 0xff0000ff, "Filtre décalé");
            }
            finally { input.dispose(); output.dispose(); }
            return "Source de 4 × 4, sortie de 11 × 8 et marge transparente";
        }

        private function uploadGpuData(vertices:VertexBuffer3D, indices:IndexBuffer3D, tex:Texture,
            cube:CubeTexture, rect:RectangleTexture, source:BitmapData):ByteArray
        {
            var data:ByteArray = new ByteArray();
            data.endian = Endian.LITTLE_ENDIAN;
            data.writeInt(-1);
            for each (var coord:Number in [-0.8,-0.8,0.5, 0,0.8,0.5, 0.8,-0.8,0.5]) data.writeFloat(coord);
            vertices.uploadFromByteArray(data, 4, 0, 3);
            data.writeShort(0);
            data.writeShort(1);
            data.writeShort(2);
            indices.uploadFromByteArray(data, 40, 0, 3);
            data.position = 0;
            for (var i:int = 0; i < 16; ++i) data.writeUnsignedInt(0xff00cc44);
            for (i = 0; i < 6; ++i)
            {
                if (i % 2) cube.uploadFromByteArray(data, 0, i);
                else cube.uploadFromBitmapData(source, i);
            }
            rect.uploadFromBitmapData(source);
            rect.uploadFromByteArray(data, 0);
            tex.uploadFromBitmapData(source);
            tex.uploadFromByteArray(data, 0);
            return data;
        }

        // ATF v0, one mip level. Each DXT1 block is opaque red, with no PVRTC or ETC fallback.
        private function rawBlocks(faces:int):ByteArray
        {
            var bytes:ByteArray = new ByteArray();
            bytes.writeUTFBytes("ATF");
            bytes.writeByte(0);
            bytes.writeByte(0);
            bytes.writeByte(4 + 17 * faces);
            bytes.writeByte(faces == 6 ? 0x83 : 3);
            bytes.writeByte(2);
            bytes.writeByte(2);
            bytes.writeByte(1);
            for (var face:int = 0; face < faces; face++)
            {
                bytes.writeShort(0);
                bytes.writeByte(8);
                bytes.writeUnsignedInt(0x00f80000);
                bytes.writeUnsignedInt(0);
                bytes.writeUnsignedInt(0);
                bytes.writeShort(0);
            }
            bytes.position = 0;
            return bytes;
        }

        private function gpuVideo(gpu:Context3D):String
        {
            if (!Context3D.supportsVideoTexture || gpu.driverInfo.indexOf("Software") == 0)
            {
                finish("skip", "Texture vidéo indisponible · " + gpu.driverInfo);
                return null;
            }
            gpu.configureBackBuffer(64, 64, 0, false);
            var movie:VideoTexture = gpu.createVideoTexture();
            check(movie.videoWidth == 0 && movie.videoHeight == 0, "Dimensions vidéo sans source");
            var connection:NetConnection = new NetConnection();
            var stream:NetStream;
            var release:Function = cleanup;
            var job:Object = activeJob;
            cleanup = function():void
            {
                movie.attachNetStream(null);
                movie.dispose();
                if (stream) stream.close();
                connection.close();
                release();
            };
            movie.addEventListener(VideoTextureEvent.RENDER_STATE, function(event:VideoTextureEvent):void
            {
                if (job !== activeJob) return;
                finish(movie.videoWidth == 64 && movie.videoHeight == 48 ? "pass" : "fail",
                    movie.videoWidth + " × " + movie.videoHeight + " · " + event.status);
            });
            connection.addEventListener(NetStatusEvent.NET_STATUS, function(event:NetStatusEvent):void
            {
                if (job !== activeJob || event.info.code != "NetConnection.Connect.Success") return;
                stream = new NetStream(connection);
                stream.client = {onMetaData:function(info:Object):void {}};
                stream.soundTransform = new SoundTransform(0);
                stream.checkPolicyFile = true;
                movie.attachNetStream(stream);
                stream.play(NETWORK + "/probe.mp4");
            });
            connection.connect(null);
            return null;
        }

        private function gpuTextures(gpu:Context3D):String
        {
            gpu.enableErrorChecking = true;
            gpu.configureBackBuffer(64, 64, 0, true);
            var vertex:ByteArray = agalHeader(false);
            agalMove(vertex, 3, 0, 0);
            agalMove(vertex, 4, 1, 0);
            var fragment:ByteArray = agalHeader(true);
            // tex oc, v0, fs0 <2d,nearest,clamp,mipnone>
            fragment.writeUnsignedInt(0x28);
            fragment.writeUnsignedInt(0x030f0000);
            fragment.writeUnsignedInt(0xe4000000);
            fragment.writeUnsignedInt(4);
            fragment.writeUnsignedInt(0);
            fragment.writeUnsignedInt(5);
            vertex.position = fragment.position = 0;
            var program:Program3D = gpu.createProgram();
            var vertices:VertexBuffer3D = gpu.createVertexBuffer(3, 3);
            var indices:IndexBuffer3D = gpu.createIndexBuffer(3);
            var source:BitmapData = new BitmapData(4, 4, false, 0xff004488);
            var pixels:BitmapData = new BitmapData(64, 64, true, 0);
            var tex:Texture = gpu.createTexture(4, 4, "bgra", false);
            var target:Texture = gpu.createTexture(16, 16, "bgra", true);
            var cube:CubeTexture = gpu.createCubeTexture(4, "bgra", false);
            var rect:RectangleTexture = gpu.createRectangleTexture(4, 4, "bgra", false);
            var compressed:Texture = gpu.createTexture(4, 4, "compressed", false);
            var compressedCube:CubeTexture = gpu.createCubeTexture(4, "compressed", false);
            try
            {
                program.upload(vertex, fragment);
                var data:ByteArray = uploadGpuData(vertices, indices, tex, cube, rect, source);
                gpu.setProgram(program);
                gpu.setVertexBufferAt(0, vertices, 0, "float3");
                gpu.setBlendFactors("one", "zero");
                gpu.setStencilReferenceValue(3);
                gpu.setStencilActions("frontAndBack", "always", "set");
                gpu.setProgramConstantsFromMatrix("vertex", 1, new Matrix3D(), true);
                gpu.setProgramConstantsFromByteArray("fragment", 0, 1, data, 0);
                gpu.setProgramConstantsFromVector("vertex", 0, Vector.<Number>([0.5, 0.5, 0, 1]));
                gpu.setSamplerStateAt(0, "clamp", "nearest", "mipnone");
                gpu.setTextureAt(0, tex);
                gpu.clear(0, 0, 0, 1, 1, 0, Context3DClearMask.ALL);
                gpu.drawTriangles(indices);
                gpu.drawToBitmapData(pixels);
                check(pixels.getPixel(32,32) == 0x00cc44, "Lecture BGRA " + pixels.getPixel(32,32).toString(16));
                gpu.setRenderToTexture(target, true);
                gpu.clear(1, 0, 0, 1);
                gpu.setRenderToBackBuffer();
                gpu.setTextureAt(0, target);
                gpu.clear(0, 0, 0, 1);
                gpu.drawTriangles(indices);
                gpu.drawToBitmapData(pixels);
                check(pixels.getPixel(32,32) == 0xff0000 && pixels.getPixel(1,1) == 0, "Seconde passe incorrecte");
                compressed.uploadCompressedTextureFromByteArray(rawBlocks(1), 0);
                compressedCube.uploadCompressedTextureFromByteArray(rawBlocks(6), 0);
                fragment.position = fragment.length - 4;
                fragment.writeUnsignedInt(0x105);
                vertex.position = fragment.position = 0;
                program.upload(vertex, fragment);
                gpu.setProgram(program);
                gpu.setTextureAt(0, compressed);
                gpu.clear(0, 0, 0, 1);
                gpu.drawTriangles(indices);
                gpu.drawToBitmapData(pixels);
                check(pixels.getPixel(32,32) == 0xff0000, "Décodage DXT1 incorrect");
                gpu.setTextureAt(0, null);
                gpu.present();
            }
            finally
            {
                compressed.dispose();
                compressedCube.dispose();
                cube.dispose();
                rect.dispose();
                target.dispose();
                tex.dispose();
                source.dispose();
                pixels.dispose();
                program.dispose();
                indices.dispose();
                vertices.dispose();
            }
            return "BGRA, cible et DXT1 vérifiés · " + gpu.totalGPUMemory + " octets alloués";
        }
