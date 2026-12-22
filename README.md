# lexDawnAnalysis

用 C 编写的简单编译器，将 C 语言子集经过词法分析、语法分析和基础语义检查，转换成四元式中间代码。

## 在 VS Code 的 PowerShell 终端运行

源码在 `src/`，示例在 `examples/`，回归测试在 `tests/`。使用 MinGW GCC，工作目录为项目根目录。首次编译或修改源码后运行以下命令。

```powershell
New-Item -ItemType Directory -Force build | Out-Null
gcc -std=c11 -Wall -Wextra -Wpedantic src/lexical_analysis.c -o build/lexical_analysis.exe
gcc -std=c11 -Wall -Wextra -Wpedantic src/syntax_analysis.c -o build/syntax_analysis.exe
gcc -std=c11 -Wall -Wextra -Wpedantic src/semantic_analysis.c -o build/semantic_analysis.exe
gcc -std=c11 -Wall -Wextra -Wpedantic src/intermediate_code.c -o build/intermediate_code.exe
```

在 build 中分步演示，生成的 output.txt 保存在该目录。每一步成功后再执行下一步。

```powershell
Set-Location build
.\lexical_analysis.exe ..\examples\scopes.c
.\syntax_analysis.exe --ast
.\semantic_analysis.exe --symbols
.\intermediate_code.exe
Set-Location ..
```

从项目根目录、`src` 或 `build` 启动时，四个阶段默认共用 `build/output.txt`。修改源程序后先重新运行词法分析。语法、语义和中间代码生成程序都可在命令末尾指定 Token 文件路径。每个程序遇到首个错误就退出，返回非零状态。

## 第四步生成的四元式

`src/intermediate_code.c` 读入 Token，调用 `parser.h` 构建 AST，再调用 `semantic.h` 检查类型和绑定变量。检查成功后遍历 AST，将四元式打印到终端并写入 `build/quadruples.txt`。只看最终结果时，在项目根目录运行以下命令。

```powershell
.\build\lexical_analysis.exe examples\scopes.c
if ($LASTEXITCODE -eq 0) { .\build\intermediate_code.exe }
```

检查失败时不会用新结果覆盖旧文件。演示时以本次退出码为准。不要把上次的输出当成本次编译结果。

四元式格式为 `(op, arg1, arg2, result)`，空字段记为 `_`。以 scopes.c 第 18 行 `a = b + 3 * a;` 为例，生成器先访问运算符的孩子，再为运算结果分配临时变量。

```text
(*, 3, a#4, %t7)
(+, b#5, %t7, %t8)
(=, %t8, _, a#4)
```

`a#4` 中的 4 对应符号表 ID。即使出现同名局部变量，引用也能找到正确的声明。`%t` 表示临时变量，`%L` 表示跳转标签。每次调用函数都使用独立的局部变量和临时变量空间。

| 操作 | 约定 |
|---|---|
| func / end | 函数开始和结束，函数名在结果字段，func 的第一参数是返回类型 |
| param / var | 声明形参或局部变量，第一参数为类型，结果为带编号的名字 |
| = / cast | 赋值或数值转换，cast 的第二参数为目标类型 |
| 算术、比较、neg、! | 操作数在前，结果写入临时变量，比较产生 0 或 1 |
| jz / jnz / jmp / label | 按零、非零、无条件跳转或定义标签，目标在结果字段 |
| arg / call / ret | 实参从左到右压入。call 取出最后 N 个实参并返回到临时变量。ret 的第一参数为返回值 |

if/else 在条件为假时跳过真分支。while 每轮回到条件之前重新求值。逻辑与、或的跳转放在右侧指令之前，保证短路。main 末尾可隐式返回 0，其他函数请显式返回值。

## 演示与答辩

- `examples/basic.c` 展示局部变量、判断、赋值和字符常量。
- `examples/fibonacci.c` 展示递归调用、循环和多参数调用。分析器检查程序结构和类型，目前不会执行函数或输出数列。
- `examples/scopes.c` 展示同名变量。运行上面的命令，先看第 18 行的 AST，再查符号表中三个 a 的位置。

```text
Then: Assign a  [18:9]
  Binary +  [18:15]
    Identifier b  [18:13]
    Binary *  [18:19]
      Literal 3  [18:17]
      Identifier a  [18:21]
```

