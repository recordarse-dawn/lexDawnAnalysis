#ifndef PARSER_H
#define PARSER_H
/* 两个命令行程序共用递归下降分析器，均可在 VS Code 单文件编译。 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <limits.h>

/* 和词法分析器的 key 对齐。64 号分隔符还需比较具体词素。 */
enum {
    TK_MAIN=1, TK_IF=2, TK_WHILE=4, TK_INT=8, TK_DOUBLE=9, TK_ELSE=12,
    TK_CHAR=17, TK_RETURN=18, TK_FLOAT=20, TK_ID=39, TK_NUM=40,
    TK_ADD=41, TK_SUB=42, TK_MUL=43, TK_DIV=44, TK_ASSIGN=47,
    TK_NE=48, TK_LE=49, TK_LT=51, TK_GE=52, TK_GT=54, TK_OR=55,
    TK_EQ=57, TK_AND=58, TK_MOD=61, TK_SEP=64, TK_STR=66, TK_NOT=67
};
typedef struct { int key; char text[128]; unsigned line; } Token;
static Token ts[20000];
static size_t n, pos, depth;


static Token *cur(void) { return pos < n ? &ts[pos] : NULL; }
static int is(int key) { return cur() && cur()->key == key; }
static int take(int key)
{
    if (!is(key)) return 0;
    ++pos;
    return 1;
}

static int sep(char c)
{
    return is(TK_SEP) && cur()->text[0] == c && !cur()->text[1];
}


typedef enum {
    FUNCTION, BLOCK, DECL, ASSIGN, CALL, BRANCH, LOOP, RET, EMPTY,
    VARIABLE, LITERAL, UNARY, BINARY
} Kind;

typedef struct Ast {
    Kind kind;
    Token *token;
    int type;  /* 声明类型或语义分析推导的类型 */
    struct Ast *left, *right, *otherwise, *next;
    struct Ast *binding; /* 引用对应的声明 */
} Ast;

/* 每个节点使用一个不同的起始词或运算符，节点数不会超过 Token 数。 */
static Ast nodes[20000];
static size_t used;

static void error_at(const char *want)
{
    fprintf(stderr, "语法错误（Token 文件第 %u 行）：期待%s，实际为 %s\n",
            cur() ? cur()->line : (unsigned)n + 1,
            want, cur() ? cur()->text : "文件结束");
    exit(EXIT_FAILURE);
}

static Ast *node(Kind kind)
{
    Ast *a = &nodes[used++];
    a->kind = kind;
    a->token = &ts[pos++];
    return a;
}

static void expect(char c)
{
    char wanted[] = "'?'";
    wanted[1] = c;
    if (!sep(c)) error_at(wanted);
    ++pos;
}

static void enter(void)
{
    if (++depth > 256) error_at("较浅的嵌套（上限 256 层）");
}

static Ast *expr(int min_priority);
static Ast *stmt(void);

static Ast *identifier(void)
{
    Ast *a = node(VARIABLE);
    if (!sep('(')) return a;
    ++pos;
    a->kind = CALL;
    Ast **arg = &a->left;
    if (!sep(')')) {
        for (;;) {
            *arg = expr(1);
            arg = &(*arg)->next;
            if (!sep(',')) break;
            ++pos;
        }
    }
    expect(')');
    return a;
}

static Ast *factor(void)
{
    if (is(TK_NOT) || is(TK_ADD) || is(TK_SUB)) {
        Ast *a = node(UNARY);
        a->left = expr(7);
        return a;
    }
    if (is(TK_ID)) return identifier();
    if (is(TK_NUM) || is(TK_STR)) return node(LITERAL);
    if (!sep('(')) error_at("标识符、常量或括号表达式");
    ++pos;
    Ast *a = expr(1);
    expect(')');
    return a;
}

static int priority(void)
{
    if (!cur()) return 0;
    switch (cur()->key) {
    case TK_OR: return 1;
    case TK_AND: return 2;
    case TK_EQ: case TK_NE: return 3;
    case TK_LT: case TK_LE: case TK_GT: case TK_GE: return 4;
    case TK_ADD: case TK_SUB: return 5;
    case TK_MUL: case TK_DIV: case TK_MOD: return 6;
    default: return 0;
    }
}

/* 右侧只吸收更高优先级的运算，保证同级二元运算左结合。 */
static Ast *expr(int min_priority)
{
    enter();
    Ast *a = factor();
    int p;
    while ((p = priority()) >= min_priority) {
        Ast *op = node(BINARY);
        op->left = a;
        op->right = expr(p + 1);
        a = op;
    }
    --depth;
    return a;
}

