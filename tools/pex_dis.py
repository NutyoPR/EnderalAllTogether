#!/usr/bin/env python3
"""Reads a compiled Skyrim .pex script into its objects, variables, properties and functions, with every instruction and
the declared type of every variable, so a call can be told apart by what it is called on (ImageSpaceModifier.Remove is
not MusicType.Remove). Used by tools/scene_inventory.py; on its own it prints a disassembly:

    python3 -I tools/pex_dis.py <file.pex> [<function name>]
"""
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import pex_stubs  # noqa: E402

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
    def __init__(self, name, state, returns, params, locals_, code):
        self.name, self.state, self.returns = name, state, returns
        self.params, self.locals, self.code = params, locals_, code  # params/locals: [(name, type)]
        self.types = {n.lower(): t.lower() for n, t in params + locals_}


class Script:
    def __init__(self, name, parent):
        self.name, self.parent = name, parent
        self.variables = {}   # lower name -> lower type
        self.properties = {}  # lower name -> (type, auto variable)
        self.functions = {}   # lower name -> Function (empty state first, other states only when not there)

    def type_of(self, function, name):
        key = name.lower()
        if key == "self":
            return self.name.lower()
        if function and key in function.types:
            return function.types[key]
        return self.variables.get(key)


def load(path):
    data = open(path, "rb").read()
    r = pex_stubs.Reader(data)
    strings, _ = pex_stubs.read_header(r)
    s = lambda: strings[r.take("H")]

    def value():
        t = r.take("B")
        if t == 1:
            return Value("id", strings[r.take("H")])
        if t == 2:
            return Value("str", strings[r.take("H")])
        if t == 3:
            return Value("int", r.take("i"))
        if t == 4:
            return Value("float", r.take("f"))
        if t == 5:
            return Value("bool", bool(r.take("B")))
        return Value("none")

    def function(name, state):
        returns = s()
        r.take("H")
        r.take("I")
        r.take("B")
        params = [(s(), s()) for _ in range(r.take("H"))]
        locals_ = [(s(), s()) for _ in range(r.take("H"))]
        code = []
        for _ in range(r.take("H")):
            op = r.take("B")
            fixed = [value() for _ in range(pex_stubs.FIXED_ARGS[op])]
            extra = []
            if op in pex_stubs.VARARGS:
                extra = [value() for _ in range(value().value)]
            code.append((OPCODES[op], fixed, extra))
        return Function(name, state, returns, params, locals_, code)

    scripts = []
    for _ in range(r.take("H")):
        script = Script(s(), None)
        r.take("I")
        script.parent = s()
        r.take("H")
        r.take("I")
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
                    function(pname + ".get", "")
                if flags & 2:
                    function(pname + ".set", "")
            script.properties[pname.lower()] = (ptype.lower(), auto)
        for _ in range(r.take("H")):
            state = s()
            for _ in range(r.take("H")):
                fname = s()
                f = function(fname, state)
                # The empty state's function wins over a named state's, whichever the file lists first.
                if state == "":
                    script.functions[fname.lower()] = f
                else:
                    script.functions.setdefault(fname.lower(), f)
        scripts.append(script)
    return scripts[0]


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
