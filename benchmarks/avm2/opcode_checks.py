"""Independent ABC wire fixtures. The synthetic method is never executed by a player."""

import re
import subprocess


# One row per high nibble. A dash is an unassigned byte, ! is a non-assemblable VM entry.
# Operand patterns are independent of FlashCore's opcode and operand-count tables.
LAYOUT = """
- bkpt nop throw getsuper:u setsuper:u dxns:u dxnslate kill:u label lf32x4 sf32x4 ifnlt:j ifnle:j ifngt:j ifnge:j
jump:j iftrue:j iffalse:j ifeq:j ifne:j iflt:j ifle:j ifgt:j ifge:j ifstricteq:j ifstrictne:j lookupswitch:t pushwith popscope nextname hasnext
pushnull pushundefined pushfloat:u nextvalue pushbyte:b pushshort:s pushtrue pushfalse pushnan pop dup swap pushstring:u pushint:u pushuint:u pushdouble:u
pushscope pushnamespace:u hasnext2:uu - - li8 li16 li32 lf32 lf64 si8 si16 si32 sf32 sf64 -
newfunction:z call:u construct:u callmethod:uu callstatic:zu callsuper:uu callproperty:uu returnvoid returnvalue constructsuper:u constructprop:uu callsuperid:! callproplex:uu callinterface:u callsupervoid:uu callpropvoid:uu
sxi1 sxi8 sxi16 applytype:u pushfloat4:u newobject:u newarray:u newactivation newclass:z getdescendants:u newcatch:z deldescendants:u - findpropstrict:u findproperty:u finddef:u
getlex:u setproperty:u getlocal:u setlocal:u getglobalscope getscopeobject:a getproperty:u getouterscope:u initproperty:u setpropertylate:! deleteproperty:u deletepropertylate getslot:u setslot:u getglobalslot:u setglobalslot:u
convert_s esc_xelem esc_xattr convert_i convert_u convert_d convert_b convert_o checkfilter convert_f unplus convert_f4 - - - -
coerce:u coerce_b coerce_a coerce_i coerce_d coerce_s astype:u astypelate coerce_u coerce_o - - - - - -
negate increment inclocal:u decrement declocal:u typeof not bitnot - - - - - - - -
add subtract multiply divide modulo lshift rshift urshift bitand bitor bitxor equals strictequals lessthan lessequals greaterthan
greaterequals instanceof istype:u istypelate in - - - - - - - - - - -
increment_i decrement_i inclocal_i:u declocal_i:u negate_i add_i subtract_i multiply_i - - - - - - - -
getlocal0 getlocal1 getlocal2 getlocal3 setlocal0 setlocal1 setlocal2 setlocal3 - - - - - - - -
- - - - - - - - - - - - - invalid:! abs_jump:! debug:d
debugline:v debugfile:u bkptline:v timestamp - verifypass:! alloc:! mark:! wb:! prologue:! sendenter:! doubletoatom:! sweep:! codegenop:! verifyop:! decode:!
"""
FIELDS = {
    "u": ("1", b"\x01"), "z": ("0", b"\0"), "uu": ("1 257", b"\x01\x81\x02"),
    "zu": ("0 257", b"\0\x81\x02"), "v": ("1073741823", b"\xff\xff\xff\xff\x03"),
    "b": ("-128", b"\x80"), "s": ("65535", b"\xff\xff\x03"), "a": ("254", b"\xfe"),
    "d": ("1 1 200 128", b"\x01\x01\xc8\x80\x01"), "": ("", b""),
}


def formats():
    rows = [line.split() for line in LAYOUT.strip().splitlines()]
    if len(rows) != 16 or any(len(row) != 16 for row in rows):
        raise ValueError("Invalid AVM2 wire reference")
    return {f"{index:02X}": (item.partition(":")[0], item.partition(":")[2])
            for index, item in enumerate(sum(rows, [])) if item != "-"}


def u30(value):
    return bytes([value]) if value < 128 else bytes([128 | value & 127]) + u30(value >> 7)