static int is_type(void)
{
    return is(TK_INT) || is(TK_CHAR) || is(TK_FLOAT) || is(TK_DOUBLE);
}

static Ast *declaration(int type)
{
    if (!is(TK_ID)) error_at("变量名");
    Ast *a = node(DECL);
    a->type = type;
    return a;
}

static Ast *block(void)
{
    if (!sep('{')) error_at("'{'");
    Ast *b = node(BLOCK);
    Ast **tail = &b->left;
    while (cur() && !sep('}')) {
        if (is_type()) {
            int type = ts[pos++].key;
            for (;;) {
                *tail = declaration(type);
                if (take(TK_ASSIGN)) (*tail)->left = expr(1);
                tail = &(*tail)->next;
                if (!sep(',')) break;
                ++pos;
            }
            expect(';');
        } else {
            *tail = stmt();
            tail = &(*tail)->next;
        }
    }
    expect('}');
    return b;
}

static Ast *stmt(void)
{
    enter();
    Ast *a = NULL;
    if (sep('{')) a = block();
    else if (sep(';')) a = node(EMPTY);
    else if (is(TK_IF) || is(TK_WHILE)) {
        a = node(is(TK_IF) ? BRANCH : LOOP);
        expect('(');
        a->left = expr(1);
        expect(')');
        a->right = stmt();
        if (a->kind == BRANCH && take(TK_ELSE)) a->otherwise = stmt();
    } else if (is(TK_RETURN)) {
        a = node(RET);
        if (!sep(';')) a->left = expr(1);
        expect(';');
    } else if (is(TK_ID)) {
        a = identifier();
        if (a->kind != CALL) {
            if (!take(TK_ASSIGN)) error_at("'=' 或函数调用括号");
            a->kind = ASSIGN;
            a->left = expr(1);
        }
        expect(';');
    } else error_at("赋值、if、while、return、函数调用或复合语句");
    --depth;
    return a;
}

/* 只去掉最外层尖括号，保留 >、>= 和字符串内部的空格、逗号、尖括号。 */
static int parse_record(char *s, Token *out)
{
    if (*s++ != '<') return 0;
    char *end;
    errno = 0;
    long key = strtol(s, &end, 10);
    if (errno || end == s || key <= 0 || key > INT_MAX) return 0;
    s = end + strspn(end, " \t");
    if (*s++ != ',') return 0;
    s += strspn(s, " \t");
    end = s + strlen(s);
    while (end > s && strchr(" \t\r\n", end[-1])) --end;
    if (end == s || *--end != '>') return 0;
    while (end > s && strchr(" \t", end[-1])) --end;
    size_t len = (size_t)(end - s);
    if (!len || len >= sizeof out->text) return 0;
    memcpy(out->text, s, len);
    out->text[len] = '\0';
    out->key = (int)key;
    return 1;
}

static int load(const char *path)
{
    FILE *f = fopen(path, "r");
    if (!f) { perror(path); return 0; }
    char line[256];
    unsigned ln = 0;
    int ok = 1;
    while (fgets(line, sizeof line, f)) {
        ++ln;
        if (n == sizeof ts / sizeof ts[0]) {
            fprintf(stderr, "Token 数量超过上限 %u\n", (unsigned)n);
            ok = 0;
            break;
        }
        if ((!strchr(line, '\n') && !feof(f)) || !parse_record(line, &ts[n])) {
            fprintf(stderr, "Token 文件第 %u 行格式错误，要求 < key , value >\n", ln);
            ok = 0;
            break;
        }
        ts[n++].line = ln;
    }
    if (ferror(f)) { perror(path); ok = 0; }
    fclose(f);
    return ok;
}

/* 函数的 left 是形参链表，right 是函数体。 */
static Ast *parse_program(void)
{
    Ast *first = NULL, **tail = &first;
    int has_main = 0;
    while (cur()) {
        if (!is_type()) error_at("函数返回类型");
        int type = ts[pos++].key;
        if (!is(TK_ID) && !is(TK_MAIN)) error_at("函数名");
        int entry = !strcmp(cur()->text, "main");
        if (entry && type != TK_INT) error_at("int main()");
        has_main |= entry;
        Ast *fn = node(FUNCTION);
        fn->type = type;
        *tail = fn;
        tail = &fn->next;
        expect('(');
        Ast **param = &fn->left;
        if (!entry && !sep(')')) {
            for (;;) {
                if (!is_type()) error_at("形参类型");
                *param = declaration(ts[pos++].key);
                param = &(*param)->next;
                if (!sep(',')) break;
                ++pos;
            }
        }
        expect(')');
        fn->right = block();
    }
    if (!has_main) error_at("int main()");
    return first;
}
#endif
