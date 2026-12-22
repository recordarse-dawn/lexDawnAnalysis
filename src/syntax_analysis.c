#include "parser.h"

static const char *kind_name(Kind kind)
{
    switch (kind) {
    case FUNCTION: return "Function";
    case BLOCK: return "Block";
    case DECL: return "Declaration";
    case ASSIGN: return "Assign";
    case CALL: return "Call";
    case BRANCH: return "If";
    case LOOP: return "While";
    case RET: return "Return";
    case EMPTY: return "Empty";
    case VARIABLE: return "Identifier";
    case LITERAL: return "Literal";
    case UNARY: return "Unary";
    case BINARY: return "Binary";
    }
    return "?";
}

/* 先打印父节点，再缩进打印子树。next 是同层的下一个节点。 */
static void print_tree(Ast *a, int level, const char *role)
{
    if (!a) return;
    if (level > 768) {
        fprintf(stderr, "AST 展示深度超过上限\n");
        exit(EXIT_FAILURE);
    }
    while (a) {
        printf("%*s%s%s", level * 2, "", role, kind_name(a->kind));
        if (a->kind == FUNCTION || a->kind == DECL)
            printf(" %s", type_name(a->type));
        if (a->kind != BLOCK && a->kind != BRANCH && a->kind != LOOP &&
            a->kind != RET && a->kind != EMPTY)
            printf(" %s", a->token->text);
        if (a->token->column)
            printf("  [%u:%u]", a->token->line, a->token->column);
        putchar('\n');

        if (a->kind == BRANCH || a->kind == LOOP) {
            print_tree(a->left, level + 1, "Condition: ");
            print_tree(a->right, level + 1, a->kind == LOOP ? "Body: " : "Then: ");
            print_tree(a->otherwise, level + 1, "Else: ");
        } else {
            print_tree(a->left, level + 1, a->kind == FUNCTION ? "Parameter: " : "");
            print_tree(a->right, level + 1, "");
        }
        a = a->next;
    }
}

int main(int argc, char *argv[])
{
    int show_ast = argc > 1 && strcmp(argv[1], "--ast") == 0;
    int index = show_ast ? 2 : 1;
    const char *path = argc > index ? argv[index] : token_path(0);
    if (!load(path)) return EXIT_FAILURE;
    Ast *program = parse_program();
    if (show_ast) {
        puts("Program");
        print_tree(program, 1, "");
    }
    puts("语法分析通过");
    return EXIT_SUCCESS;
}
