#ifndef PARSER_H
#define PARSER_H
/* 两个命令行程序共用递归下降分析器，均可在 VS Code 单文件编译。 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <limits.h>
#include "token.h"

static Token tokens[MAX_TOKENS];
static Token end_token;
static size_t token_count, pos, depth;

static Token *current(void)
{
    if (pos >= token_count) return NULL;
    return &tokens[pos];
}

static int is_token(int key)
{
    return current() && current()->key == key;
}

static int take(int key)
{
    if (!is_token(key)) return 0;
    pos++;
    return 1;
}

static int is_separator(char c)
{
    return is_token(TK_SEP) && current()->text[0] == c && !current()->text[1];
}

typedef enum {
    FUNCTION, BLOCK, DECL, ASSIGN, CALL, BRANCH, LOOP, RET, EMPTY,
    VARIABLE, LITERAL, UNARY, BINARY
} Kind;

typedef struct Ast {
    Kind kind;
    int symbol_id;  /* 声明的唯一编号，供符号表和四元式共同使用 */
    Token *token;
    int type;  /* 声明类型或语义分析推导的类型 */
    struct Ast *left, *right, *otherwise, *next;
    struct Ast *binding; /* 引用对应的声明 */
} Ast;

/* 每个节点使用一个不同的起始词或运算符，节点数不会超过 Token 数。 */
static Ast nodes[MAX_TOKENS];
static size_t used;

static const char *type_name(int type)
{
    switch (type) {
    case TK_INT: return "int";
    case TK_CHAR: return "char";
    case TK_FLOAT: return "float";
    case TK_DOUBLE: return "double";
    default: return "?";
    }
}

static void print_location(FILE *out, Token *t)
{
    if (t->column)
        fprintf(out, "第 %u 行，第 %u 列", t->line, t->column);
    else
        fprintf(out, "Token 文件第 %u 行", t->line);
}

static void error_at(const char *want)
{
    fprintf(stderr, "语法错误（");
    print_location(stderr, current() ? current() : &end_token);
    if (is_token(TK_FOR) || is_token(TK_BREAK) || is_token(TK_CONTINUE) || is_token(TK_INC) || is_token(TK_DEC))
        fprintf(stderr, "）：当前 C 子集不支持 %s\n", current()->text);
    else
        fprintf(stderr, "）：期待%s，实际为 %s\n", want, current() ? current()->text : "文件结束");
    exit(EXIT_FAILURE);
}

static Ast *node(Kind kind)
{
    Ast *a = &nodes[used++];
    a->kind = kind;
    a->token = &tokens[pos++];
    return a;
}

static void expect(char c)
{
    char wanted[] = "'?'";
    wanted[1] = c;
    if (!is_separator(c)) error_at(wanted);
    pos++;
}

static void enter(void)
{
    if (++depth > 256) error_at("较浅的嵌套（上限 256 层）");
}

/* 函数、参数和语句都按出现顺序串成单链表。 */
typedef struct {
    Ast *first;
    Ast *last;
} AstList;

static void append(AstList *list, Ast *item)
{
    if (list->last) list->last->next = item;
    else list->first = item;
    list->last = item;
}

static Ast *expr(void);
static Ast *stmt(void);

static Ast *identifier(void)
{
    Ast *a = node(VARIABLE);
    if (!is_separator('(')) return a;
    pos++;
    enter();
    a->kind = CALL;
    AstList args = {0};
    if (!is_separator(')')) {
        for (;;) {
            append(&args, expr());
            if (!is_separator(',')) break;
            pos++;
        }
    }
    expect(')');
    depth--;
    a->left = args.first;
    return a;
}

static Ast *factor(void)
{
    if (is_token(TK_NOT) || is_token(TK_ADD) || is_token(TK_SUB)) {
        Ast *a = node(UNARY);
        enter();
        a->left = factor();
        depth--;
        return a;
    }
    if (is_token(TK_ID)) return identifier();
    if (is_token(TK_NUM) || is_token(TK_STR)) return node(LITERAL);
    if (!is_separator('(')) error_at("标识符、常量或括号表达式");
    pos++;
    enter();
    Ast *a = expr();
    depth--;
    expect(')');
    return a;
}

/* 每一层先读一个更高优先级的表达式，再从左到右合并同级运算。 */
static Ast *term(void)
{
    Ast *left = factor();
    while (is_token(TK_MUL) || is_token(TK_DIV) || is_token(TK_MOD)) {
        Ast *op = node(BINARY);
        op->left = left;
        op->right = factor();
        left = op;
    }
    return left;
}

static Ast *sum(void)
{
    Ast *left = term();
    while (is_token(TK_ADD) || is_token(TK_SUB)) {
        Ast *op = node(BINARY);
        op->left = left;
        op->right = term();
        left = op;
    }
    return left;
}

static Ast *relation(void)
{
    Ast *left = sum();
    while (is_token(TK_LT) || is_token(TK_LE) || is_token(TK_GT) || is_token(TK_GE)) {
        Ast *op = node(BINARY);
        op->left = left;
        op->right = sum();
        left = op;
    }
    return left;
}

static Ast *equality(void)
{
    Ast *left = relation();
    while (is_token(TK_EQ) || is_token(TK_NE)) {
        Ast *op = node(BINARY);
        op->left = left;
        op->right = relation();
        left = op;
    }
    return left;
}

