"""Run all stages in an isolated directory, preserving the user's output.txt."""
from check_ir import execute_ir
from pathlib import Path
from subprocess import run
from tempfile import TemporaryDirectory

root = Path(__file__).resolve().parents[1]
stages = ["lexical_analysis", "syntax_analysis", "semantic_analysis"]
cases = [
    (0, (root / "examples" / name).read_text(encoding="utf8")) for name in ("basic.c", "fibonacci.c", "scopes.c")
] + [
    (0, '\ufeffint main(){int a=1,b=a+2; {char a=\'x\';} return b;}'),
    (0, 'int main(){if(1)if(0);else printf("a, > b");return f(2,3);} double f(int x,float y){return x+y;}'),
    (0, 'int main(){double d=.3e-2; while(d>=0 && !(d==1 || d<2)) d=d/2;return 0;}'),
    (0, r"""int main(){char c='\x41', d='\101';printf("a, > \" %c", c);return d;}"""),
    (1, 'int main(){} @'),
    (1, 'int main(){int x=12abc;}'),
    (1, 'int main(){int x=1e+;}'),
    (1, 'int main(){/*'),
    (1, "int main(){char a='ab';}"),
    (2, 'int main(){int a=1 return a;}'),
    (2, 'int main(){return 1+;}'),
    (2, 'int main(){if (1) { }'),
    (2, 'int main(){printf(1,);}'),
    (2, 'int main(){return ' + '(' * 300 + '1' + ')' * 300 + ';}'),
    (3, 'int main(){int x,x;}'),
    (3, 'int main(){x=2;}'),
    (3, 'int main(){{int x;}return x;}'),
    (3, 'int main(){return 1%2.0;}'),
    (3, 'int main(){int x="abc";}'),
    (3, 'int main(){return;}'),
    (3, 'int main(){printf(123);}'),
    (3, 'int main(){int a;a();}'),
    (3, 'int main(){unknown();}'),
    (3, 'int f(int x){int x;} int main(){}'),
    (3, 'int f(int x){return x;} int main(){f();}'),
    (3, 'int main(){} int main(){}'),
]