def method(code):
    # ABC 47.16 has float and float4 pools. Supply valid references for all pool,
    # class, local, scope and exception indices without borrowing anything from Lab.
    pools = (b"\x02\x01\x02\x01\x02" + bytes(8) + b"\x02" + bytes(4) + b"\x02" + bytes(16)
             + b"\x02\x01X\x02\x16\0\x01\x02\x07\x01\x01")
    signature = bytes.fromhex("01 00 00 00 00 00")  # one method, no metadata
    cls = bytes.fromhex("01 01 00 00 00 00 00 00 00 00")  # class and no scripts
    frame = b"\x01\x00\x08" + u30(258) + b"\0" + u30(255)
    return (bytes.fromhex("10 00 2f 00") + pools + signature + cls + frame + u30(len(code)) + code
            + bytes.fromhex("01 00 01 00 00 00 00"))


def validate(cli, work, table, wrap, extract):
    expected = formats()
    entries = [line.split("\t") for line in table.decode().splitlines()]
    if len(entries) != 192 or [line[0] for line in entries] != list(expected):
        raise ValueError("FlashTool and the 192-entry AVM2 reference disagree")
    code = bytearray()
    listing = []
    internal = {}
    for key, name, _, kind in entries:
        mnemonic, form = expected[key]
        if mnemonic != name or kind != ("internal" if form == "!" else "known"):
            raise ValueError(f"Incorrect opcode at 0x{key} ({name})")
        offset = len(code)
        op = int(key, 16)
        if form == "!":
            internal[op] = name
            continue
        if form == "j":
            # Branch deltas are relative to the following instruction.
            args, data = "L0000", (-offset - 4).to_bytes(3, "little", signed=True)
        elif form == "t":
            # All switch deltas are relative to the opcode itself.
            args = f"L0000 L{offset:04X} L{offset + 11:04X}"
            data = (-offset).to_bytes(3, "little", signed=True) + bytes.fromhex("01 00 00 00 0b 00 00")
        else:
            args, data = FIELDS[form]
        code.extend(bytes([op]) + data)
        listing.append(f"L{offset:04X}:  {name} {args}".rstrip())

    source, patch, target = (work / f"codec.{ext}" for ext in ("swf", "pcode", "edited.swf"))
    read = [cli, "abc-pcode", source, "0", "0"]
    edit = [cli, "--owner", "abc-edit", source, "0", "0", patch, target]
    abc = method(code)
    source.write_bytes(wrap(abc))
    pcode = subprocess.check_output(read).decode("utf-8")
    decoded = [line.partition(";")[0].rstrip() for line in pcode.splitlines() if re.match(r"L\w+:  ", line)]
    for actual, wanted in zip(decoded, listing, strict=True):
        if actual != wanted:
            raise ValueError(f"Unexpected disassembly: {actual!r}, expected {wanted!r}")
    patch.write_text(pcode, encoding="utf-8")
    subprocess.run(edit, check=True, capture_output=True)
    if list(extract(target.read_bytes())) != [abc]:
        raise ValueError("P-code round trip changed the ABC bytes")

    def refused(command, marker):
        result = subprocess.run(command, capture_output=True)
        if result.returncode != 1 or marker.encode() not in result.stderr:
            raise ValueError(f"Expected a controlled rejection for {marker}: {result.stderr!r}")

    # Each non-empty operand encoding must fail if the last byte is missing.
    for pattern in ("u", "uu", "zu", "v", "b", "s", "a", "d", "j", "t"):
        op = next(int(key, 16) for key, (_, form) in expected.items() if form == pattern)
        data = {"j": bytes(3), "t": bytes(7)}.get(pattern)
        if data is None:
            data = FIELDS[pattern][1]
        source.write_bytes(wrap(method(bytes([op]) + data[:-1])))
        refused(read, "lookupswitch" if pattern == "t" else "tronqu")
    for op, name in internal.items():
        source.write_bytes(wrap(method(bytes([op]))))
        refused(read, name)
    source.write_bytes(wrap(abc))
    for name in internal.values():
        patch.write_text(f".stack 1\n.locals 1\n.scope 0 1\n{name}\n", encoding="utf-8")
        refused(edit, name)
    return {name: "rejected" if form == "!" else "roundtrip" for name, form in expected.values()}
