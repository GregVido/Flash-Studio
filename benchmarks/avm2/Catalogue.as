        private static const CATALOG_PAGE_SIZE:int = 8;
        private static const CATALOG_ALL:int = 0;
        private static const CATALOG_PRESENT:int = 1;
        private static const CATALOG_ISSUES:int = 2;
        private static const CATALOG_BYTECODE:int = 3;

        private var apiTypes:Array = [];
        private var apiRows:Array = [];
        private var opRows:Array = [];
        private var apiMembers:int = 0;
        private var presentMembers:int = 0;
        private var missingMembers:int = 0;
        private var unavailableMembers:int = 0;
        private var opChecked:int = 0;
        private var opRejected:int = 0;
        private var opEmitted:int = 0;
        private var opTargeted:int = 0;
        private var inventoryRunning:Boolean = false;
        private var inventoryCursor:int = 0;
        private var catalogList:Sprite;
        private var catalogResults:Array = [];
        private var catalogPageNumber:TextField;
        private var catalogPageCount:TextField;
        private var catalogFile:FileReference;
        private var catalogError:String = "";

        private function loadIndex():void
        {
            var data:ByteArray = new LabData();
            var text:String = data.readUTFBytes(data.length);
            var lines:Array = text.split("\n");
            var type:Object;
            var bytecode:Boolean = false;
            for each (var line:String in lines)
            {
                if (!line.length) continue;
                if (line == "OPCODES")
                {
                    bytecode = true;
                    continue;
                }
                var fields:Array = line.split("\t");
                if (bytecode)
                {
                    var count:int = int(fields[2]);
                    var targeted:Boolean = fields.length > 4 && Boolean(fields[4]);
                    var codec:String = fields[5];
                    if (codec == "roundtrip" || codec == "rejected") opChecked++;
                    if (codec == "rejected") opRejected++;
                    if (count > 0) opEmitted++;
                    if (targeted) opTargeted++;
                    opRows.push({title:"0x" + fields[0] + "  " + fields[1], instruction:fields[1],
                        codec:codec, count:count, cases:targeted ? fields[4].split(",") : [],
                        status:codec == "rejected" ? "skip" : codec == "roundtrip" ? "pass" : "pending",
                        caption:codec == "rejected" ? "Interne" : targeted ? "Ciblé" : count ? "Présent" : "Format",
                        detail:codec == "rejected" ? "Rejet contrôlé en lecture et en écriture · hors exécution" :
                            "Aller-retour exact · " + count + " occurrence(s)" + (targeted ? " · " + fields[4] : "")});
                }
                else if (fields[0] == "T")
                {
                    type = {name:fields[1], members:[]};
                    apiTypes.push(type);
                }
                else if (fields[0] == "M" && type)
                {
                    var title:String = type.name + "." + fields[2];
                    var member:Object = {title:title, member:fields[2], staticMember:fields[1] == "S",
                        kind:fields[3], status:"pending", caption:"À inspecter", detail:memberSignature(fields[1] == "S", fields[3])};
                    type.members.push(member);
                    apiRows.push(member);
                    apiMembers++;
                }
            }
            if (!apiTypes.length) catalogError = "Le catalogue embarqué est vide.";
            for each (var row:Object in apiRows) row.searchKey = row.title.toLowerCase();
            for each (row in opRows) row.searchKey = row.title.toLowerCase();
        }

        private function indexFailed(message:String):void { catalogError = "Lecture du catalogue impossible · " + message; }

        private function memberSignature(staticMember:Boolean, kind:String):String
        {
            return (staticMember ? "Statique · " : "Instance · ") + kind;
        }

        private function catalogPage():void
        {
            button(content, "Inspecter le moteur", 239, 109, 178, runInventory, true);
            button(content, "Tout le SDK", 427, 109, 109, catalogAction(CATALOG_ALL), false, catalogMode == CATALOG_ALL);
            button(content, "Annoncés", 544, 109, 100, catalogAction(CATALOG_PRESENT), false, catalogMode == CATALOG_PRESENT);
            button(content, "Écarts", 652, 109, 76, catalogAction(CATALOG_ISSUES), false, catalogMode == CATALOG_ISSUES);
            button(content, "Bytecode", 736, 109, 97, catalogAction(CATALOG_BYTECODE), false, catalogMode == CATALOG_BYTECODE);
            button(content, "Exporter le catalogue JSON", 883, 109, 213, saveCatalogue);
            box(content, 239, 151, 577, 30, PANEL, 8, BORDER);
            label(content, "Filtrer", 250, 158, 52, 12, MUTED);
            var search:TextField = label(content, catalogQuery, 306, 154, 498, 14, PAPER, false, false, true);
            search.type = TextFieldType.INPUT;
            search.maxChars = 110;
            search.addEventListener(Event.CHANGE, updateQuery);
            label(content, catalogMode == CATALOG_BYTECODE ? opRows.length + " instructions de référence" :
                catalogCount(apiMembers) + " membres du SDK Flash Player 32", 829, 158, 266, 12, AQUA, true);
            catalogList = new Sprite();
            content.addChild(catalogList);
            label(content, "Page", 878, 617, 40, 12, MUTED);
            box(content, 921, 609, 58, 31, PANEL, 8, BORDER);
            catalogPageNumber = label(content, "1", 930, 614, 40, 14, PAPER, false, false, true);
            catalogPageNumber.type = TextFieldType.INPUT;
            catalogPageNumber.maxChars = 5;
            catalogPageNumber.addEventListener(KeyboardEvent.KEY_DOWN, jumpToCatalogPage);
            catalogPageCount = label(content, "", 986, 617, 104, 12, MUTED);
            refreshCatalog();
        }

        private function catalogAction(mode:int):Function
        {
            return function():void { catalogMode = mode; offset = 0; drawPage(); };
        }

        private function updateQuery(event:Event):void
        {
            catalogQuery = TextField(event.currentTarget).text;
            offset = 0;
            refreshCatalog();
        }

        private function refreshCatalog():void
        {
            var rows:Array = catalogMode == CATALOG_BYTECODE ? opRows : apiRows;
            var query:String = catalogQuery.toLowerCase().replace("::", ".").replace(/^\s+|\s+$/g, "");
            if (!query.length && (catalogMode == CATALOG_ALL || catalogMode == CATALOG_BYTECODE))
            {
                catalogResults = rows;
                drawCatalogRows();
                return;
            }
            catalogResults = [];
            for each (var row:Object in rows)
            {
                if (catalogMode == CATALOG_PRESENT && row.status != "pass") continue;
                if (catalogMode == CATALOG_ISSUES && row.status != "fail" && row.status != "skip") continue;
                if (!query.length || row.searchKey.indexOf(query) != -1) catalogResults.push(row);
            }
            drawCatalogRows();
        }

        private function catalogCount(count:int):String
        {
            if (count < 1000) return String(count);
            return int(count / 1000) + "\u202f" + ("00" + (count % 1000)).slice(-3);
        }

        private function drawCatalogRows():void
        {
            clear(catalogList);
            var length:int = catalogResults.length;
            var pages:int = Math.max(1, Math.ceil(length / CATALOG_PAGE_SIZE));
            offset = Math.max(0, Math.min(offset, (pages - 1) * CATALOG_PAGE_SIZE));
            var end:int = Math.min(offset + CATALOG_PAGE_SIZE, length);
            for (var index:int = offset; index < end; index++)
                resultRow(catalogList, catalogResults[index], index - offset, 187);
            if (!length)
                label(catalogList, "Aucun résultat pour ce filtre.", 242, 210, 829, 16, MUTED);
            if (offset > 0) button(catalogList, "Précédent", 240, 607, 108, previousCatalogPage);
            if (end < length) button(catalogList, "Suivant", 358, 607, 108, nextCatalogPage);
            var range:String = length ? catalogCount(offset + 1) + "–" + catalogCount(end) : "0";
            label(catalogList, range + " sur " + catalogCount(length) + " résultats", 480, 615, 380, 13, MUTED);
            catalogPageNumber.text = String(int(offset / CATALOG_PAGE_SIZE) + 1);
            catalogPageCount.text = "/ " + pages + "  ·  Entrée";
            var status:String = catalogError || (catalogMode == CATALOG_BYTECODE ? opChecked + "/" + opRows.length +
                " formats contrôlés · " + opRejected + " rejets attendus · " + opEmitted + " émises · " + opTargeted +
                " ciblées" : inventoryCursor + " / " + apiTypes.length + " types inspectés · " +
                presentMembers + " annoncés · " + missingMembers + " écarts · " + unavailableMembers + " inaccessibles");
            label(catalogList, status, 240, 650, 858, 13, catalogError ? AMBER : MUTED);
        }

        private function previousCatalogPage():void { offset -= CATALOG_PAGE_SIZE; drawCatalogRows(); }
        private function nextCatalogPage():void { offset += CATALOG_PAGE_SIZE; drawCatalogRows(); }

        private function jumpToCatalogPage(event:KeyboardEvent):void
        {
            if (event.keyCode != Keyboard.ENTER) return;
            var requested:int = int(catalogPageNumber.text);
            if (requested > 0) offset = (requested - 1) * CATALOG_PAGE_SIZE;
            drawCatalogRows();
        }

        private function saveCatalogue():void
        {
            var types:Array = [];
            for each (var type:Object in apiTypes)
            {
                var members:Array = [];
                for each (var member:Object in type.members)
                    members.push({name:member.member, scope:member.staticMember ? "static" : "instance",
                        kind:member.kind, status:member.status});
                types.push({name:type.name, members:members});
            }
            if (!catalogFile) catalogFile = new FileReference();
            catalogFile.save(JSON.stringify({format:1, sdk:"Flash Player 32", memberCount:apiMembers, types:types}),
                "flash-studio-catalogue-avm2.json");
        }

        private function runInventory():void
        {
            if (inventoryRunning || running || !apiTypes.length) return;
            inventoryRunning = true;
            presentMembers = missingMembers = unavailableMembers = inventoryCursor = 0;
            if (page == 6) refreshCatalog();
            defer(inspectBatch, 1);
        }

        private function inspectBatch():void
        {
            var finishAt:int = Math.min(apiTypes.length, inventoryCursor + 12);
            for (; inventoryCursor < finishAt; inventoryCursor++)
                inspectType(apiTypes[inventoryCursor]);
            if (inventoryCursor >= apiTypes.length)
            {
                inventoryRunning = false;
                if (page == 6) refreshCatalog();
                if (page == 7) drawPage();
            }
            else
            {
                if (page == 6 && inventoryCursor % 60 == 0) refreshCatalog();
                defer(inspectBatch, 1);
            }
        }

        private function reflectMembers(description:XML):Object
        {
            var found:Object = {};
            for each (var child:XML in description.children())
            {
                var name:String = String(child.attribute("name"));
                if (name.length)
                    found["#" + name] = true;
            }
            return found;
        }

        private function inspectType(type:Object):void
        {
            var statics:Object;
            var instance:Object;
            var reason:String = "Type inaccessible";
            try
            {
                var value:Object = getDefinitionByName(type.name);
                if (value != null)
                {
                    reason = "Métadonnées indisponibles";
                    var description:XML = describeType(value);
                    statics = reflectMembers(description);
                    var factory:XMLList = description.child("factory");
                    if (factory.length())
                        instance = reflectMembers(factory[0]);
                }
            }
            catch (error:Error) { reason += " · " + error.message; }
            for each (var member:Object in type.members)
            {
                var members:Object = member.staticMember ? statics : instance;
                var signature:String = memberSignature(member.staticMember, member.kind);
                if (!members)
                {
                    member.status = "skip";
                    member.caption = "Inaccessible";
                    member.detail = signature + " · " + reason;
                    unavailableMembers++;
                }
                else if (members["#" + member.member])
                {
                    member.status = "pass";
                    member.caption = "Annoncé";
                    member.detail = signature;
                    presentMembers++;
                }
                else
                {
                    member.status = "fail";
                    member.caption = "Non annoncé";
                    member.detail = signature + " · Absent des métadonnées";
                    missingMembers++;
                }
            }
        }

        private function APIIssues():Array
        {
            var issues:Array = [];
            for each (var row:Object in apiRows)
                if (row.status == "fail" || row.status == "skip")
                    issues.push({member:row.title, status:row.status});
            return issues;
        }

        private function opcodeReport():Object
        {
            var byCase:Object = {};
            for each (var job:Object in jobs)
                byCase[job.id] = job.status;
            var focused:Array = [];
            var formats:Array = [];
            var passed:int = 0;
            for each (var row:Object in opRows)
            {
                formats.push({instruction:row.instruction, codec:row.codec, count:row.count});
                if (!row.cases.length) continue;
                var statuses:Object = {};
                var success:Boolean = true;
                for each (var id:String in row.cases)
                {
                    statuses[id] = byCase[id];
                    if (byCase[id] != "pass") success = false;
                }
                if (success) passed++;
                focused.push({instruction:row.instruction, cases:statuses});
            }
            return {known:opRows.length, checked:opChecked, rejected:opRejected, formats:formats,
                present:opEmitted, targeted:opTargeted, verified:passed, instructions:focused};
        }

        private function eventConstructor(name:String):Class
        {
            var result:Class;
            try { result = getDefinitionByName(name) as Class; }
            catch (missing:ReferenceError) { return null; }
            return result;
        }

        private function eventWithFlags(eventType:Class):Event
        {
            var result:Event;
            try { result = new eventType("probe", true, true); }
            catch (problem:ArgumentError)
            {
                if (problem.errorID == 1063 || problem.errorID == 2004) return null;
                throw problem;
            }
            return result;
        }

        private function eventCatalogCloneProbe():String
        {
            var tested:int = 0;
            var inherited:int = 0;
            var unavailable:int = 0;
            var required:int = 0;
            for each (var entry:Object in apiTypes)
            {
                var name:String = entry.name;
                if (name.indexOf("flash.events.") != 0 || name.substr(-5) != "Event") continue;
                var constructorClass:Class = eventConstructor(name);
                if (!constructorClass) { unavailable++; continue; }
                var source:Event = eventWithFlags(constructorClass);
                if (!source) { required++; continue; }
                var own:Boolean = false;
                for each (var item:Object in entry.members)
                    if (item.member == "clone" && !item.staticMember) own = true;
                var copy:Event = source.clone();
                var expected:String = own ? getQualifiedClassName(source) : getQualifiedClassName(new Event("probe"));
                check(copy !== source && copy.type == "probe" && copy.bubbles && copy.cancelable &&
                    copy.target == null && !copy.isDefaultPrevented() && getQualifiedClassName(copy) == expected, name);
                if (!own) inherited++;
                tested++;
            }
            check(tested > 0 && inherited > 0, "Aucune famille d’événements vérifiée");
            return tested + " copies dont " + inherited + " héritées · " + required +
                " avec paramètres supplémentaires · " + unavailable + " indisponibles";
        }
