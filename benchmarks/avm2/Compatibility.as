        private function addCompatibilityJobs():void
        {
            addProbe(1, "as3-number-edges", "Limites numériques", "NaN, zéro signé, uint et comparaisons", numberEdgesProbe);
            addProbe(1, "as3-sort-flags", "Options de tri Array", "Tri numérique, index d’origine et unicité", arrayOptionsProbe);
            addProbe(1, "as3-array-members", "API Array", "Constantes statiques, insertion, retrait et tri par propriété", arrayMembersProbe);
            addProbe(1, "as3-class-prototype", "Métaclasse et prototypes", "Définitions par nom, longueurs et héritage de prototype", classPrototypeProbe);
            addProbe(1, "as3-date-regexp", "Propriétés Date et RegExp", "Accesseurs UTC, modes s et x et curseur RegExp", dateRegExpProbe);
            addProbe(1, "as3-error-classes", "Erreurs ActionScript", "Identité, message et identifiant d’ArgumentError et de DefinitionError", errorClassesProbe);
            addProbe(1, "as3-vector-fixed", "Vector à taille fixe", "Longueur, indice invalide et état conservé", fixedVectorProbe);
            addProbe(1, "as3-dictionary-objects", "Clés objet Dictionary", "Identité, énumération et suppression", dictionaryObjectsProbe);
            addProbe(1, "as3-xml-namespaces", "Navigation par espace de noms", "QName, Namespace, attributs et deux URI", xmlNamespacesProbe);
            addProbe(1, "as3-xml-copy", "Copie et mutations XML", "appendChild, prependChild et indépendance de la copie", xmlCopyProbe);
            addProbe(1, "as3-xml-settings", "Configuration et édition XML", "Espaces, commentaires, insertion et remplacement d’enfants", xmlSettingsProbe);
            addProbe(1, "api-bytearray-eof", "Erreur de fin de ByteArray", "EOFError hérite de IOError et reçoit le bon identifiant", endOfFileProbe);
            addProbe(1, "api-bytearray-encoding", "Encodages et copie ByteArray", "UTF-8, caractère accentué et destination à un décalage", multibyteProbe);
            addProbe(1, "api-amf0", "Sérialisation AMF0", "Tableau, référence partagée et cycle", amf0Probe);
            addProbe(1, "api-reflection", "Définitions et réflexion", "ApplicationDomain, classe native et classe convertie", reflectionProbe);
            addProbe(1, "api-platform-constants", "Constantes du lecteur", "Valeurs de quatre paquets et métadonnées des touches", platformConstantsProbe);
            addProbe(1, "api-platform-static", "Constantes d’API multimédia", "Accès direct et réflexion sur NetStream et TextLine", platformStaticProbe);
            addProbe(1, "api-platform-contracts", "Classes de base et interfaces", "DisplayObject, événements et flux binaires", platformContractsProbe);
            addProbe(1, "api-legacy-xml", "XML classique", "Analyse, espace de noms, index et manipulation des nœuds", legacyXmlProbe);
            addProbe(1, "api-e4x-navigation", "Navigation E4X", "Enfants par index, contenu et parents", e4xNavigationProbe);
            addProbe(1, "api-locale-collation", "Langues et classement", "Identifiant, majuscule turque et tri numérique", localeCollationProbe);
            addProbe(1, "api-locale-numbers", "Nombres localisés", "Groupement personnalisé, chiffres arabes et analyse avec indices", localizedNumbersProbe);
            addProbe(1, "api-locale-currency-date", "Devises et dates", "Montant et symbole, date UTC et motif personnalisé", localizedCurrencyDateProbe);
            addProbe(1, "api-number-classes", "Classes numériques", "Réflexion de Number, uint, int et fonctions mathématiques", numericClassesProbe);
            addProbe(1, "api-capabilities", "Capacités du lecteur", "Langue, écran et disponibilité audio", capabilitiesProbe);
            addProbe(1, "api-url-variables", "Paramètres d’URL", "Décodage UTF-8, valeurs répétées et en-tête HTTP", urlVariablesProbe);

            addProbe(2, "api-event-phases", "Phases et priorité d’événement", "Capture, cible, remontée, prévention et clone", eventPhasesProbe);
            addProbe(2, "api-bitmap-vector", "Pixels par Vector", "Lecture ARGB, écriture groupée et indépendance de la copie", bitmapVectorProbe);
            addProbe(2, "api-bitmap-bytes", "Pixels par ByteArray", "Ordre ARGB et déplacement exact du curseur", bitmapBytesProbe);
            addProbe(2, "api-round-corners", "Coins indépendants", "Rectangle arrondi, pixel intérieur et angle transparent", roundCornersProbe);
            addProbe(2, "api-stylesheet", "Feuilles de style Flash", "Conversion en TextFormat puis remplacement d’un sélecteur", stylesheetProbe);
            addProbe(2, "api-loader-bytes", "Image chargée depuis la mémoire", "Loader.loadBytes et taille d’un PNG 2 × 1", loaderBytesProbe, true, false, 4500);

            addProbe(3, "api-point-rectangle", "Points et rectangles", "Copie, inflation, intersection, union et point polaire", pointRectangleProbe);
            addProbe(3, "api-matrix-composition", "Composition de Matrix 2D", "Ordre des matrices, vecteur sans translation et inverse", matrixCompositionProbe);
            addProbe(3, "api-vector3d", "Opérations Vector3D", "Produits, angle, distance et projection homogène", vector3DProbe);
            addProbe(3, "api-matrix3d-array", "Transformations 3D par lot", "Deux sommets, vecteur direction et inversion de matrice", matrix3DBatchProbe);
            addProbe(3, "api-matrix3d-copy", "Copie de matrices 3D", "Colonnes, lignes et tampon transposé à un décalage", matrix3DCopyProbe);
            addProbe(3, "api-matrix3d-decompose", "Décomposition des matrices 3D", "Angles d’Euler, axe-angle, quaternion et déterminant", matrix3DDecomposeProbe);
            addProbe(3, "api-matrix3d-interpolate", "Interpolation 3D", "Rotation la plus courte et translation au milieu du parcours", matrix3DInterpolateProbe);
            addProbe(3, "api-project-vectors", "Projection 3D par lot", "Deux sommets projetés et profondeur UVT", projectVectorsProbe);
        }

        private function platformConstantsProbe():String
        {
            var keyboard:Object = getDefinitionByName("flash.ui.Keyboard");
            var snapping:Object = getDefinitionByName("flash.display.PixelSnapping");
            var digits:Object = getDefinitionByName("flash.globalization.NationalDigitsType");
            var eventType:Object = getDefinitionByName("flash.events.MouseEvent");
            check(keyboard["A"] === 65 && keyboard["F12"] === 123 && keyboard["KEYNAME_UPARROW"] === "Up" &&
                snapping["NEVER"] === "never" && digits["EUROPEAN"] === 48 && eventType["DOUBLE_CLICK"] === "doubleClick",
                "Valeur de constante différente du SDK");
            check(snapping === PixelSnapping && digits === NationalDigitsType,
                "La définition directe diffère de la définition obtenue par réflexion");
            check(reflectMembers(describeType(keyboard))["#A"] === true, "La réflexion ne trouve pas la constante Keyboard.A");
            return "Touches, PixelSnapping, chiffres Unicode et événement doubleClick";
        }

        private function capabilitiesProbe():String
        {
            check(Capabilities.language.length > 0 && Capabilities.screenResolutionX > 0 && Capabilities.screenResolutionY > 0,
                "La langue ou les dimensions de l’écran sont indisponibles");
            check(typeof Capabilities.hasAudio == "boolean", "La capacité audio n’est pas booléenne");
            return Capabilities.language + " · " + Capabilities.screenResolutionX + " × " + Capabilities.screenResolutionY;
        }

        private function platformStaticProbe():String
        {
            var stream:Object = getDefinitionByName("flash.net.NetStream");
            var line:Object = getDefinitionByName("flash.text.engine.TextLine");
            check(stream["CONNECT_TO_FMS"] === "connectToFMS" && line["MAX_LINE_WIDTH"] === 1000000,
                "Les constantes de ces classes doivent être lisibles");
            check(NetStream.CONNECT_TO_FMS === stream["CONNECT_TO_FMS"], "Accès divergent à la même constante");
            check(reflectMembers(describeType(stream))["#CONNECT_TO_FMS"] === true,
                "La constante NetStream manque dans la réflexion");
            return "Constantes NetStream et TextLine";
        }

        private function platformContractsProbe():String
        {
            var display:Object = getDefinitionByName("flash.display.DisplayObject");
            var input:Object = getDefinitionByName("flash.utils.IDataInput");
            var sprite:Sprite = new Sprite();
            var bytes:ByteArray = new ByteArray();
            var writer:IDataOutput = bytes as IDataOutput;
            var reader:IDataInput = bytes as IDataInput;
            check(sprite is DisplayObjectContainer && sprite is IEventDispatcher && new Shape() is IBitmapDrawable,
                "Conformité incorrecte aux classes de la liste d’affichage");
            check(reader != null && writer != null && !(sprite is IDataInput), "Conformité incorrecte aux flux binaires");
            writer.writeShort(4660);
            bytes.position = 0;
            check(reader.readUnsignedShort() === 4660, "Valeur binaire modifiée par les interfaces");
            var displayDescription:XML = describeType(display).child("factory")[0];
            var inputDescription:XML = describeType(input).child("factory")[0];
            check(reflectMembers(displayDescription)["#x"] === true &&
                reflectMembers(inputDescription)["#readUnsignedShort"] === true, "Métadonnées des contrats incomplètes");
            return "Sprite, Shape et ByteArray reconnus par leurs contrats";
        }

        private function legacyXmlProbe():String
        {
            var document:XMLDocument = new XMLDocument();
            document.ignoreWhite = true;
            document.parseXML('<?xml version="1.0"?><p:root xmlns:p="urn:lab">\n<item id="A">A &amp; B</item></p:root>');
            var root:XMLNode = document.firstChild;
            var item:XMLNode = root.firstChild;
            check(root.localName == "root" && root.prefix == "p" && root.namespaceURI == "urn:lab" &&
                document.idMap["A"] === item && item.firstChild.nodeValue == "A & B", "Analyse XML classique incorrecte");
            var copy:XMLNode = item.cloneNode(true);
            copy.attributes.id = "B";
            root.insertBefore(copy, item);
            check(document is XMLNode && root.childNodes.length == 2 && copy.nextSibling === item &&
                item.previousSibling === copy && copy.firstChild.nodeType == XMLNodeType.TEXT_NODE, "Copie ou insertion XML incorrecte");
            copy.removeNode();
            check(copy.parentNode == null && root.firstChild === item && document.toString().indexOf("A &amp; B") >= 0,
                "Retrait ou échappement XML incorrect");
            return "Lecture, copie, insertion et sérialisation XML classique";
        }

        private function e4xNavigationProbe():String
        {
            var root:XML = <root><left/><right>valeur</right></root>;
            var child:XML = root.child(1)[0];
            check(child.childIndex() == 1 && child.nodeKind() == "element" && child.hasSimpleContent() &&
                root.hasComplexContent() && child.parent().contains(root), "Navigation ou contenu E4X incorrect");
            return "L’enfant d’index 1 retrouve son parent";
        }

        private function deviceReflectionProbe():String
        {
            var audio:Object = getDefinitionByName("flash.media.SoundChannel");
            var gpu:Object = getDefinitionByName("flash.display3D.Context3D");
            var source:XML = describeType(audio).child("factory")[0];
            var context:XML = describeType(gpu).child("factory")[0];
            check(reflectMembers(source)["#position"] === true && reflectMembers(source)["#stop"] === true &&
                reflectMembers(context)["#configureBackBuffer"] === true && reflectMembers(context)["#drawTriangles"] === true,
                "La réflexion dépend de l’activation d’un périphérique");
            return "API SoundChannel et Context3D disponibles pour l’inspection";
        }

        private function localeCollationProbe():String
        {
            var locale:LocaleID = new LocaleID("zh-Hant-TW");
            var tools:StringTools = new StringTools("tr-TR");
            var order:Collator = new Collator("en-US");
            order.numericComparison = true;
            order.ignoreCase = true;
            check(locale.getLanguage() == "zh" && locale.getScript() == "Hant" && locale.getRegion() == "TW" &&
                new LocaleID("ar").isRightToLeft(), "Décomposition ou sens de lecture de la langue incorrect");
            var upper:String = tools.toUpperCase("i");
            var lower:String = tools.toLowerCase("I");
            var numeric:int = order.compare("p2", "p10");
            var foldsCase:Boolean = order.equals("ABC", "abc");
            check(upper == "İ" && lower == "ı" && order.compare("abeille", "bourdon") < 0 && foldsCase,
                "Casse ou collation incorrecte · " + upper + " · " + lower + " · " + numeric + " · " + foldsCase);
            check(Collator.getAvailableLocaleIDNames().length > 0, "Aucune langue disponible pour le classement");
            return "Casse turque et ordre alphabétique · ordre p2/p10 : " + numeric;
        }

        private function localizedNumbersProbe():String
        {
            var formatter:NumberFormatter = new NumberFormatter("en-US");
            formatter.decimalSeparator = ".";
            formatter.groupingSeparator = ",";
            formatter.groupingPattern = "3;*";
            formatter.negativeNumberFormat = 1;
            formatter.useGrouping = true;
            formatter.trailingZeros = true;
            formatter.fractionalDigits = 2;
            var text:String = formatter.formatNumber(-1234.5);
            var parsed:NumberParseResult = formatter.parse("Q" + text + "Z");
            check(text == "-1,234.50" && parsed.value == -1234.5 && parsed.startIndex == 1 && parsed.endIndex == 10,
                "Format ou indices d’analyse incorrects · " + text + " · " + parsed.startIndex + "–" + parsed.endIndex);
            formatter.digitsType = NationalDigitsType.ARABIC_INDIC;
            var digits:String = formatter.formatInt(123);
            check(digits == "١٢٣.٠٠" && formatter.parseNumber(digits) == 123, "Aller-retour des chiffres arabes incorrect · " + digits);
            return text + " · " + digits;
        }

        private function localizedCurrencyDateProbe():String
        {
            var money:CurrencyFormatter = new CurrencyFormatter("en-US");
            money.setCurrency("USD", "US$");
            money.positiveCurrencyFormat = 0;
            money.negativeCurrencyFormat = 0;
            money.trailingZeros = true;
            money.fractionalDigits = 2;
            var price:String = money.format(-12.5, true);
            var parsed:CurrencyParseResult = money.parse(price);
            check(price == "(US$12.50)" && parsed.currencyString == "US$" && parsed.value == -12.5,
                "Montant ou symbole modifié · " + price);
            var date:DateTimeFormatter = new DateTimeFormatter("en-US", "short", "none");
            date.setDateTimePattern("yyyy-MM-dd HH:mm:ss");
            var formatted:String = date.formatUTC(new Date(Date.UTC(2024, 0, 7, 18, 5, 9)));
            check(formatted == "2024-01-07 18:05:09" && date.getMonthNames().length == 12 &&
                date.getWeekdayNames().length == 7, "Date UTC ou noms du calendrier incorrects · " + formatted);
            return price + " · " + formatted;
        }

        private function numericClassesProbe():String
        {
            var unsigned:Object = getDefinitionByName("uint");
            var signed:Object = getDefinitionByName("int");
            var math:Object = getDefinitionByName("Number");
            check(unsigned["MAX_VALUE"] === uint.MAX_VALUE && signed["MIN_VALUE"] === int.MIN_VALUE &&
                math["PI"] === Math.PI && math["cos"](0) === 1, "Valeurs numériques ou fonctions indisponibles");
            check(reflectMembers(describeType(math))["#PI"] === true && reflectMembers(describeType(unsigned))["#MAX_VALUE"] === true,
                "Métadonnées des classes numériques incomplètes");
            return "Types int, uint et Number accessibles avec leur API numérique";
        }

        private function projectVectorsProbe():String
        {
            var matrix:Matrix3D = new Matrix3D(Vector.<Number>([1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 1, 0, 0, 0, 1]));
            var points:Vector.<Number> = new Vector.<Number>(4, true);
            var uvts:Vector.<Number> = Vector.<Number>([0, 1, 0, 1, 0, 0]);
            Utils3D.projectVectors(matrix, Vector.<Number>([6, 4, 1, 8, 2, 3]), points, uvts);
            check(points.join(",") == "3,2,2,0.5" && uvts.join(",") == "0,1,0.5,1,0,0.25",
                "Projection ou UVT incorrects · " + points.join(",") + " · " + uvts.join(","));
            return "Deux couples projetés avec coordonnées UV conservées";
        }

        private function numberEdgesProbe():String
        {
            var value:Number = -1 / Infinity;
            var zero:Number = 0;
            var nan:Number = zero / zero;
            check(1 / value === -Infinity && nan !== nan && !(nan <= 0) && uint(-1) === uint.MAX_VALUE,
                "Comparaison ou conversion numérique incorrecte");
            return "NaN est incomparable et le signe de zéro est conservé";
        }

        private function arrayOptionsProbe():String
        {
            var values:Array = [7, 2, 10];
            var indexed:Array = values.sort(Array.NUMERIC | Array.RETURNINDEXEDARRAY) as Array;
            var duplicate:Array = ["A", "a", "X"];
            var unique:* = duplicate.sort(Array.CASEINSENSITIVE | Array.UNIQUESORT);
            check(indexed.join(",") == "1,0,2" && values.join(",") == "7,2,10" && unique === 0 &&
                duplicate.join(",") == "A,a,X", "Les drapeaux de tri ne sont pas respectés");
            return "Index 1, 0, 2 et refus du doublon insensible à la casse";
        }

        private function arrayMembersProbe():String
        {
            var definition:Class = getDefinitionByName("Array") as Class;
            check(definition === Array && definition["length"] === 1 && definition["NUMERIC"] === 16 &&
                definition["RETURNINDEXEDARRAY"] === 8 && definition["UNIQUESORT"] === 4 &&
                definition["CASEINSENSITIVE"] === 1 && definition["DESCENDING"] === 2, "Constantes Array incomplètes");
            var elements:Array = ["alpha", "oméga"];
            elements.insertAt(-1, "bêta");
            var method:String = "removeAt";
            check(elements[method](-1) === "oméga" && elements.join("/") == "alpha/bêta", "Insertion ou retrait avec un indice négatif incorrect");
            var rows:Array = [{score:2}, {score:11}, {score:5}];
            rows.sortOn("score", Array.NUMERIC | Array.DESCENDING);
            var fromDefinition:Array = new definition(11, 2, 5) as Array;
            var indices:Array = fromDefinition.sort(Array.NUMERIC | Array.RETURNINDEXEDARRAY) as Array;
            check(rows[0].score === 11 && rows[2].score === 2 && indices.join(",") == "1,2,0" &&
                fromDefinition.join(",") == "11,2,5", "Tri par propriété ou tri non destructif incorrect");
            return "Constantes, indices négatifs et tri réfléchis";
        }

        private function classPrototypeProbe():String
        {
            var metatype:Class = getDefinitionByName("Class") as Class;
            var booleanClass:Class = getDefinitionByName("Boolean") as Class;
            var parent:Class = LabPrototype;
            var child:Class = LabPrototypeChild;
            check(metatype === Class && booleanClass === Boolean && booleanClass["length"] === 1 &&
                parent is Class && parent.prototype !== child.prototype, "Identité ou accès aux membres de Class incorrect");
            parent.prototype.labValue = 41;
            var item:LabPrototypeChild = new child() as LabPrototypeChild;
            check(item.labValue == 41 && parent.prototype.isPrototypeOf(item) && child.prototype.isPrototypeOf(item),
                "La propriété du prototype n’est pas héritée");
            delete parent.prototype.labValue;
            return "Classe, prototype distinct et propriété héritée";
        }

        private function dateRegExpProbe():String
        {
            var date:Date = new Date(Date.UTC(2024, 0, 7, 18, 5, 9));
            check(date.fullYearUTC == 2024 && date.dateUTC == 7 && date.dayUTC == 0 &&
                date.timezoneOffset == date.getTimezoneOffset(), "Lecture des accesseurs Date incorrecte");
            date.monthUTC = 1;
            date.secondsUTC = 42;
            check(date.time == Date.UTC(2024, 1, 7, 18, 5, 42), "Écriture des accesseurs Date incorrecte");
            var pattern:RegExp = new RegExp("a [ ] .", "gsx");
            pattern.lastIndex = 1;
            var found:Array = pattern.exec("Xa \n");
            check(pattern.extended && pattern.dotall && found && found[0] == "a \n" && pattern.lastIndex == 4,
                "Modes RegExp ou curseur incorrects");
            return "Accesseurs UTC, espaces de motif et retour à la ligne";
        }

        private function errorClassesProbe():String
        {
            var input:ArgumentError = new ArgumentError("argument", 2024);
            var definition:Class = getDefinitionByName("DefinitionError") as Class;
            var missing:Error = new definition("absent", 2025) as Error;
            check(input.errorID == 2024 && input.message == "argument" && input is Error &&
                missing is DefinitionError && missing.errorID == 2025 && !(missing is ArgumentError),
                "Classe d’erreur ou identifiant incorrect");
            return "Deux types d’erreur distincts avec leurs identifiants";
        }

        private function fixedVectorProbe():String
        {
            var array:Vector.<int> = new Vector.<int>(2, true);
            array[0] = 51;
            array[1] = -2;
            var bound:int = 0;
            try { array.push(4); }
            catch (fixed:RangeError) { bound++; }
            try { array[2] = 8; }
            catch (outside:RangeError) { bound++; }
            array.fixed = false;
            array.push(19);
            check(bound == 2 && array.length == 3 && array.join(",") == "51,-2,19", "Les limites du Vector divergent");
            return "Deux opérations refusées puis capacité étendue à trois éléments";
        }

        private function dictionaryObjectsProbe():String
        {
            var dictionary:Dictionary = new Dictionary();
            var first:Object = {n:1}, second:Object = {n:1};
            dictionary[first] = 17;
            dictionary[second] = 29;
            var total:int = 0;
            for each (var value:int in dictionary) total += value;
            delete dictionary[first];
            check(total == 46 && !(first in dictionary) && (second in dictionary) && dictionary[second] === 29,
                "Une clé objet Dictionary perd son identité");
            return "Objets structurellement identiques conservés comme deux clés";
        }

        private function xmlNamespacesProbe():String
        {
            var ns:Namespace = new Namespace("a", "urn:first");
            var value:XML = new XML("<r xmlns:a='urn:first' xmlns:b='urn:second'><a:item a:id='4'/><b:item id='5'/></r>");
            var nodes:XMLList = value.descendants(new QName(ns, "item"));
            var name:QName = nodes[0].name();
            check(nodes.length() == 1 && String(nodes[0].attribute(new QName(ns, "id"))) == "4" &&
                name.uri == "urn:first" && name.localName == "item" && value.namespace("b").uri == "urn:second",
                "Les noms XML homonymes ne sont pas isolés par URI");
            return "URI urn:first isolée et préfixe urn:second résolu";
        }

        private function xmlCopyProbe():String
        {
            var original:XML = new XML("<list><b>second</b></list>");
            var copy:XML = original.copy();
            copy.prependChild(new XML("<a>premier</a>"));
            copy.appendChild(new XML("<c>dernier</c>"));
            check(copy.elements().length() == 3 && copy.children()[0].localName() == "a" &&
                copy.children()[2].localName() == "c" && original.elements().length() == 1, "L’ordre XML ou la copie est incorrect");
            return "Insertion des deux côtés avec préservation de l’original";
        }

        private function xmlSettingsProbe():String
        {
            var before:Object = XML.settings();
            try
            {
                XML.setSettings(XML.defaultSettings());
                XML.ignoreComments = false;
                XML.ignoreWhitespace = false;
                XML.prettyPrinting = false;
                var preserved:XML = new XML("<r>  texte  <!--note--></r>");
                check(preserved.text()[0].toString() == "  texte  " && preserved.comments().length() == 1,
                    "Le parseur doit préserver les espaces et les commentaires demandés");
                XML.ignoreWhitespace = true;
                XML.ignoreComments = true;
                var filtered:XML = new XML("<r>  texte  <!--note--></r>");
                check(filtered.text()[0].toString() == "texte" && filtered.comments().length() == 0,
                    "Les réglages XML doivent s’appliquer aux nouveaux nœuds");
                var document:XML = new XML("<r><a/><c/></r>");
                document.insertChildBefore(document.elements("c")[0], new XML("<b/>"));
                document.insertChildAfter(null, new XML("<first/>"));
                document.replace("c", new XML("<last/>"));
                check(document.toXMLString() == "<r><first/><a/><b/><last/></r>", "Insertion ou remplacement XML incorrect");
            }
            finally { XML.setSettings(before); }
            return "Paramètres XML, ordre des enfants et sérialisation préservés";
        }

        private function endOfFileProbe():String
        {
            var bytes:ByteArray = new ByteArray();
            var id:int = 0;
            try { bytes.readInt(); }
            catch (error:EOFError) { if (error is IOError) id = error.errorID; }
            check(id == 2030 && bytes.position == 0, "Type ou identifiant d’EOFError incorrect");
            return "EOFError #2030 interceptée sans avancer le curseur";
        }

        private function multibyteProbe():String
        {
            var source:ByteArray = new ByteArray();
            source.writeMultiByte("Été ✓", "utf-8");
            var target:ByteArray = new ByteArray();
            target.writeByte(0x71);
            source.position = 0;
            source.readBytes(target, 1, source.bytesAvailable);
            check(target.position == 1 && target[0] === 0x71 && target.readMultiByte(target.bytesAvailable, "utf-8") == "Été ✓",
                "La copie ou l’encodage change les octets");
            return "Texte UTF-8 et octet préfixe préservés";
        }

        private function amf0Probe():String
        {
            var bytes:ByteArray = new ByteArray();
            bytes.objectEncoding = ObjectEncoding.AMF0;
            var values:Array = [1, "déjà", true, null];
            var object:Object = {first:values, again:values};
            object.self = object;
            bytes.writeObject(object);
            bytes.position = 0;
            var result:Object = bytes.readObject();
            check(result.self === result && result.first === result.again && result.first[1] === "déjà" &&
                result.first[2] === true && bytes.bytesAvailable == 0, "La sérialisation AMF0 ne conserve pas les références");
            return "Références multiples et cycle conservés";
        }

        private function reflectionProbe():String
        {
            var domain:ApplicationDomain = ApplicationDomain.currentDomain;
            var type:Class = domain.getDefinition("flash.utils.ByteArray") as Class;
            var bytes:ByteArray = new type() as ByteArray;
            var description:XML = describeType(type);
            check(domain.hasDefinition("flash.geom.Point") && !domain.hasDefinition("flash.none.NoSuchClass") &&
                getQualifiedClassName(bytes) == "flash.utils::ByteArray" && description.child("factory").length() == 1 &&
                getQualifiedClassName(new Measure()) == "studio.lab::Measure", "Définition, nom qualifié ou métadonnées incorrects");
            return "Classe native instanciée dynamiquement et deux noms qualifiés vérifiés";
        }

        private function urlVariablesProbe():String
        {
            var params:URLVariables = new URLVariables("nom=%C3%89t%C3%A9&valeur=12&valeur=34");
            var decoded:URLVariables = new URLVariables(params.toString());
            var request:URLRequest = new URLRequest("http://127.0.0.1/");
            request.method = URLRequestMethod.POST;
            request.requestHeaders = [new URLRequestHeader("X-Lab", "test")];
            check(decoded.nom == "Été" && decoded.valeur.length == 2 && decoded.valeur[1] == "34" &&
                request.requestHeaders[0].value == "test" && request.method == "POST", "Paramètres ou en-têtes HTTP incorrects");
            return "Accent, deux valeurs du même nom et en-tête conservés";
        }

        private function eventPhasesProbe():String
        {
            var outer:Sprite = new Sprite(), inner:Sprite = new Sprite();
            var order:Array = [];
            outer.addChild(inner);
            outer.addEventListener("labPhases", function(e:Event):void { order.push(e.eventPhase); }, true);
            inner.addEventListener("labPhases", function(e:Event):void { order.push("normal"); });
            inner.addEventListener("labPhases", function(e:Event):void { order.push(e.eventPhase); e.preventDefault(); }, false, 10);
            outer.addEventListener("labPhases", function(e:Event):void { order.push(e.eventPhase); });
            var prototype:Event = new Event("labPhases", true, true);
            var event:Event = prototype.clone();
            check(inner.willTrigger("labPhases") && !inner.dispatchEvent(event) && event.isDefaultPrevented() &&
                order.join(",") == "1,2,normal,3", "Ordre, priorité ou prévention d’événement incorrects");
            return "Capture → priorité haute → cible → remontée";
        }

        private function bitmapVectorProbe():String
        {
            var bitmap:BitmapData = new BitmapData(3, 2, true, 0);
            var region:Rectangle = new Rectangle(1, 1, 2, 1);
            var colors:Vector.<uint> = Vector.<uint>([0xFF112233, 0xFF224466]);
            bitmap.setVector(region, colors);
            var copy:Vector.<uint> = bitmap.getVector(region);
            copy[0] = 0;
            var color:uint = bitmap.getPixel32(1, 1);
            bitmap.dispose();
            check(color == 0xFF112233 && copy.length == 2 && copy[1] == 0xFF224466, "Copie de Vector ARGB incorrecte");
            return "Deux couleurs ARGB et indépendance du Vector vérifiées";
        }

        private function bitmapBytesProbe():String
        {
            var bitmap:BitmapData = new BitmapData(3, 3, true, 0);
            var colors:ByteArray = new ByteArray();
            colors.writeUnsignedInt(0xFF53799B);
            colors.position = 0;
            var pixel:Rectangle = new Rectangle(2, 2, 1, 1);
            bitmap.setPixels(pixel, colors);
            var data:ByteArray = bitmap.getPixels(pixel);
            data.position = 0;
            var decoded:uint = data.readUnsignedInt();
            bitmap.dispose();
            check(decoded == 0xFF53799B && data.bytesAvailable == 0 && colors.position == 4, "Ordre ARGB ou lecture de pixels incorrects");
            return "Un pixel 0xff53799b et quatre octets consommés";
        }

        private function roundCornersProbe():String
        {
            var shape:Shape = new Shape();
            shape.graphics.beginFill(0xDDEEFF);
            shape.graphics.drawRoundRectComplex(0, 0, 20, 20, 7, 0, 0, 0);
            shape.graphics.endFill();
            var bitmap:BitmapData = new BitmapData(20, 20, true, 0);
            bitmap.draw(shape);
            var corner:uint = bitmap.getPixel32(0, 0);
            var inside:uint = bitmap.getPixel32(12, 12);
            bitmap.dispose();
            check(corner == 0 && inside == 0xFFDDEEFF, "Le coin arrondi a un masque incorrect");
            return "Coin arrondi transparent, centre opaque";
        }

        private function stylesheetProbe():String
        {
            var styles:StyleSheet = new StyleSheet();
            styles.parseCSS(".accent { color: #123456; font-size: 15px; }");
            var format:TextFormat = styles.transform(styles.getStyle(".accent"));
            check(format.size == 15 && format.color == 0x123456,
                "TextFormat initial · taille " + format.size + " · couleur " + format.color);
            styles.parseCSS(".accent { font-weight: bold; }");
            var style:Object = styles.getStyle(".accent");
            format = styles.transform(style);
            var missing:Object = styles.getStyle(".missing");
            var index:int = styles.styleNames.indexOf(".accent");
            check(index >= 0 && format.size == null && format.color == null && format.bold && JSON.stringify(missing) == "{}",
                "CSS · styles " + styles.styleNames.join(",") + " · règles " + JSON.stringify(style) +
                " · index " + index + " · taille " + JSON.stringify(format.size) + " · couleur " + JSON.stringify(format.color) +
                " · gras " + JSON.stringify(format.bold) + " · sélecteur absent " + JSON.stringify(missing));
            return "Couleur et taille lues, puis déclarations remplacées lors du second parseCSS";
        }

        private function loaderBytesProbe():void
        {
            var hex:String = "89504e470d0a1a0a0000000d49484452000000020000000108020000007b40e8dd" +
                "0000000f49444154789c63087e714e4cc709000a95028ed2619f3d0000000049454e44ae426082";
            var bytes:ByteArray = new ByteArray();
            for (var i:int = 0; i < hex.length; i += 2)
                bytes.writeByte(parseInt(hex.substr(i, 2), 16));
            bytes.position = 0;
            var loader:Loader = new Loader();
            loader.contentLoaderInfo.addEventListener(IOErrorEvent.IO_ERROR, function(e:IOErrorEvent):void { finish("fail", e.text); });
            loader.contentLoaderInfo.addEventListener(Event.COMPLETE, function(e:Event):void
            {
                var bitmap:Bitmap = loader.content as Bitmap;
                var info:LoaderInfo = loader.contentLoaderInfo;
                var good:Boolean = bitmap != null && bitmap.width == 2 && bitmap.height == 1 &&
                    bitmap.bitmapData.getPixel(0, 0) == 0x53E8CE && info.width == 2 && info.height == 1 &&
                    info.contentType == "image/png" && info.loader == loader && info.content == bitmap;
                finish(good ? "pass" : "fail", good ? "PNG 2 × 1 · pixel 0x53e8ce" : "Image ou lecture du pixel incorrecte");
            });
            cleanup = function():void { loader.unloadAndStop(); };
            loader.loadBytes(bytes);
        }

        private function pointRectangleProbe():String
        {
            var point:Point = Point.polar(3, Math.PI / 2);
            var copy:Point = new Point();
            copy.copyFrom(point);
            var first:Rectangle = new Rectangle(0, 0, 4, 4);
            first.inflate(1, 2);
            var second:Rectangle = new Rectangle(4, 1, 3, 3);
            var intersect:Rectangle = first.intersection(second);
            var union:Rectangle = first.union(second);
            check(Point.distance(point, copy) == 0 && first.containsPoint(copy) && union.containsRect(first) &&
                intersect.equals(new Rectangle(4, 1, 1, 3)) && union.equals(new Rectangle(-1, -2, 8, 8)),
                "Point, intersection ou union incorrecte");
            return "Intersection 1×3 et union 8×8";
        }

        private function matrixCompositionProbe():String
        {
            var matrix:Matrix = new Matrix(2, 0, 0, 3, 4, 5);
            var after:Matrix = new Matrix(1, 1, 0, 1, -2, 6);
            matrix.concat(after);
            var point:Point = new Point(2, 3);
            var combined:Point = matrix.transformPoint(point);
            var delta:Point = matrix.deltaTransformPoint(point);
            var inverse:Matrix = matrix.clone();
            inverse.invert();
            check(combined.equals(new Point(6, 28)) && delta.equals(new Point(4, 13)) &&
                Point.distance(point, inverse.transformPoint(combined)) < 0.00001, "Ordre ou inverse de la composition incorrect");
            return "Transformation (6,28), direction (4,13) et inverse vérifiés";
        }

        private function vector3DProbe():String
        {
            var x:Vector3D = Vector3D.X_AXIS;
            var y:Vector3D = Vector3D.Y_AXIS;
            var cross:Vector3D = x.crossProduct(y);
            var value:Vector3D = new Vector3D(4, 6, 8, 2);
            value.project();
            check(x.dotProduct(y) == 0 && cross.equals(Vector3D.Z_AXIS) && Math.abs(Vector3D.angleBetween(x, y) - Math.PI / 2) < 0.00001 &&
                Vector3D.distance(new Vector3D(2, 3, 4), value) < 0.00001, "Calcul vectoriel 3D incorrect");
            return "Axes orthogonaux, produit vectoriel et division par w";
        }

        private function matrix3DBatchProbe():String
        {
            var matrix:Matrix3D = new Matrix3D();
            matrix.appendScale(2, 3, 4);
            matrix.appendTranslation(10, -5, 6);
            var input:Vector.<Number> = Vector.<Number>([1, 2, 3, 0, 0, 0]);
            var output:Vector.<Number> = new Vector.<Number>();
            matrix.transformVectors(input, output);
            var delta:Vector3D = matrix.deltaTransformVector(new Vector3D(1, 2, 3));
            var inverse:Matrix3D = matrix.clone();
            check(inverse.invert() && output.join(",") == "12,1,18,10,-5,6" && delta.equals(new Vector3D(2, 6, 12)) &&
                inverse.transformVector(new Vector3D(output[0], output[1], output[2])).nearEquals(new Vector3D(1, 2, 3), 0.00001),
                "Transformations 3D par lot incorrectes");
            return "Deux positions, direction sans translation et retour par l’inverse";
        }

        private function matrix3DCopyProbe():String
        {
            var source:Matrix3D = new Matrix3D();
            source.copyRowFrom(0, new Vector3D(2, 3, 4, 5));
            source.copyColumnFrom(2, new Vector3D(9, 8, 7, 6));
            var row:Vector3D = new Vector3D();
            var column:Vector3D = new Vector3D();
            source.copyRowTo(0, row);
            source.copyColumnTo(2, column);
            check(row.equals(new Vector3D(2, 3, 9, 5), true) && column.equals(new Vector3D(9, 8, 7, 6), true),
                "Les lignes, les colonnes ou leur composante w sont incorrectes");
            var data:Vector.<Number> = new Vector.<Number>(20);
            data[0] = 99;
            source.copyRawDataTo(data, 2, true);
            var copy:Matrix3D = new Matrix3D();
            copy.copyRawDataFrom(data, 2, true);
            var last:Matrix3D = new Matrix3D();
            copy.copyToMatrix3D(last);
            source.copyFrom(last);
            copy.identity();
            check(data[0] == 99 && data[3] == 3 && data[4] == 9 && data[5] == 5 &&
                source.rawData.join(",") == last.rawData.join(",") && last.rawData[8] == 9,
                "Copie transposée, décalage ou indépendance des matrices incorrects");
            return "Ligne (2,3,9,5), colonne (9,8,7,6) et tampon transposé vérifiés";
        }

        private function matrix3DDecomposeProbe():String
        {
            var source:Matrix3D = new Matrix3D();
            source.appendScale(2, 3, 4);
            source.prependRotation(39, Vector3D.Y_AXIS);
            source.appendTranslation(10, -5, 6);
            check(Math.abs(source.determinant - 24) < 0.0001, "Le déterminant doit rester 24");
            var simple:Matrix3D = new Matrix3D();
            simple.appendScale(2, 3, 4);
            simple.appendRotation(39, Vector3D.Y_AXIS);
            simple.appendTranslation(10, -5, 6);
            check(matrix3DRoundTrip(simple, Orientation3D.EULER_ANGLES) &&
                matrix3DRoundTrip(simple, Orientation3D.AXIS_ANGLE) &&
                matrix3DRoundTrip(simple, Orientation3D.QUATERNION), "Décomposition ou recomposition incorrecte");
            return "Déterminant 24 et aller-retour des trois orientations";
        }

        private function matrix3DRoundTrip(source:Matrix3D, style:String):Boolean
        {
            var parts:Vector.<Vector3D> = source.decompose(style);
            var result:Matrix3D = new Matrix3D();
            if (!result.recompose(parts, style)) return false;
            var first:Vector.<Number> = source.rawData;
            var second:Vector.<Number> = result.rawData;
            for (var index:int = 0; index < 16; ++index)
                if (Math.abs(first[index] - second[index]) > 0.0001) return false;
            return result.position.equals(new Vector3D(10, -5, 6));
        }

        private function matrix3DInterpolateProbe():String
        {
            var start:Matrix3D = new Matrix3D();
            var end:Matrix3D = new Matrix3D();
            end.appendRotation(90, Vector3D.Z_AXIS);
            end.appendTranslation(8, 4, 0);
            var half:Matrix3D = Matrix3D.interpolate(start, end, 0.5);
            start.interpolateTo(end, 0.5);
            var mid:Vector3D = half.deltaTransformVector(Vector3D.X_AXIS);
            var expected:Vector3D = new Vector3D(Math.SQRT1_2, Math.SQRT1_2, 0);
            check(mid.nearEquals(expected, 0.0001) && half.position.nearEquals(new Vector3D(4, 2, 0), 0.0001) &&
                start.deltaTransformVector(Vector3D.X_AXIS).nearEquals(mid, 0.0001) &&
                start.position.nearEquals(half.position, 0.0001), "Interpolation de rotation ou de translation incorrecte");
            return "Rotation intermédiaire de 45° et position (4,2,0)";
        }
