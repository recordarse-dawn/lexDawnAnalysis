"""Execute the small subset of quadruples exercised by our regression examples."""
import ast
import operator
import re


def execute_ir(path):
    # Quoted literals can contain commas, parentheses and escaped quotes.
    field = r"""(?:'(?:\\.|[^'\\])*'|"(?:\\.|[^"\\])*"|[^, '"\t]+)"""
    pattern = re.compile(r"\(" + ", ".join(["(" + field + ")"] * 4) + r"\)")
    code = []
    functions = {}
    labels = {}
    for line in path.read_text(encoding="utf8").splitlines():
        match = pattern.fullmatch(line)
        assert match, line
        quad = match.groups()
        if quad[0] == "func":
            functions[quad[3]] = len(code) + 1
        if quad[0] == "label":
            assert quad[3] not in labels
            labels[quad[3]] = len(code) + 1
        code.append(quad)
    for op, _, _, dest in code:
        if op in ("jmp", "jz", "jnz"):
            assert dest in labels

    binary = {"+": operator.add, "-": operator.sub, "*": operator.mul,
              "==": operator.eq, "!=": operator.ne, "<": operator.lt,
              "<=": operator.le, ">": operator.gt, ">=": operator.ge}
    output = []
    steps = 0

    def call(name, args):
        nonlocal steps
        if name == "printf":
            text = args[0] % tuple(args[1:])
            output.append(text)
            return len(text)
        pc = functions[name]
        local = {}
        pending = []
        params = iter(args)

        def value(x):
            if x in local:
                return local[x]
            if x.startswith("'"):
                return ord(ast.literal_eval(x))
            if x.startswith('"'):
                return ast.literal_eval(x)
            return float(x) if any(c in x for c in ".eE") else int(x)

        while True:
            steps += 1
            assert steps < 100000, "possible infinite loop"
            op, x, y, dest = code[pc]
            pc += 1
            if op == "param":
                local[dest] = next(params)
            elif op == "var":
                local.pop(dest, None)
            elif op == "arg":
                pending.append(value(x))
            elif op == "call":
                first = len(pending) - int(y)
                assert first >= 0
                local[dest] = call(x, pending[first:])
                del pending[first:]
            elif op == "ret":
                assert not pending and not list(params)
                return value(x)
            elif op == "jmp" or (op == "jz" and not value(x)) or (op == "jnz" and value(x)):
                pc = labels[dest]
            elif op in ("label", "jz", "jnz"):
                continue
            elif op == "=":
                local[dest] = value(x)
            elif op == "cast":
                local[dest] = int(value(x)) if y in ("int", "char") else float(value(x))
            elif op == "!":
                local[dest] = int(not value(x))
            elif op == "neg":
                local[dest] = -value(x)
            elif op in ("/", "%"):
                a, b = value(x), value(y)
                q = a / b
                if isinstance(a, int) and isinstance(b, int):
                    q = int(q)
                local[dest] = q if op == "/" else a - q * b
            elif op in binary:
                result = binary[op](value(x), value(y))
                local[dest] = int(result) if isinstance(result, bool) else result
            else:
                raise AssertionError((name, code[pc - 1]))

    return call("main", []), "".join(output)
