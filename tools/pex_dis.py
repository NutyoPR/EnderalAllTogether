#!/usr/bin/env python3
"""Reads a compiled Skyrim .pex script into its objects, variables, properties and functions, with every instruction and
the declared type of every variable, so a call can be told apart by what it is called on (ImageSpaceModifier.Remove is
not MusicType.Remove). Used by tools/scene_inventory.py; on its own it prints a disassembly:

    python3 -I tools/pex_dis.py <file.pex> [<function name>]
"""
import struct
import sys

# opcode -> number of fixed arguments; the call opcodes add a counted list of variable arguments.
FIXED_ARGS = {
    0: 0, 1: 3, 2: 3, 3: 3, 4: 3, 5: 3, 6: 3, 7: 3, 8: 3, 9: 3, 10: 2, 11: 2, 12: 2, 13: 2, 14: 2, 15: 3, 16: 3, 17: 3,
    18: 3, 19: 3, 20: 1, 21: 2, 22: 2, 23: 3, 24: 2, 25: 3, 26: 1, 27: 3, 28: 3, 29: 3, 30: 2, 31: 2, 32: 3, 33: 3,
    34: 4, 35: 4,
}
VARARGS = {23, 24, 25}

OPCODES = [
    "nop", "iadd", "fadd", "isub", "fsub", "imul", "fmul", "idiv", "fdiv", "imod", "not", "ineg", "fneg", "assign",
    "cast", "cmp_eq", "cmp_lt", "cmp_le", "cmp_gt", "cmp_ge", "jmp", "jmpt", "jmpf", "callmethod", "callparent",
    "callstatic", "return", "strcat", "propget", "propset", "array_create", "array_length", "array_getelement",
    "array_setelement", "array_findelement", "array_rfindelement",
]


class Value:
    """An instruction argument: kind is "id", "str", "int", "float", "bool" or "none"."""

    __slots__ = ("kind", "value")

    def __init__(self, kind, value=None):
        self.kind, self.value = kind, value

    def __repr__(self):
        if self.kind == "id":
            return self.value
        if self.kind == "str":
            return '"' + self.value + '"'
        if self.kind == "none":
            return "None"
        return repr(self.value)


class Function:
    def __init__(self, name, state, returns, flags, params, locals_, code):
        self.name, self.state, self.returns, self.flags = name, state, returns, flags  # flags & 1: global
        self.params, self.locals, self.code = params, locals_, code  # params/locals: [(name, type)]
        self.types = {n.lower(): t.lower() for n, t in params + locals_}


class Script:
    def __init__(self, name, parent):
        self.name, self.parent = name, parent
        self.flags, self.user_flags = 0, {}  # user_flags: bit index -> name (Hidden, Conditional)
        self.variables = {}   # lower name -> lower type
        self.properties = {}  # lower name -> (type, auto variable)
        self.property_list = []  # (name, type) as declared
        self.functions = {}   # lower name -> Function (empty state first, other states only when not there)
        self.all_functions = []  # every function of every state, property accessors included

    def type_of(self, function, name):
        key = name.lower()
        if key == "self":
            return self.name.lower()
        if function and key in function.types:
            return function.types[key]
        return self.variables.get(key)


class Reader:
    def __init__(self, data):
        self.d, self.p = data, 0

    def take(self, fmt):
        v = struct.unpack_from(">" + fmt, self.d, self.p)
        self.p += struct.calcsize(">" + fmt)
        return v if len(v) > 1 else v[0]

    def wstring(self):
        n = self.take("H")
        s = self.d[self.p:self.p + n].decode("cp1252")
        self.p += n
        return s


def parse(data):
    """Every object (script) in the .pex bytes."""
    r = Reader(data)
    if r.take("I") != 0xFA57C0DE:
        raise ValueError("not a pex")
    r.take("BBHQ")
    for _ in range(3):
        r.wstring()
    strings = [r.wstring() for _ in range(r.take("H"))]
    if r.take("B"):  # debug info
        r.take("Q")
        for _ in range(r.take("H")):
            r.take("HHHB")
            lines = r.take("H")
            r.p += 2 * lines
    user_flags = {}
    for _ in range(r.take("H")):
        name = strings[r.take("H")]
        user_flags[r.take("B")] = name
    s = lambda: strings[r.take("H")]

    def value():
        t = r.take("B")
        if t == 1:
            return Value("id", s())
        if t == 2:
            return Value("str", s())
        if t == 3:
            return Value("int", r.take("i"))
        if t == 4:
            return Value("float", r.take("f"))
        if t == 5:
            return Value("bool", bool(r.take("B")))
        return Value("none")

    def function(script, name, state):
        returns = s()
        r.take("H")  # doc
        r.take("I")  # user flags
        flags = r.take("B")
        params = [(s(), s()) for _ in range(r.take("H"))]
        locals_ = [(s(), s()) for _ in range(r.take("H"))]
        code = []
        for _ in range(r.take("H")):
            op = r.take("B")
            fixed = [value() for _ in range(FIXED_ARGS[op])]
            extra = [value() for _ in range(value().value)] if op in VARARGS else []
            code.append((OPCODES[op], fixed, extra))
        f = Function(name, state, returns, flags, params, locals_, code)
        script.all_functions.append(f)
        return f

    scripts = []
    for _ in range(r.take("H")):
        script = Script(s(), None)
        r.take("I")
        script.parent = s()
        script.user_flags = user_flags
        r.take("H")
        script.flags = r.take("I")
        r.take("H")
        for _ in range(r.take("H")):
            vname, vtype = s(), s()
            r.take("I")
            value()
            script.variables[vname.lower()] = vtype.lower()
        for _ in range(r.take("H")):
            pname, ptype = s(), s()
            r.take("H")
            r.take("I")
            flags = r.take("B")
            auto = None
            if flags & 4:
                auto = s()
            else:
                if flags & 1:
                    function(script, pname + ".get", "")
                if flags & 2:
                    function(script, pname + ".set", "")
            script.properties[pname.lower()] = (ptype.lower(), auto)
            script.property_list.append((pname, ptype))
        for _ in range(r.take("H")):
            state = s()
            for _ in range(r.take("H")):
                fname = s()
                f = function(script, fname, state)
                # The empty state's function wins over a named state's, whichever the file lists first.
                if state == "":
                    script.functions[fname.lower()] = f
                else:
                    script.functions.setdefault(fname.lower(), f)
        scripts.append(script)
    return scripts


def load(path):
    with open(path, "rb") as f:
        return parse(f.read())[0]


def main():
    script = load(sys.argv[1])
    only = sys.argv[2].lower() if len(sys.argv) > 2 else None
    print(f"Scriptname {script.name} extends {script.parent}")
    for f in script.functions.values():
        if only and f.name.lower() != only:
            continue
        state = f"{f.state}." if f.state else ""
        print(f"== {state}{f.name}({', '.join(t + ' ' + n for n, t in f.params)})")
        for i, (op, fixed, extra) in enumerate(f.code):
            args = " ".join(map(repr, fixed))
            print(f"  {i:3} {op} {args}" + (f" ({', '.join(map(repr, extra))})" if extra else ""))


if __name__ == "__main__":
    main()
