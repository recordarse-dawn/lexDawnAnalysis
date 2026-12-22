#include "parser.h"

/* 活跃声明栈。进入块时记录栈顶，退出时一次弹出本层声明。 */
static Ast *symbols[20000];
static int top, base;
static int show_symbols;
static int scope_id, next_scope, scope_depth, symbol_id;

static void fail(Ast *a, const char *message)
{
    fprintf(stderr, "语义错误（");
    print_location(stderr, a->token);
    fprintf(stderr, "，%s）：%s\n", a->token->text, message);
    exit(EXIT_FAILURE);
}

static Ast *lookup(Ast *a)
{
    for (int i = top - 1; i >= 0; --i)
        if (!strcmp(symbols[i]->token->text, a->token->text))
            return symbols[i];
    return NULL;
}

static void declare(Ast *a, const char *kind)
{
    for (int i = base; i < top; ++i)
        if (!strcmp(symbols[i]->token->text, a->token->text))
            fail(a, "同一作用域内重复定义");
    symbols[top++] = a;
    if (show_symbols) {
        printf("%-4d %-12s %-10s %-8s %-6d %-6d ", ++symbol_id,
               a->token->text, kind, type_name(a->type), scope_id, scope_depth);
        if (a->token->column)
            printf("%u:%u\n", a->token->line, a->token->column);
        else
            printf("Token#%u\n", a->token->line);
    }
}

static int variable(Ast *a)
{
    a->binding = lookup(a);
    if (!a->binding) fail(a, "变量未声明");
    if (a->binding->kind != DECL) fail(a, "函数名不能用作变量");
    return a->binding->type;
}

static int infer(Ast *a, int level);

static int numeric(Ast *a, int level)
{
    int t = infer(a, level);
    if (t == TK_STR) fail(a, "此处要求数值，不能使用字符串");
    return t;
}

static int call(Ast *a, int level)
{
    Ast *arg = a->left;
    Ast *fn = a->binding = lookup(a);
    if (!fn && !strcmp(a->token->text, "printf")) {
        if (!arg || infer(arg, level) != TK_STR)
            fail(a, "printf 的第一个参数必须是格式字符串");
        for (arg = arg->next; arg; arg = arg->next) infer(arg, level);
        return TK_INT;
    }
    if (!fn) fail(a, "函数未定义");
    if (fn->kind != FUNCTION) fail(a, "变量不能作为函数调用");
    Ast *param = fn->left;
    while (arg && param) {
        numeric(arg, level); /* 本子集所有形参都是可相互转换的算术类型 */
        arg = arg->next;
        param = param->next;
    }
    if (arg || param) fail(a, "实参与形参数量不匹配");
    return fn->type;
}

/* 后序遍历表达式，记录类型供后续中间代码生成使用。 */
static int infer(Ast *a, int level)
{
    if (level > 512) fail(a, "表达式树超过 512 层");
    int op = a->token->key;
    switch (a->kind) {
    case LITERAL:
        if (op == TK_STR) a->type = a->token->text[0] == '"' ? TK_STR : TK_INT;
        else a->type = strpbrk(a->token->text, ".eE") ? TK_DOUBLE : TK_INT;
        break;
    case VARIABLE:
        a->type = variable(a);
        break;
    case CALL:
        a->type = call(a, level + 1);
        break;
    case UNARY: {
        int t = numeric(a->left, level + 1);
        a->type = op == TK_NOT || t == TK_CHAR ? TK_INT : t;
        break;
    }
    case BINARY: {
        int x = numeric(a->left, level + 1);
        int y = numeric(a->right, level + 1);
        int promoted = (x == TK_DOUBLE || y == TK_DOUBLE) ? TK_DOUBLE :
                       (x == TK_FLOAT || y == TK_FLOAT) ? TK_FLOAT : TK_INT;
        if (op == TK_MOD && promoted != TK_INT) fail(a, "取模要求两个整数操作数");
        a->type = (op >= TK_ADD && op <= TK_DIV) ? promoted : TK_INT;
        break;
    }
    default: fail(a, "无效的表达式节点");
    }
    return a->type;
}

static void check(Ast *a);

static void scope(Ast *params, Ast *body)
{
    int saved = base;
    /* 同层的两个兄弟块深度相同，但编号不同。 */
    int parent = scope_id;
    scope_id = ++next_scope;
    scope_depth++;
    base = top;
    for (; params; params = params->next) declare(params, "parameter");
    for (Ast *s = body->left; s; s = s->next) check(s);
    top = base;
    base = saved;
    scope_id = parent;
    scope_depth--;
}

static void check(Ast *a)
{
    switch (a->kind) {
    case BLOCK: scope(NULL, a); break;
    case DECL:
        declare(a, "variable");
        if (a->left) numeric(a->left, 1);
        break;
    case ASSIGN:
        a->type = variable(a);
        numeric(a->left, 1);
        break;
    case CALL: infer(a, 1); break;
    case BRANCH: case LOOP:
        numeric(a->left, 1);
        check(a->right);
        if (a->otherwise) check(a->otherwise);
        break;
    case RET:
        if (!a->left) fail(a, "非 void 函数必须带返回值");
        numeric(a->left, 1);
        break;
    case EMPTY: break;
    default: fail(a, "无效的语句节点");
    }
}

int main(int argc, char *argv[])
{
    show_symbols = argc > 1 && !strcmp(argv[1], "--symbols");
    if (!load(argc > 1 + show_symbols ? argv[1 + show_symbols] : token_path(0)))
        return EXIT_FAILURE;
    Ast *program = parse_program();
    if (show_symbols) puts("ID   Name         Kind       Type     Scope  Depth  Line:Col");
    /* 先收集签名，允许递归及调用后面定义的函数。 */
    for (Ast *f = program; f; f = f->next) declare(f, "function");
    for (Ast *f = program; f; f = f->next) scope(f->left, f->right);
    puts("语义分析通过");
    return EXIT_SUCCESS;
}