static Ast *logical_and(void)
{
    Ast *left = equality();
    while (is_token(TK_AND)) {
        Ast *op = node(BINARY);
        op->left = left;
        op->right = equality();
        left = op;
    }
    return left;
}

static Ast *expr(void)
{
    Ast *left = logical_and();
    while (is_token(TK_OR)) {
        Ast *op = node(BINARY);
        op->left = left;
        op->right = logical_and();
        left = op;
    }
    return left;
}

static int is_type(void)
{
    return is_token(TK_INT) || is_token(TK_CHAR) || is_token(TK_FLOAT) || is_token(TK_DOUBLE);
}

static Ast *declaration(int type)
{
    if (!is_token(TK_ID)) error_at("变量名");
    Ast *a = node(DECL);
    a->type = type;
    return a;
}

static Ast *block(void)
{
    if (!is_separator('{')) error_at("'{'");
    Ast *b = node(BLOCK);
    AstList statements = {0};
    while (current() && !is_separator('}')) {
        if (is_type()) {
            int type = tokens[pos++].key;
            for (;;) {
                Ast *var = declaration(type);
                if (take(TK_ASSIGN)) var->left = expr();
                append(&statements, var);
                if (!is_separator(',')) break;
                pos++;
            }
            expect(';');
        } else {
            append(&statements, stmt());
        }
    }
    expect('}');
    b->left = statements.first;
    return b;
}

static Ast *stmt(void)
{
    enter();
    Ast *a = NULL;
    if (is_separator('{')) a = block();
    else if (is_separator(';')) a = node(EMPTY);
    else if (is_token(TK_IF) || is_token(TK_WHILE)) {
        a = node(is_token(TK_IF) ? BRANCH : LOOP);
        expect('(');
        a->left = expr();
        expect(')');
        a->right = stmt();
        if (a->kind == BRANCH && take(TK_ELSE)) a->otherwise = stmt();
    } else if (is_token(TK_RETURN)) {
        a = node(RET);
        if (!is_separator(';')) a->left = expr();
        expect(';');
    } else if (is_token(TK_ID)) {
        a = identifier();
        if (a->kind != CALL) {
            if (!take(TK_ASSIGN)) error_at("'=' 或函数调用括号");
            a->kind = ASSIGN;
            a->left = expr();
        }
        expect(';');
    } else error_at("赋值、if、while、return、函数调用或复合语句");
    depth--;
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
    int located = 0;
    int ended = 0;
    while (fgets(line, sizeof line, f)) {
        ++ln;
        line[strcspn(line, "\r\n")] = '\0';
        if (strcmp(line, "LEXICAL_ERROR") == 0) {
            fprintf(stderr, "词法分析未通过，请修正源文件后重新生成 Token\n");
            ok = 0;
            break;
        }
        char *record = line;
        unsigned row = ln, col = 0;
        if (ln == 1) located = line[0] != '<';
        if (located) {
            char *space = strchr(line, ' ');
            char extra;
            if (space) *space = '\0';
            if (ended || !space || strspn(line, "0123456789:") != strlen(line) ||
                sscanf(line, "%u:%u%c", &row, &col, &extra) != 2 || !row || !col) {
                fprintf(stderr, "Token 文件第 %u 行位置格式错误\n", ln);
                ok = 0;
                break;
            }
            record = space + 1;
            if (strcmp(record, "EOF") == 0) {
                end_token.line = row;
                end_token.column = col;
                ended = 1;
                continue;
            }
        }
        if (token_count == MAX_TOKENS) {
            fprintf(stderr, "Token 数量超过上限 %u\n", (unsigned)token_count);
            ok = 0;
            break;
        }
        if (!parse_record(record, &tokens[token_count])) {
            fprintf(stderr, "Token 文件第 %u 行格式错误，要求 < key , value >\n", ln);
            ok = 0;
            break;
        }
        tokens[token_count].line = row;
        tokens[token_count].column = col;
        token_count++;
    }
    if (!located) end_token.line = ln + 1;
    if (ok && located && !ended) {
        fprintf(stderr, "Token 文件缺少 EOF，请重新运行词法分析\n");
        ok = 0;
    }
    if (ferror(f)) { perror(path); ok = 0; }
    fclose(f);
    return ok;
}

/* 函数的 left 是形参链表，right 是函数体。 */
static Ast *parse_program(void)
{
    AstList functions = {0};
    int has_main = 0;
    while (current()) {
        if (!is_type()) error_at("函数返回类型");
        int type = tokens[pos++].key;
        if (!is_token(TK_ID) && !is_token(TK_MAIN)) error_at("函数名");
        int entry = !strcmp(current()->text, "main");
        if (entry && type != TK_INT) error_at("int main()");
        if (entry) has_main = 1;
        Ast *fn = node(FUNCTION);
        fn->type = type;
        append(&functions, fn);
        expect('(');
        AstList params = {0};
        if (!entry && !is_separator(')')) {
            for (;;) {
                if (!is_type()) error_at("形参类型");
                int param_type = tokens[pos++].key;
                append(&params, declaration(param_type));
                if (!is_separator(',')) break;
                pos++;
            }
        }
        expect(')');
        fn->left = params.first;
        fn->right = block();
    }
    if (!has_main) error_at("int main()");
    return functions.first;
}
#endif
