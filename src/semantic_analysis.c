#include "semantic.h"

int main(int argc, char *argv[])
{
    show_symbols = argc > 1 && !strcmp(argv[1], "--symbols");
    if (!load(argc > 1 + show_symbols ? argv[1 + show_symbols] : token_path(0)))
        return EXIT_FAILURE;
    Ast *program = parse_program();
    analyze(program);
    puts("语义分析通过");
    return EXIT_SUCCESS;
}
