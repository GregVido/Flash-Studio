        private function addAccessibilityJobs():void
        {
            addProbe(2, "display-accessibility-properties", "Propriétés d’accessibilité", "Libellés, visibilité et portée d’un objet", accessibilityPropertiesProbe);
            addProbe(2, "display-accessibility-implementation", "Implémentation d’accessibilité", "Valeurs par défaut et erreurs des méthodes à redéfinir", accessibilityImplementationProbe);
            addProbe(2, "display-metadata", "Métadonnées d’affichage", "Identité et indépendance du contenu", displayMetadataProbe);
        }

        private function accessibilityPropertiesProbe():String
        {
            var info:AccessibilityProperties = new AccessibilityProperties();
            var graphic:Shape = new Shape();
            var sprite:Sprite = new Sprite();
            check(info.name == "" && info.description == "" && info.shortcut == "" &&
                !info.forceSimple && !info.noAutoLabeling && !info.silent, "Valeurs initiales d’accessibilité");
            check(graphic.accessibilityProperties == null && sprite.accessibilityProperties == null, "État initial des objets");
            graphic.accessibilityProperties = info;
            sprite.accessibilityProperties = info;
            info.name = "Commandes";
            info.description = "Raccourcis de la scène";
            info.shortcut = "Ctrl+F";
            info.forceSimple = true;
            info.noAutoLabeling = true;
            info.silent = true;
            check(graphic.accessibilityProperties === info && sprite.accessibilityProperties === info &&
                sprite.accessibilityProperties.name == "Commandes" && graphic.accessibilityProperties.silent,
                "Les propriétés ne sont pas partagées");
            graphic.accessibilityProperties = null;
            check(graphic.accessibilityProperties == null && sprite.accessibilityProperties === info, "Retrait local des propriétés");
            return "Libellés, raccourci et options de visibilité partagés entre objets";
        }

        private function accessibilityImplementationProbe():String
        {
            var implementation:AccessibilityImplementation = new AccessibilityImplementation();
            var sprite:Sprite = new Sprite();
            check(implementation.errno == 0 && !implementation.stub && implementation.get_accName(0) == null &&
                implementation.get_accFocus() == 0 && !implementation.isLabeledBy(new Rectangle()),
                "Contrat de base de l’implémentation");
            check(implementation.getChildIDArray() == null && implementation.accLocation(0) == null &&
                implementation.get_accSelection() == null && implementation.get_accDefaultAction(0) == null &&
                implementation.get_accValue(0) == null, "Informations optionnelles d’une implémentation vide");
            implementation.accDoDefaultAction(0);
            implementation.accSelect(0, 0);
            implementation.stub = true;
            implementation.errno = 15;
            sprite.accessibilityImplementation = implementation;
            check(sprite.accessibilityImplementation === implementation && implementation.errno == 15 &&
                implementation.stub, "L’implémentation doit rester affectée par référence");
            var roleError:int = 0;
            var stateError:int = 0;
            try { implementation.get_accRole(0); } catch (role:Error) { roleError = role.errorID; }
            try { implementation.get_accState(0); } catch (state:Error) { stateError = state.errorID; }
            check(roleError == 2143 && stateError == 2144, "Erreurs des méthodes abstraites");
            sprite.accessibilityImplementation = null;
            check(sprite.accessibilityImplementation == null, "Implémentation toujours présente après retrait");
            return "Implémentation par référence et erreurs 2143 et 2144 vérifiées";
        }

        private function displayMetadataProbe():String
        {
            var left:Sprite = new Sprite();
            var right:Shape = new Shape();
            var data:Object = {title:"Calque", count:3};
            check(left.metaData == null && right.metaData == null, "Valeur initiale des métadonnées");
            left.metaData = data;
            right.metaData = data;
            data.count = 4;
            check(left.metaData === data && right.metaData === data && left.metaData.count == 4,
                "Métadonnées copiées ou écrasées");
            var rejected:int = 0;
            try { right.metaData = null; } catch (invalid:Error) { rejected = invalid.errorID; }
            check(rejected == 2004 && right.metaData === data, "Affectation invalide et conservation des métadonnées");
            check(nativeTimeline.metaData.caption == "Timeline" && nativeTimeline.metaData.version == 1,
                "Métadonnées AMF3 d’une balise PlaceObject4");
            return "Objet conservé par référence, erreur 2004 et lecture de la timeline";
        }
