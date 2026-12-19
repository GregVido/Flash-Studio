        private function addNetworkServiceJobs():void
        {
            addProbe(1, "net-group", "Groupes de pairs", "Encodage binaire du nom et des options", groupOptionsProbe);
            addProbe(1, "net-encode", "Adresses multicast", "IPv4, port et autorisations UTF-8", groupAddressProbe);
            addProbe(1, "net-request", "Requête HTTP", "Empreinte SHA-256 et conservation des paramètres", requestDigestProbe);
            addProbe(1, "net-context", "Contexte JPEG", "Domaines, options de décodage et paramètres de chargement", jpegContextProbe);
            addProbe(1, "net-file", "Sélection multiple", "État avant le premier choix de fichiers", fileListProbe);
            addProbe(1, "net-system", "Capacités du lecteur", "Processeur, résolution et chaîne de capacités", systemCapabilitiesProbe);
            addProbe(1, "net-worker", "Domaine de workers", "Propriété partagée et présence du worker principal", workerStateProbe);
            addProbe(1, "net-stream", "Flux de données", "Réglages indépendants du transport", streamSettingsProbe);
        }

        private function groupOptionsProbe():String
        {
            var spec:GroupSpecifier = new GroupSpecifier("lab");
            spec.minGroupspecVersion = 1;
            spec.routingEnabled = true;
            spec.postingEnabled = true;
            var encoded:String = spec.groupspecWithoutAuthorizations();
            check(encoded == "G:01000103040e6c616200", encoded);
            check(spec.authorizations() == "" && spec.groupspecWithAuthorizations() == encoded, "Autorisation inattendue");
            spec.makeUnique();
            check(spec.groupspecWithoutAuthorizations() != encoded, "Identifiant inchangé");
            return encoded;
        }

        private function groupAddressProbe():String
        {
            var address:String = GroupSpecifier.encodeIPMulticastAddressSpec("239.1.2.3", 9000);
            check(address == "070aef0102032328", address);
            var auth:String = GroupSpecifier.encodePostingAuthorization("é");
            check(auth == "0317c3a9", auth);
            check(GroupSpecifier.encodePublishAuthorization("a") == "021561", "Autorisation de publication");
            return address + " / " + auth;
        }

        private function requestDigestProbe():String
        {
            var request:URLRequest = new URLRequest("example/asset");
            var digest:String = "0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef";
            request.digest = digest;
            check(request.digest == digest.toUpperCase() && request.url == "example/asset", "Empreinte SHA-256 ou URL incorrecte");
            return request.digest.substr(0, 16);
        }

        private function jpegContextProbe():String
        {
            var domain:ApplicationDomain = ApplicationDomain.currentDomain;
            var context:JPEGLoaderContext = new JPEGLoaderContext(0.75, true, domain);
            check(context.deblockingFilter == 0.75 && context.checkPolicyFile, "Options du décodeur");
            check(context.applicationDomain == domain && context.securityDomain == null, "Domaine incorrect");
            context.parameters = {n:17};
            context.allowCodeImport = false;
            check(context.parameters.n == 17 && !context.allowCodeImport, "Paramètres altérés");
            return context.imageDecodingPolicy;
        }

        private function fileListProbe():String
        {
            var files:FileReferenceList = new FileReferenceList();
            check(files.fileList == null, "Sélection initiale incorrecte");
            return "0";
        }

        private function systemCapabilitiesProbe():String
        {
            check(Capabilities.cpuAddressSize == 32 || Capabilities.cpuAddressSize == 64, "Taille des adresses");
            check(Capabilities.screenDPI > 0 && Capabilities.serverString.indexOf("R=") >= 0, "Résolution absente");
            check(System.totalMemoryNumber >= 0 && System.vmVersion.length > 0, "Informations système");
            return "CPU / DPI / VM";
        }

        private function workerStateProbe():String
        {
            var worker:Worker = Worker.current;
            check(worker.isPrimordial && worker.state == "running", "État du worker principal");
            var key:String = "bench.shared.value";
            worker.setSharedProperty(key, 123);
            check(worker.getSharedProperty(key) == 123, "Propriété partagée");
            worker.setSharedProperty(key, null);
            check(WorkerDomain.current.listWorkers().length >= 1, "Domaine vide");
            return worker.state;
        }

        private function streamSettingsProbe():String
        {
            var connection:NetConnection = new NetConnection();
            connection.connect(null);
            var stream:NetStream = new NetStream(connection);
            stream.audioReliable = false;
            stream.videoReliable = true;
            stream.dataReliable = true;
            check(!stream.audioReliable && stream.videoReliable && stream.dataReliable, "Fiabilité des canaux");
            stream.close();
            connection.close();
            return "audio / video / data";
        }