with TemporaryDirectory() as tmp:
    work = Path(tmp)
    for stage in stages + ["intermediate_code"]:
        run(["gcc", "-std=c11", "-Wall", "-Wextra", "-Wpedantic", "-Werror",
             str(root / "src" / (stage + ".c")), "-o", stage + ".exe"], cwd=work, check=True)
    for expected, code in cases:
        (work / "input.c").write_text(code, encoding="utf8")
        for i, stage in enumerate(stages, 1):
            args = ["input.c"] if i == 1 else ["--symbols"] if i == 3 else []
            p = run([work / (stage + ".exe"), *args], cwd=work, capture_output=True, timeout=5)
            if p.returncode != int(i == expected):
                raise AssertionError((stage, code, p.returncode, p.stdout, p.stderr))
            if i == expected:
                if i == 1 and code.endswith("@"):
                    run_bad = run([work / "syntax_analysis.exe"], cwd=work, capture_output=True)
                    assert run_bad.returncode == 1
                break
        ir = run([work / "intermediate_code.exe"], cwd=work, capture_output=True, timeout=5)
        assert ir.returncode == int(expected != 0), (code, ir.stderr)
        if expected:
            assert not ir.stdout and "本次未成功生成" in ir.stderr.decode("utf8"), code
    print(f"{len(cases)} cases passed")

    # VS Code runs from src, while the terminal may start in the project root.
    src = work / "src"
    src.mkdir()
    (src / "lexical_analysis.c").touch()
    (work / "input.c").write_text("int main(){return 0;}", encoding="utf8")
    run([work / "lexical_analysis.exe", "../input.c"], cwd=src, check=True, capture_output=True)
    assert (work / "build/output.txt").is_file()
    for cwd in (src, work, work / "build"):
        for stage in stages[1:]:
            run([work / (stage + ".exe")], cwd=cwd, check=True, capture_output=True)
    print("Token paths passed")

    def execute(stage, *args, status=0):
        result = run([work / (stage + ".exe"), *args], cwd=work,
                     capture_output=True, encoding="utf8", timeout=5)
        assert result.returncode == status, (stage, result.stdout, result.stderr)
        return result.stderr if status else result.stdout

    def tokenize(code, status=0):
        (work / "input.c").write_bytes(code.encode("utf8"))
        return execute(stages[0], "input.c", status=status)

    assert "第 2 行，第 3 列" in tokenize("int main(){\r\n  /* oops", 1)
    assert "第 1 行，第 7 列" in tokenize("\ufeff/*中*/ @", 1)
    tokenize("int main(){\r\n  int a = 1\r\n  return a;\r\n}")
    assert "第 3 行，第 3 列" in execute(stages[1], status=1)
    tokenize("int main(){\n\n")
    assert "第 3 行，第 1 列" in execute(stages[1], status=1)
    tokenize("int main(){\n\t/*注释*/ return missing;\n}")
    assert "第 2 行，第 16 列" in execute(stages[2], status=1)
    for item in ("for", "break", "continue", "++", "--"):
        tokenize("int main(){" + item + ";}")
        assert "不支持 " + item in execute(stages[1], status=1)
    print("Source locations and language boundaries passed")

    execute(stages[0], root / "examples/scopes.c")
    tree = execute(stages[1], "--ast")
    assert "Then: Assign a" in tree and "Else: Assign a" in tree
    assert "Parameter: Declaration int x" in tree
    assert "Binary +  [18:15]\n            Identifier b" in tree, tree
    assert "          Binary *  [18:19]" in tree
    table = execute(stages[2], "--symbols")
    rows = [line.split() for line in table.splitlines() if line[:1].isdigit()]
    assert rows[2][1:] == ["x", "parameter", "int", "1", "1", "1:15"]
    assert [r[4:] for r in rows if r[1] == "a"] == [
        ["2", "1", "8:9"], ["3", "2", "10:14"], ["4", "2", "14:13"]], rows

    tokenize("int main(){return 10-3-2;}")
    tree = execute(stages[1], "--ast")
    assert tree.index("Binary -  [1:23]") < tree.index("Binary -  [1:21]")
    print("AST precedence, associativity and scopes passed")

    records = (work / "build/output.txt").read_text(encoding="utf8").splitlines()
    old = "\n".join(line.split(" ", 1)[1] for line in records[:-1])
    (work / "old.txt").write_text(old, encoding="utf8")
    assert "Token#2" in execute(stages[2], "--symbols", "old.txt")
    (work / "short.txt").write_text("\n".join(records[:-1]), encoding="utf8")
    assert "缺少 EOF" in execute(stages[1], "short.txt", status=1)
    print("Legacy and truncated Token files passed")

    fibonacci = "".join(f"fibonacci({i:2d}) = {v}\n" for i, v in
                        enumerate([1, 1, 2, 3, 5, 8, 13, 21, 34, 55, 89]))
    programs = [
        (cases[0][1], 29, "hello"),
        (cases[1][1], 0, fibonacci),
        (cases[2][1], 20, "x"),
        ('int main(){int a=0&&printf("no");int b=1||printf("no");'
         'return a+b+(1&&5)+(0||7);}', 3, ""),
        ('int main(){int i=0,s=0;while(i<5){if(i%2)s=s+i;else s=s-1;i=i+1;}return s;}', 1, ""),
        ('int main(){return add(3,add(z(),4));} int z(){return 2;}'
         'int add(int a,int b){return a+b;}', 9, ""),
        ('double half(double x){return x/2;} int main(){int a=half(7);return -a+10;}', 7, ""),
        ('int main(){int t1=9;printf("a, b (%d)",t1);}', 0, "a, b (9)"),
        ('int main(){int a=5;{int a=10;a=a+1;}return a;}', 5, ""),
        ('int main(){return -7/2 + -7%2;}', -4, ""),
    ]
    for code, result, printed in programs:
        tokenize(code)
        run([work / "intermediate_code.exe"], cwd=src, check=True, capture_output=True)
        actual = execute_ir(work / "build/quadruples.txt")
        assert actual == (result, printed), (code, actual)
    print(f"{len(programs)} IR execution checks passed")