缩进表示父子关系。`sum()` 调用 `term()` 读取加号右边的整项，因此乘法在加法的子树中。同层循环每次把已有子树接到新运算符左边，所以 `10-3-2` 解析成 `(10-3)-2`。

`--symbols` 按登记顺序显示声明。ID 是声明序号，Scope 是作用域编号，Depth 是嵌套深度，Line:Col 指向声明中的名字。全局编号为 0，形参和函数最外层变量共用一个作用域。

| 名称 | 类型 | Scope | Depth | 位置 |
|---|---|---:|---:|---|
| a | int | 2 | 1 | 8:9 |
| a | char | 3 | 2 | 10:14 |
| a | int | 4 | 2 | 14:13 |

内层两个块互为兄弟，退出各自的块后会恢复符号表栈顶。第 18 行使用的是第 8 行的 a。两次查找同名变量时都从栈顶往下找，重复定义只在当前层检查。

## 词法与源码定位

`src/lexical_analysis.c` 逐字符扫描，用起点和终点截取一个单词，直接写入文件。关键字整词匹配，双字符运算符优先。种别码见 `src/token.h`。字符和字符串共用 66 号，按引号区分。

`8:9 < 39 , a >` 表示源码第 8 行第 9 列的标识符 a。行列从 1 开始，UTF-8 BOM 不占列，制表符算一列，CRLF 算一次换行。最后一条 `行:列 EOF` 用于定位末尾缺失的符号。旧版二元式仍可读，但只能显示 Token 文件行号。语法错误指向发现问题的单词，例如漏写分号时通常指向下一条语句的开头。

## 语法规则

`src/parser.h` 由语法和语义和中间代码生成程序共享。三个程序分别读入 Token 并构建 AST。以下简化文法中，方括号表示可选，花括号表示零次或多次，带引号的是终结符。

```text
Program     = Function { Function }
Function    = Type Name "(" [ Type Id { "," Type Id } ] ")" Block
Type        = "int" | "char" | "float" | "double"
Block       = "{" { Declaration | Statement } "}"
Declaration = Type Var { "," Var } ";"
Var         = Id [ "=" Expr ]
Statement   = Id "=" Expr ";" | Call ";" | Block | ";"
            | "if" "(" Expr ")" Statement [ "else" Statement ]
            | "while" "(" Expr ")" Statement | "return" [ Expr ] ";"
Call        = Id "(" [ Expr { "," Expr } ] ")"
Expr        = LogicalAnd { "||" LogicalAnd }
LogicalAnd  = Equality { "&&" Equality }
Equality    = Relation { ("==" | "!=") Relation }
Relation    = Sum { ("<" | "<=" | ">" | ">=") Sum }
Sum         = Term { ("+" | "-") Term }
Term        = Factor { ("*" | "/" | "%") Factor }
Factor      = Id | Literal | Call | "(" Expr ")" | ("+" | "-" | "!") Factor
```

Name 为普通标识符或保留入口名 main，程序必须包含且只能包含一个 `int main()`。else 匹配最近的未配对 if。空 return 在语法上可读，语义检查会拒绝它。

## 支持范围与限制

- 支持十进制数、科学计数法、字符和字符串、两种注释。跳过预处理行，不展开宏。每个单词最多 127 字节，最多 20000 个 Token。语法嵌套上限 256，语义表达式树检查上限 512。
- `semantic_analysis.c` 先登记函数再检查函数体，允许递归和前向调用。检查未声明引用、重复定义、参数数量、数值运算及返回值。四种数值类型可相互转换，取模限整数。内置 printf 的首参必须是字符串，暂不核对格式符。未实现未初始化读取和所有路径返回分析。
- 词法可识别 `for`、`break`、`continue`、`++`、`--`，语法阶段会提示不支持。也不支持数组、指针、结构体、全局变量、函数原型、void、位运算及一般表达式语句。

## 回归测试

安装 Python 3.10+ 并将 gcc 加入 PATH，在项目根目录运行 `python tests/test_frontend.py`。脚本在临时目录编译，验证四个阶段的退出码、行列号、AST 结构、作用域和文件路径。`tests/check_ir.py` 是测试用的小型四元式解释器，核对递归、循环、短路、嵌套传参等示例的输出与返回值。它只覆盖测试所用操作和格式，不模拟机器字长溢出或完整 C 标准库。

AI 辅助工作包括词法与语法重构、语义分析、源码定位、展示功能、四元式生成和测试。两人各自完成的设计、修改和验证请按实际工作记录填写。
