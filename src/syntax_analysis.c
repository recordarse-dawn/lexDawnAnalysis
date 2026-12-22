#include "parser.h"

int main(int argc, char **argv)
{
    if (!load(argc > 1 ? argv[1] : "output.txt")) return EXIT_FAILURE;
    parse_program();
    puts("语法分析通过");
    return EXIT_SUCCESS;
}
