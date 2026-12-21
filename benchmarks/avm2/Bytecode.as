        private function addBytecodeJobs():void
        {
            addProbe(1, "opcode-xml", "Instructions AVM2 · XML", "Échappement des attributs et des nœuds, descendants", exactXmlProbe);
            addProbe(1, "opcode-dispatch-base", "Instructions AVM2 · héritage", "Constructeur, classe de base et accesseurs", exactBaseProbe);
            addProbe(1, "opcode-types", "Instructions AVM2 · tests de type", "Conversion, classe lexicale et type dynamique", exactTypesProbe);
            addProbe(1, "opcode-object", "Instructions AVM2 · propriétés", "Écriture, lecture, suppression et appels sans résultat", exactObjectProbe);
            addProbe(1, "opcode-iteration", "Instructions AVM2 · itération", "Clés et valeurs, activation et capture", exactIterationProbe);
            addProbe(1, "opcode-pool", "Instructions AVM2 · constantes ABC", "Indices des pools, types paramétrés et construction", exactPoolProbe);
            addProbe(1, "opcode-scalar", "Instructions AVM2 · Coercions numériques", "coerce_b, coerce_i, coerce_u, coerce_d, convert_d, convert_i, convert_u, convert_b", exactScalarProbe);
            addProbe(1, "opcode-unary", "Instructions AVM2 · Opérateurs unaires", "negate, increment, decrement, increment_i, decrement_i, not, typeof", exactUnaryProbe);
            addProbe(1, "opcode-number", "Instructions AVM2 · Calcul flottant", "subtract, multiply, divide, modulo", exactNumberProbe);
            addProbe(1, "opcode-order", "Instructions AVM2 · Ordre et égalité", "equals, strictequals, lessthan, lessequals, greaterthan, greaterequals", exactOrderProbe);
            addProbe(1, "opcode-literals", "Instructions AVM2 · pile et constantes", "Portée, constantes spéciales et débogage", exactLiteralsProbe);
            addProbe(1, "opcode-arithmetic", "Instructions AVM2 · calcul entier", "Débordement, produit modulo 2³² et ordre des opérandes", exactArithmeticProbe);
            addProbe(1, "opcode-sign", "Instructions AVM2 · extension de signe", "Bits de signe sur 1, 8 et 16 bits", exactSignProbe);
            addProbe(1, "opcode-coercion", "Instructions AVM2 · coercions", "Références nulles, chaîne nulle et objet inchangé", exactCoercionProbe);
            addProbe(1, "opcode-branches", "Instructions AVM2 · comparaisons et sauts", "Douze branchements avec égalité faible, stricte et NaN", exactBranchesProbe);
            addProbe(1, "numeric-choice", "Branches numériques", "Conditions imbriquées, signe de zéro et NaN", numericChoiceProbe);
            addProbe(1, "opcode-stack-merge", "Instructions AVM2 · fusion de pile", "Permutation de deux valeurs au point de convergence", exactStackMergeProbe);
            addProbe(1, "opcode-stack-evaluation", "Instructions AVM2 · ordre d’évaluation", "Appel empilé avant la condition, une fois par passage", exactStackEvaluationProbe);
            addProbe(1, "opcode-dispatch", "Instructions AVM2 · tables de sauts", "Cibles indexées, valeur par défaut et conditions booléennes", exactDispatchProbe);
            addProbe(1, "opcode-registers", "Instructions AVM2 · registres locaux", "Débordement, écriture générique et valeur empilée lors de kill", exactRegistersProbe);
            addProbe(1, "opcode-bits", "Instructions AVM2 · opérations binaires", "Décalages signés et non signés, masques et compléments", exactBitsProbe);
            addProbe(1, "opcode-throw", "Instructions AVM2 · exceptions", "Propagation sans conversion de la valeur levée", exactThrowProbe);
            addProbe(1, "opcode-memory-int", "Instructions AVM2 · mémoire entière", "Lecture et écriture sur 8, 16 et 32 bits", exactMemoryIntegerProbe);
            addProbe(1, "opcode-memory-float", "Instructions AVM2 · mémoire flottante", "Float32 et Float64 non alignés, sans déplacer le curseur", exactMemoryFloatProbe);
            addProbe(1, "opcode-memory-range", "Instructions AVM2 · limites du domaine", "Accès hors d’un ByteArray et taille minimale", exactMemoryRangeProbe);
        }

        private function exactXmlProbe():String
        {
            var raw:String = "a&b<q>\"'\t\n\r";
            var escaped:Array = codeXmlEscape(raw);
            check(escaped[0] == "a&amp;b&lt;q&gt;\"'", "esc_xelem " + escaped[0]);
            check(codeXmlEscape("  x & y ")[0] == "x &amp; y", "Espaces XML");
            check(codeXmlEscape(new XML("<v>ok</v>"))[0] == "<v>ok</v>", "Balisage XML");
            check(escaped[1] == "a&amp;b&lt;q>&quot;'&#x9;&#xA;&#xD;", "esc_xattr " + escaped[1]);
            var list:XMLList = codeDescendants(new XML("<r><v>12</v><g><v>34</v></g></r>"));
            check(list.length() == 2 && String(list[1]) == "34", "getdescendants");
            var dynamicList:XMLList = codeNamedDescendants(new XML("<r><v-a>ok</v-a><v>12</v></r>"), "v-a");
            check(dynamicList.length() == 1 && String(dynamicList[0]) == "ok", "Descendant XML dynamique");
            var root:XML = new XML("<root xmlns:a='urn:first' xmlns:b='urn:second'><a:x>1</a:x><b:x>2</b:x><x>3</x></root>");
            var first:XMLList = NamespaceMeasure.first(root);
            var late:XMLList = NamespaceMeasure.lookup(root, "urn:second");
            check(first.length() == 2 && String(first[0]) == "1" && String(first[1]) == "3", "Multiname constant et public");
            check(late.length() == 2 && String(late[0]) == "2" && String(late[1]) == "3", "Multiname calculé et public");
            check(String(root.x) == "3", "Restauration de l’espace de noms appelant");
            return "XML · échappement, descendants et espaces de noms";
        }

        private function codeWith(value:Object):* { return value.n; }
        private function codeXmlEscape(value:*):Array { return [value]; }
        private function codeDescendants(value:XML):XMLList { return value..v; }
        private function codeNamedDescendants(value:XML, key:String):XMLList { return value[key]; }
        private function codeHasNext(value:*, index:int):int { return index; }

        private function exactArithmeticProbe():String
        {
            check(codeAdd(int.MAX_VALUE, 1) === int.MIN_VALUE, "add_i ne déborde pas sur 32 bits");
            check(codeSubtract(int.MIN_VALUE, 1) === int.MAX_VALUE, "subtract_i ne déborde pas sur 32 bits");
            check(codeMultiply(int.MAX_VALUE, int.MAX_VALUE) === 1 && codeMultiply(-31, 67) === -2077, "multiply_i a perdu des bits du produit");
            check(codeNegate(int.MIN_VALUE) === int.MIN_VALUE && codeNegate(128) === -128, "negate_i a produit un résultat non signé");
            check(codeStack(17, 29) === 29, "L’ordre de dup/swap est incorrect");
            return "Entiers signés exacts, y compris 0x7fffffff × 0x7fffffff";
        }

        private function exactSignProbe():String
        {
            check(codeSign1(1) === -1 && codeSign1(2) === 0, "sxi1 ne masque pas les bits hauts");
            check(codeSign8(384) === -128 && codeSign8(383) === 127, "sxi8 ne propage pas le signe");
            check(codeSign16(98304) === -32768 && codeSign16(98303) === 32767, "sxi16 ne propage pas le signe");
            return "Les bits hauts sont ignorés et le signe est propagé sur 32 bits";
        }

        private function exactCoercionProbe():String
        {
            var value:Object = {};
            check(codeCoerceString(undefined) === null && codeCoerceString(41) === "41" &&
                codeConvertString(null) === "null", "coerce_s et convert_s ne sont pas distingués");
            check(codeCoerceObject(undefined) === null && codeCoerceObject(value) === value, "coerce_o modifie la référence");
            var caught:Boolean = false;
            try { codeConvertObject(null); }
            catch (error:TypeError) { caught = true; }
            check(caught && codeConvertObject(value) === value, "convert_o accepte une référence nulle");
            return "coerce_s, coerce_o et convert_o distingués";
        }

        private function exactBranchesProbe():String
        {
            check(codeComparisons(1, 2) === 2284 && codeComparisons(2, 1) === 2851 &&
                codeComparisons(1, 1) === 1685 && codeComparisons(NaN, 1) === 2095 &&
                codeComparisons("3", 3) === 2709, "Une branche AVM2 choisit une cible incorrecte");
            return "Douze branches sur cinq paires, y compris NaN et coercition";
        }

        private function exactDispatchProbe():String
        {
            check(codeSwitch(0) === 10 && codeSwitch(1) === 20 && codeSwitch(2) === 30 &&
                codeSwitch(-1) === -1 && codeSwitch(19) === -1 &&
                codeBooleanJump(true, true) === 1 && codeBooleanJump(true, false) === 2 &&
                codeBooleanJump(false, true) === 3 && codeBooleanJump(false, false) === 4,
                "Table de sauts ou condition booléenne incorrecte");
            return "Trois cibles, deux défauts et les quatre valeurs booléennes";
        }

        private function numericChoiceProbe():String
        {
            check(chooseNumber(2, 5) === 7 && chooseNumber(5, 2) === 3, "Mauvaise branche du calcul");
            check(1 / chooseNumber(-0.0, 0) === -Infinity, "Le signe de zéro a changé");
            check(isNaN(chooseNumber(NaN, 2)), "La comparaison avec NaN a choisi la mauvaise branche");
            return "Conditions imbriquées, NaN et zéro signé";
        }

        public static function chooseNumber(a:Number, b:Number):Number
        {
            return a < b ? a + b : a === b ? a : a - b;
        }

        private function exactStackMergeProbe():String
        {
            var first:Object = {id:1};
            var second:Object = {id:2};
            var taken:Array = codeMergePair(first, second, true);
            var skipped:Array = codeMergePair(first, second, false);
            check(taken[0] === second && taken[1] === first && skipped[0] === first && skipped[1] === second,
                "La fusion a écrasé une des références de la pile");
            return "Deux références permutées dans une seule branche";
        }

        private function exactStackEvaluationProbe():String
        {
            var order:String = "";
            var load:Function = function():int { order += "A"; return 12; };
            var take:Function = function():Boolean { order += "B"; return true; };
            check(codeStackEvaluation(load, take) === 16 && order == "AB", "Un appel a été déplacé ou répété à la fusion");
            return "Les appels précèdent la fusion dans l’ordre A puis B";
        }

        private function workingMemory():ByteArray
        {
            var bytes:ByteArray = new ByteArray();
            bytes.length = ApplicationDomain.MIN_DOMAIN_MEMORY_LENGTH;
            bytes.position = 101;
            return bytes;
        }

        private function exactRegistersProbe():String
        {
            var value:Object = {marker:18};
            var registers:Array = codeRegisters(int.MAX_VALUE, int.MIN_VALUE, "2", value);
            check(registers[0] === int.MIN_VALUE && registers[1] === int.MAX_VALUE && registers[2] === 2 &&
                registers[3] === value && registers[4] === undefined, "Un registre ou sa copie empilée a changé");
            return "Débordement signé exact, conversion numérique et conservation de l’objet après kill";
        }

        private function exactBitsProbe():String
        {
            var results:Array = codeBits(-16, 36);
            check(results.join(",") === "-256,-1,268435455,32,-12,-44,15", "Une opération de bits ou le masque du décalage est incorrect");
            return "Sept opérations, décalage de 36 ramené à 4 et résultat non signé exact";
        }

        private function exactThrowProbe():String
        {
            var value:Object = {marker:19};
            var caught:*;
            try { codeRaise(value); }
            catch (error:*) { caught = error; }
            check(caught === value, "throw a changé l’identité de l’objet");
            return "L’objet levé traverse l’appel et conserve son identité";
        }

        private function exactMemoryIntegerProbe():String
        {
            var domain:ApplicationDomain = ApplicationDomain.currentDomain;
            var saved:ByteArray = domain.domainMemory;
            var bytes:ByteArray = workingMemory();
            domain.domainMemory = bytes;
            var value:Number;
            try { value = codeMemoryInteger(9, -11259375); }
            finally { domain.domainMemory = saved; }
            check(value === -11259375 + 4660 + 128 && bytes[9] === 128 && bytes[10] === 0x34 && bytes[11] === 0x12 &&
                bytes[12] === 0x11 && bytes.position === 101, "Mémoire entière, endian ou position incorrects");
            return "Trois largeurs, little-endian et conservation de position";
        }

        private function exactMemoryFloatProbe():String
        {
            var domain:ApplicationDomain = ApplicationDomain.currentDomain;
            var saved:ByteArray = domain.domainMemory;
            var bytes:ByteArray = workingMemory();
            domain.domainMemory = bytes;
            var value:Number;
            try { value = codeMemoryFloat(17, 1.25, -2.125); }
            finally { domain.domainMemory = saved; }
            check(value === -0.875 && bytes[20] === 0x3f && bytes[28] === 0xc0 && bytes.position === 101,
                "Mémoire flottante ou ordre des octets incorrect");
            return "Float32 et Float64 non alignés, lecture exacte";
        }

        private function exactMemoryRangeProbe():String
        {
            var domain:ApplicationDomain = ApplicationDomain.currentDomain;
            var saved:ByteArray = domain.domainMemory;
            var bytes:ByteArray = workingMemory();
            domain.domainMemory = bytes;
            var bounds:int = 0;
            try
            {
                try { codeReadMemory(-1); }
                catch (negative:RangeError) { bounds++; }
                try { codeReadMemory(bytes.length - 3); }
                catch (crossesEnd:RangeError) { bounds++; }
                try { bytes.length = 5; }
                catch (belowMinimum:RangeError) { bounds++; }
            }
            finally { domain.domainMemory = saved; }
            check(bounds == 3 && bytes.length == ApplicationDomain.MIN_DOMAIN_MEMORY_LENGTH, "Les limites du domaine ne sont pas respectées");
            return "Indices négatifs, fin du tampon et longueur minimale vérifiés";
        }


        private function exactScalarProbe():String
        {
            var values:Array = codeScalar("3.9");
            check(values.join(",") == "true,3,3,3.9,3.9,3,3,true", "Résultats incorrects · " + values.join(", "));
            check(codeScalar(-1.75)[2] === uint.MAX_VALUE && !codeScalar(0)[0], "Entier non signé ou zéro incorrect");
            return "Coercions numériques · " + values.join(", ");
        }

        private function exactUnaryProbe():String
        {
            var values:Array = codeUnary(4.5);
            check(values.join(",") == "-4.5,5.5,3.5,5,3,false,number", "Résultats incorrects · " + values.join(", "));
            check(codeUnary(int.MIN_VALUE)[4] === int.MAX_VALUE && codeUnary(int.MAX_VALUE)[3] === int.MIN_VALUE, "Débordement signé incorrect");
            return "Opérateurs unaires · " + values.join(", ");
        }

        private function exactNumberProbe():String
        {
            var values:Array = codeNumber(17, 4);
            check(values.join(",") == "13,68,4.25,1", "Résultats incorrects · " + values.join(", "));
            check(isNaN(codeNumber(2, 0)[3]) && codeNumber(-1, 0)[2] === -Infinity, "Division par zéro incorrecte");
            return "Calcul flottant · " + values.join(", ");
        }

        private function exactOrderProbe():String
        {
            var values:Array = codeOrder("4", 4);
            check(values.join(",") == "true,false,false,true,false,true", "Résultats incorrects · " + values.join(", "));
            check(codeOrder(NaN, NaN).join(",") == "false,false,false,false,false,false", "Comparaison de NaN incorrecte");
            return "Ordre et égalité · " + values.join(", ");
        }

        private function exactLiteralsProbe():String
        {
            var values:Array = codeLiterals();
            check(values.length == 6 && values[0] === null && values[1] === undefined && values[2] === true &&
                values[3] === false && isNaN(values[4]) && values[5] === this, "Une constante ou la portée a changé");
            var marker:Object = {n:12};
            check(codeWith(marker) === 12 && codeWith({n:false}) === false, "Portée dynamique with");
            var registers:Array = codeReceiver(marker);
            check(registers[0] === marker && registers[1] === this, "Registre zéro et portée du receveur");
            return "Valeurs spéciales et objet receveur conservés";
        }

        private function exactBaseProbe():String
        {
            var receiver:Measure = new Measure();
            check(receiver is IMeasure && receiver is BaseMeasure && receiver.last == 17 && Measure.OFFSET == 1,
                "Échec de l’initialisation du script, de la classe ou du constructeur parent");
            check(receiver.record(7) == 9 && receiver.record(-3) == -1, "Appel hérité ou accesseur incorrect");
            check(codeLexCall({fn:function(n:int):int { return n * 3; }}) === 21, "Résultat de l’appel lexical incorrect");
            receiver.write(51);
            check(receiver.last == 51, "Appel parent sans valeur de retour");
            return "Appels à super et lecture après affectation";
        }

        private function exactTypesProbe():String
        {
            var a:Array = [7];
            var yes:Array = codeTypes(a);
            var no:Array = codeTypes({});
            check(yes[0] === a && yes[1] && yes[2] && yes[3] && yes[4] === a, "Le tableau a perdu son type");
            check(no[0] === null && !no[1] && !no[2] && !no[3] && no[4] === null, "Objet converti en tableau");
            return "Types statiques et dynamiques sur deux objets";
        }

        private function exactObjectProbe():String
        {
            var a:Array = [];
            codeAppend(a, 27);
            check(a.length == 1 && a[0] === 27, "Appel sans résultat ignoré");
            check(codeRecord(a).join(",") == "true,27,true,false", "Propriété incorrecte après suppression");
            return "Appel, affectation, appartenance et suppression";
        }

        private function exactIterationProbe():String
        {
            var cursor:int = codeHasNext([3], 0);
            check(cursor > 0 && codeHasNext([3], cursor) == 0 && codeHasNext([], 0) == 0, "hasnext");
            check(codeSum({a:5, b:8}) == 15 && codeSum({}) == 0, "Itération incorrecte");
            var f:Function = codeClosure(17);
            check(f(5) == 22 && f(-1) == 21, "La fermeture a perdu son état");
            return "Conteneur vide, deux clés et compteur capturé";
        }

        private function exactPoolProbe():String
        {
            var a:Array = codePool();
            check(a[0] === -1234567 && a[1] === 123.125 && a[2] === "café" && a[3] === 3,
                "Constante ABC ou longueur du vecteur incorrecte");
            var literals:Array = codeExtraPool();
            check(literals[0] === 4275878552 && literals[1] is Namespace &&
                literals[1].uri == "urn:studio:measure", "Constantes uint et Namespace");
            check(literals[2] === Lab && literals[3] === Lab && literals[4] === Lab, "Résolution des classes globales");
            check(literals[5] === 9, "Appel statique direct");
            return "Constantes numériques, chaîne UTF-8 et vecteur typé";
        }

        // Les sections .compiled conservent les corps ASC et leurs indices de pool.
        private function codeRecord(a:Array):Array
        {
            var record:Object = {n:0};
            record.n = a[0];
            var before:Boolean = ("n" in record);
            var saved:* = record.n;
            var removed:Boolean = delete record.n;
            return [before, saved, removed, ("n" in record)];
        }

        private function codeSum(a:Object):int
        {
            var sum:int = 0;
            for (var key:String in a) sum += key.length;
            for each (var n:int in a) sum += n;
            return sum;
        }

        private function codeClosure(n:int):Function
        {
            return function(delta:int):int { n += delta; return n; };
        }

        private function codePool():Array
        {
            var v:Vector.<int> = new Vector.<int>(3);
            return [-1234567, 123.125, "café", v.length];
        }

        // Les autres sections remplacent le corps et réutilisent les références du compilateur.
        private function codeReceiver(other:Object):Array { return [other, this]; }
        private function codeExtraPool():Array { return [Lab]; }
        private function codeLexCall(receiver:Object):* { return receiver.fn(7); }
        private function codeTypes(a:*):Array { return [a is Array]; }
        private function codeAppend(a:Array, value:*):void { a.push(value); }
        private function codeScalar(a:*):Array { throw new Error("P-code scalar absent"); }
        private function codeUnary(a:*):Array { throw new Error("P-code unary absent"); }
        private function codeNumber(a:*, b:*):Array { throw new Error("P-code number absent"); }
        private function codeOrder(a:*, b:*):Array { throw new Error("P-code order absent"); }
        private function codeLiterals():Array { throw new Error("P-code des constantes absent"); }
        private function codeAdd(a:int, b:int):* { throw new Error("P-code add_i absent"); }
        private function codeSubtract(a:int, b:int):* { throw new Error("P-code subtract_i absent"); }
        private function codeMultiply(a:int, b:int):* { throw new Error("P-code multiply_i absent"); }
        private function codeNegate(a:int):* { throw new Error("P-code negate_i absent"); }
        private function codeStack(a:int, b:int):* { throw new Error("P-code pile absent"); }
        private function codeSign1(value:int):* { throw new Error("P-code sxi1 absent"); }
        private function codeSign8(value:int):* { throw new Error("P-code sxi8 absent"); }
        private function codeSign16(value:int):* { throw new Error("P-code sxi16 absent"); }
        private function codeCoerceString(value:*):* { throw new Error("P-code coerce_s absent"); }
        private function codeConvertString(value:*):* { throw new Error("P-code convert_s absent"); }
        private function codeCoerceObject(value:*):* { throw new Error("P-code coerce_o absent"); }
        private function codeConvertObject(value:*):* { throw new Error("P-code convert_o absent"); }
        private function codeMemoryInteger(address:int, value:int):* { throw new Error("P-code mémoire entière absent"); }
        private function codeMemoryFloat(address:int, a:Number, b:Number):* { throw new Error("P-code mémoire flottante absent"); }
        private function codeReadMemory(address:int):* { throw new Error("P-code li32 absent"); }
        private function codeComparisons(a:*, b:*):* { throw new Error("P-code de branchement absent"); }
        private function codeMergePair(a:*, b:*, test:Boolean):Array { throw new Error("P-code de fusion absent"); }
        private function codeStackEvaluation(load:Function, take:Function):* { throw new Error("P-code d’évaluation absent"); }
        private function codeSwitch(value:int):* { throw new Error("P-code lookupswitch absent"); }
        private function codeBooleanJump(a:Boolean, b:Boolean):* { throw new Error("P-code iftrue/iffalse absent"); }
        private function codeRegisters(a:*, b:*, c:*, d:*):Array { throw new Error("P-code des registres absent"); }
        private function codeBits(a:int, b:int):Array { throw new Error("P-code des bits absent"); }
        private function codeRaise(value:*):void { throw new Error("P-code throw absent"); }
