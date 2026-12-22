"""Run all stages in an isolated directory, preserving the user's output.txt."""
from pathlib import Path
from subprocess import run
from tempfile import TemporaryDirectory

root = Path(__file__).resolve().parents[1]
stages = ["lexical_analysis", "syntax_analysis", "semantic_analysis"]
cases = [
    (0, (root / "examples" / name).read_text(encoding="utf8")) for name in ("basic.c", "fibonacci.c")
] + [
    (0, '\ufeffint main(){int a=1,b=a+2; {char a=\'x\';} return b;}'),
    (0, 'int main(){if(1)if(0);else printf("a, > b");return f(2,3);} double f(int x,float y){return x+y;}'),
    (0, 'int main(){double d=.3e-2; while(d>=0 && !(d==1 || d<2)) d=d/2;return 0;}'),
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
    for stage in stages:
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
    print(f"{len(cases)} cases passed")
