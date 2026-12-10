        private var apiTypes:Array = [];
        private var apiRows:Array = [];
        private var opRows:Array = [];
        private var apiMembers:int = 0;
        private var presentMembers:int = 0;
        private var missingMembers:int = 0;
        private var unavailableMembers:int = 0;
        private var opEmitted:int = 0;
        private var opTargeted:int = 0;
        private var inventoryRunning:Boolean = false;
        private var inventoryCursor:int = 0;
        private var catalogList:Sprite;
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
                    if (count > 0) opEmitted++;
                    if (targeted) opTargeted++;
                    opRows.push({title:"0x" + fields[0] + "  " + fields[1], instruction:fields[1],
                        cases:targeted ? fields[4].split(",") : [],
                        status:count > 0 ? "pass" : fields[3] == "internal" ? "skip" : "pending",
                        caption:targeted ? "Ciblé" : count > 0 ? "Présent" : fields[3] == "internal" ? "Interne" : "Absent",
                        detail:targeted ? count + " occurrences · " + fields[4] : count > 0 ? count + " occurrences dans le bytecode" :
                            fields[3] == "internal" ? "Interne ou opérandes indéterminés" : "Instruction absente du SWF"});
                }
                else if (fields[0] == "T")
                {
                    type = {name:fields[1], members:[]};
                    apiTypes.push(type);
                }
                else if (fields[0] == "M" && type)
                {
                    var member:Object = {title:type.name + "." + fields[2], member:fields[2],
                        staticMember:fields[1] == "S", kind:fields[3], status:"pending",
                        detail:(fields[1] == "S" ? "Statique · " : "Instance · ") + fields[3]};
                    type.members.push(member);
                    apiRows.push(member);
                    apiMembers++;
                }
            }
            if (!apiTypes.length) catalogError = "Le catalogue embarqué est vide.";
        }

        private function indexFailed(message:String):void { catalogError = "Lecture du catalogue impossible · " + message; }

        private function catalogPage():void
        {
            button(content, inventoryRunning ? "Inspection en cours" : "Inspecter le moteur", 239, 109, 184, runInventory, true);
            button(content, "API", 435, 109, 75, catalogAction(0), false, catalogMode == 0);
            button(content, "Écarts", 518, 109, 82, catalogAction(1), false, catalogMode == 1);
            button(content, "Bytecode", 608, 109, 104, catalogAction(2), false, catalogMode == 2);
            box(content, 727, 109, 369, 36, PANEL, 8, BORDER);
            label(content, "Filtrer", 738, 119, 49, 12, MUTED);
            var search:TextField = label(content, catalogQuery, 785, 116, 300, 14, PAPER, false, false, true);
            search.type = TextFieldType.INPUT;
            search.maxChars = 110;
            search.addEventListener(Event.CHANGE, updateQuery);
            catalogList = new Sprite();
            content.addChild(catalogList);
            renderCatalog();
            var status:String = catalogError || (catalogMode == 2 ? opTargeted + " instructions ciblées · " + opEmitted +
                " présentes dans le SWF · " + opRows.length + " référencées" : inventoryCursor + " / " + apiTypes.length + " types inspectés · " +
                presentMembers + " annoncés · " + missingMembers + " écarts · " + unavailableMembers + " inaccessibles");
            label(content, status, 240, 650, 858, 13, catalogError ? AMBER : MUTED);
        }

        private function catalogAction(mode:int):Function
        {
            return function():void { catalogMode = mode; offset = 0; drawPage(); };
        }

        private function updateQuery(event:Event):void
        {
            catalogQuery = TextField(event.currentTarget).text;
            offset = 0;
            renderCatalog();
        }

        private function renderCatalog():void
        {
            clear(catalogList);
            var filtered:Array = [];
            var rows:Array = catalogMode == 2 ? opRows : apiRows;
            var query:String = catalogQuery.toLowerCase();
            for each (var row:Object in rows)
                if ((catalogMode != 1 || row.status == "fail" || row.status == "skip") &&
                    (!query.length || row.title.toLowerCase().indexOf(query) != -1))
                    filtered.push(row);
            visibleRows(filtered, catalogMode == 1 ? "Aucun écart observé dans cette sélection." : "Aucun résultat.", catalogList);
        }

        private function runInventory():void
        {
            if (inventoryRunning || running || !apiTypes.length) return;
            inventoryRunning = true;
            presentMembers = missingMembers = unavailableMembers = inventoryCursor = 0;
            drawPage();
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
                if (page == 6 || page == 7) drawPage();
            }
            else
            {
                if (page == 6 && inventoryCursor % 60 == 0) drawPage();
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
                if (!members)
                {
                    member.status = "skip";
                    member.detail = reason;
                    unavailableMembers++;
                }
                else if (members["#" + member.member])
                {
                    member.status = "pass";
                    member.detail = "Annoncé par describeType · " + member.kind;
                    presentMembers++;
                }
                else
                {
                    member.status = "fail";
                    member.detail = "Absent des métadonnées · " + member.kind;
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
            var passed:int = 0;
            for each (var row:Object in opRows)
            {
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
            return {known:opRows.length, present:opEmitted, targeted:opTargeted, verified:passed, instructions:focused};
        }
