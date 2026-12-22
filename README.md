# lexDawnAnalysis

基于 C 语言的简单编译器。已实现词法、语法和基础语义分析。中间代码生成待实现。

## 在 VS Code 的 PowerShell 终端运行

源码在 `src/`，示例在 `examples/`，回归测试在 `tests/`。使用 MinGW GCC，工作目录为项目根目录。首次编译或修改源码后运行以下命令。

```powershell
New-Item -ItemType Directory -Force build | Out-Null
gcc -std=c11 -Wall -Wextra -Wpedantic src/lexical_analysis.c -o build/lexical_analysis.exe
gcc -std=c11 -Wall -Wextra -Wpedantic src/syntax_analysis.c -o build/syntax_analysis.exe
gcc -std=c11 -Wall -Wextra -Wpedantic src/semantic_analysis.c -o build/semantic_analysis.exe
```

在 build 中分步演示，生成的 output.txt 保存在该目录。每一步成功后再执行下一步。

```powershell
Set-Location build
.\lexical_analysis.exe ..\examples\basic.c
.\syntax_analysis.exe
.\semantic_analysis.exe --symbols
Set-Location ..
```

将 basic.c 换成 fibonacci.c 可演示递归 Fibonacci。词法程序也支持交互输入路径。后两步默认读当前目录的 output.txt，也可在命令末尾指定其他二元式文件。错误位置按 Token 文件行号计。程序遇到首个错误退出，返回非零状态。

## 实现范围

- lexical_analysis.c 生成每行一个的 `< key , value >`。字符和字符串共用 66 号，语义阶段通过引号区分。支持十进制数和科学计数法，跳过预处理行，不展开宏。
- parser.h 由两个入口共享。递归下降构建 AST，表达式按优先级结合。支持 int main()、普通数值函数、局部声明、赋值、块、if/else、while、return、函数调用。最多 20000 个 Token，单词最多 127 字节，语法嵌套上限 256。
- semantic_analysis.c 先登记函数，再按作用域检查声明和引用。形参与函数最外层局部变量同层，内层块可遮蔽外层变量。允许前向调用。AST 的 binding 指向声明，type 保存推导类型。--symbols 按登记顺序显示声明，形参也按变量显示。
- int、char、float、double 可相互转换。取模只接受整数。内置 printf 要求首参为字符串，暂不核对格式占位符。检查空 return 和返回值类型，不做所有路径返回或未初始化读取分析。表达式树检查上限 512 层。
- 暂不支持数组、指针、全局变量、for、自增自减和函数原型。

## 回归测试

安装 Python 3.10+ 并将 gcc 加入 PATH，在项目根目录运行 `python tests/test_frontend.py`。脚本在临时目录编译并逐阶段检查退出码。可将样例中的 `return b;` 改为 `return missing;` 在副本中演示语法通过、语义报错。

本次使用 AI 辅助检查词法边界、改造递归下降分析器、实现基础语义检查及编写测试。实验报告需根据实际分工补充成员贡献和人工验证过程。
