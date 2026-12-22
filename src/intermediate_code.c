#include "semantic.h"

/* 四元式格式为 (运算符, 参数1, 参数2, 结果)，_ 表示空字段。 */
static FILE *out;
static int temp_count, label_count;
static int return_type;
static int generated;

static void report_failure(void)
{
    if (!generated)
        fprintf(stderr, "本次未成功生成中间代码，请勿使用已有的 quadruples.txt。\n");
}
static char variables[MAX_TOKENS + 1][144];

static void emit(const char *op, const char *x, const char *y, const char *result)
{
    fprintf(out, "(%s, %s, %s, %s)\n", op, x, y, result);
    printf("(%s, %s, %s, %s)\n", op, x, y, result);
}

/* 每个表达式最多产生一个结果和一次类型转换，控制语句最多两个标签。 */
static const char *new_name(char prefix)
{
    static char names[4 * MAX_TOKENS][16];
    static int used;
    int id = prefix == 't' ? ++temp_count : ++label_count;
    char *name = names[used++];
    snprintf(name, 16, "%%%c%d", prefix, id);
    return name;
}

static const char *declare_variable(Ast *a, const char *op)
{
    char *name = variables[a->symbol_id];
    snprintf(name, 144, "%s#%d", a->token->text, a->symbol_id);
    emit(op, type_name(a->type), "_", name);
    return name;
}

static const char *convert(const char *value, int from, int to)
{
    if (from == to) return value;
    const char *result = new_name('t');
    emit("cast", value, type_name(to), result);
    return result;
}

static const char *expression(Ast *a);

static const char *generate_call(Ast *a)
{
    Ast *param = a->binding ? a->binding->left : NULL;
    int count = 0;
    /* 从左到右压入实参。内层 call 只取走自己的实参。 */
    for (Ast *arg = a->left; arg; arg = arg->next) {
        const char *value = expression(arg);
        if (param) {
            value = convert(value, arg->type, param->type);
            param = param->next;
        } else if (arg->type == TK_FLOAT || arg->type == TK_CHAR) {
            value = convert(value, arg->type, arg->type == TK_FLOAT ? TK_DOUBLE : TK_INT);
        }
        emit("arg", value, "_", "_");
        count++;
    }
    char number[16];
    snprintf(number, sizeof number, "%d", count);
    const char *result = new_name('t');
    emit("call", a->token->text, number, result);
    return result;
}

/* && 左侧为假、|| 左侧为真时，跳过右侧的全部指令。 */
static const char *logical(Ast *a)
{
    int is_and = a->token->key == TK_AND;
    const char *left = expression(a->left);
    const char *result = new_name('t');
    const char *done = new_name('L');
    emit("=", is_and ? "0" : "1", "_", result);
    emit(is_and ? "jz" : "jnz", left, "_", done);
    const char *right = expression(a->right);
    emit("!=", right, "0", result);
    emit("label", "_", "_", done);
    return result;
}

static const char *expression(Ast *a)
{
    int op = a->token->key;
    if (a->kind == LITERAL) return a->token->text;
    if (a->kind == VARIABLE) return variables[a->binding->symbol_id];
    if (a->kind == CALL) return generate_call(a);
    if (op == TK_AND || op == TK_OR) return logical(a);

    const char *left = expression(a->left);
    if (a->kind == UNARY) {
        if (op != TK_NOT) left = convert(left, a->left->type, a->type);
        if (op == TK_ADD) return left;
        const char *result = new_name('t');
        emit(op == TK_NOT ? "!" : "neg", left, "_", result);
        return result;
    }
    const char *right = expression(a->right);
    int type = common_type(a->left->type, a->right->type);
    left = convert(left, a->left->type, type);
    right = convert(right, a->right->type, type);
    const char *result = new_name('t');
    emit(a->token->text, left, right, result);
    return result;
}

static void statement(Ast *a)
{
    switch (a->kind) {
    case BLOCK:
        for (Ast *s = a->left; s; s = s->next) statement(s);
        break;
    case DECL: case ASSIGN: {
        const char *name = a->kind == DECL ? declare_variable(a, "var")
                                           : variables[a->binding->symbol_id];
        if (a->left) {
            const char *value = expression(a->left);
            emit("=", convert(value, a->left->type, a->type), "_", name);
        }
        break;
    }
    case CALL:
        generate_call(a);
        break;
    case BRANCH: {
        const char *otherwise = new_name('L');
        emit("jz", expression(a->left), "_", otherwise);
        statement(a->right);
        if (a->otherwise) {
            const char *done = new_name('L');
            emit("jmp", "_", "_", done);
            emit("label", "_", "_", otherwise);
            statement(a->otherwise);
            emit("label", "_", "_", done);
        } else {
            emit("label", "_", "_", otherwise);
        }
        break;
    }
    case LOOP: {
        const char *start = new_name('L');
        const char *done = new_name('L');
        emit("label", "_", "_", start);
        emit("jz", expression(a->left), "_", done);
        statement(a->right);
        emit("jmp", "_", "_", start);
        emit("label", "_", "_", done);
        break;
    }
    case RET: {
        const char *value = expression(a->left);
        emit("ret", convert(value, a->left->type, return_type), "_", "_");
        break;
    }
    case EMPTY: break;
    default: fail(a, "未知语句");
    }
}

static void generate(Ast *fn)
{
    return_type = fn->type;
    emit("func", type_name(fn->type), "_", fn->token->text);
    for (Ast *p = fn->left; p; p = p->next) declare_variable(p, "param");
    Ast *last = NULL;
    for (Ast *s = fn->right->left; s; s = s->next) {
        statement(s);
        last = s;
    }
    if (!strcmp(fn->token->text, "main") && (!last || last->kind != RET))
        emit("ret", "0", "_", "_");
    emit("end", "_", "_", fn->token->text);
}

int main(int argc, char *argv[])
{
    atexit(report_failure);
    if (!load(argc > 1 ? argv[1] : token_path(0))) return EXIT_FAILURE;
    Ast *program = parse_program();
    analyze(program);

    const char *path = quadruple_path();
    out = fopen(path, "w");
    if (!out) {
        perror(path);
        return EXIT_FAILURE;
    }
    for (Ast *fn = program; fn; fn = fn->next) generate(fn);
    int failed = ferror(out);
    if (fclose(out) != 0 || failed) {
        fprintf(stderr, "中间代码写入失败：%s\n", path);
        return EXIT_FAILURE;
    }
    generated = 1;
    printf("中间代码已写入 %s\n", path);
    return EXIT_SUCCESS;
}
