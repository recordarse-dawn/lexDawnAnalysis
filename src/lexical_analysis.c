#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <limits.h>
#include <ctype.h>

/* Token 编号沿用原项目的定义。 */
int token;                 /* 1：成功识别一个 Token；0：结束或发生致命词法错误 */
char *src;                 /* 指向源代码缓冲区的当前位置 */
char *source_buffer;        /* 保存源代码缓冲区首地址，用于最终释放 */
int line = 1;              /* 当前源代码行号 */
int lexical_error = 0;     /* 是否发生词法错误 */

char *keywords[26] = {
    "main", "if", "unsigned", "while", "do", "static",
    "default", "int", "double", "struct", "break",
    "else", "long", "switch", "case", "typedef",
    "char", "return", "const", "float", "short",
    "continue", "for", "void", "sizeof", "enum"
};

/* 能够支持的标记类型。原有枚举顺序保持不变，新类型追加在末尾。 */
enum {
    Num = 128, Fun, Sys, Glo, Loc, Id,
    Char, Else, Enum, If, Int, Return, Sizeof, While,
    Assign, Cond, Lor, Lan, Or, Xor, And, Eq, Ne, Lt, Gt, Le, Ge,
    Shl, Shr, Add, Sub, Mul, Div, Mod, Inc, Dec, Brak,
    Var, Separator, Keyw, Other,
    Not, StrLit, CharLit, FloatLit
};

typedef struct node {
    int key;
    int type;
    char value[128];
    struct node *next;
} node;

/* 释放词法分析过程中建立的全部链表节点。 */
void free_nodes(struct node *head)
{
    struct node *current = head;
    while (current != NULL) {
        struct node *next_node = current->next;
        free(current);
        current = next_node;
    }
}

/*
 * 读取下一个 Token。
 * 返回值仍为当前节点 p；Token 信息写入 p。
 * 只有成功识别 Token 时才为 p->next 分配下一个节点。
 */
struct node *next(struct node *p)
{
    int key = 0;
    int type = Other;
    int j = 0;
    int len = 0;
    int ch = 0;
    int overflow = 0;
    char value[128] = {0};

    token = 0;

    /* 跳过空白字符、预处理行和注释。 */
    while (*src != '\0') {
        if (*src == ' ' || *src == '\t' || *src == '\r') {
            src++;
            continue;
        }

        if (*src == '\n') {
            line++;
            src++;
            continue;
        }

        /* 跳过以 # 开头的整行。 */
        if (*src == '#') {
            while (*src != '\0' && *src != '\n')
                src++;
            continue;
        }

        /* 单行注释。 */
        if (*src == '/' && *(src + 1) == '/') {
            src += 2;
            while (*src != '\0' && *src != '\n')
                src++;
            continue;
        }

        /* 多行注释。 */
        if (*src == '/' && *(src + 1) == '*') {
            int closed = 0;
            src += 2;

            while (*src != '\0') {
                if (*src == '\n')
                    line++;

                if (*src == '*' && *(src + 1) == '/') {
                    src += 2;
                    closed = 1;
                    break;
                }
                src++;
            }

            if (!closed) {
                printf("Error: 第%d行多行注释未闭合！\n", line);
                lexical_error = 1;
                break;
            }
            continue;
        }

        break;
    }

    if (lexical_error || *src == '\0')
        goto save_token;

    /* 标识符和关键字。 */
    if ((*src >= 'a' && *src <= 'z') ||
        (*src >= 'A' && *src <= 'Z') || *src == '_') {
        while ((*src >= 'a' && *src <= 'z') ||
               (*src >= 'A' && *src <= 'Z') ||
               (*src >= '0' && *src <= '9') || *src == '_') {
            if (len < 127)
                value[len++] = *src;
            else
                overflow = 1;
            src++;
        }

        value[len] = '\0';
        if (overflow) {
            printf("Error: 第%d行标识符长度超过127个字符！\n", line);
            lexical_error = 1;
            goto save_token;
        }

        type = Var;
        key = 39;
        for (j = 0; j < 26; j++) {
            if (strcmp(value, keywords[j]) == 0) {
                type = Keyw;
                key = j + 1;
                break;
            }
        }
        token = 1;
    }
    /* 整数和浮点数。 */
    else if ((*src >= '0' && *src <= '9') ||
             (*src == '.' && *(src + 1) >= '0' && *(src + 1) <= '9')) {
        int is_float = (*src == '.');

        while (*src >= '0' && *src <= '9') {
            if (len < 127)
                value[len++] = *src;
            else
                overflow = 1;
            src++;
        }

        if (*src == '.') {
            is_float = 1;
            if (len < 127)
                value[len++] = *src;
            else
                overflow = 1;
            src++;

            while (*src >= '0' && *src <= '9') {
                if (len < 127)
                    value[len++] = *src;
                else
                    overflow = 1;
                src++;
            }
        }

        if (*src == 'e' || *src == 'E') {
            int exponent_digits = 0;
            is_float = 1;
            if (len < 127)
                value[len++] = *src;
            else
                overflow = 1;
            src++;

            if (*src == '+' || *src == '-') {
                if (len < 127)
                    value[len++] = *src;
                else
                    overflow = 1;
                src++;
            }

            while (*src >= '0' && *src <= '9') {
                exponent_digits++;
                if (len < 127)
                    value[len++] = *src;
                else
                    overflow = 1;
                src++;
            }

            if (exponent_digits == 0) {
                printf("Error: 第%d行浮点数指数部分缺少数字！\n", line);
                lexical_error = 1;
                goto save_token;
            }
        }

        value[len] = '\0';
        if (overflow) {
            printf("Error: 第%d行数值常量长度超过127个字符！\n", line);
            lexical_error = 1;
            goto save_token;
        }

        if (isalpha((unsigned char)*src) || *src == '_' || *src == '.') {
            fprintf(stderr, "词法错误：第%d行数值常量格式错误或后缀不受支持\n", line);
            lexical_error = 1;
            goto save_token;
        }
        key = 40;
        type = is_float ? FloatLit : Num;
        token = 1;
    }
    /* 字符串和字符常量。 */
    else if (*src == '"' || *src == '\'') {
        char quote = *src;
        int logical_chars = 0;
        int closed = 0;

        value[len++] = *src;
        src++;

        while (*src != '\0') {
            if (*src == quote) {
                if (len < 127)
                    value[len++] = *src;
                else
                    overflow = 1;
                src++;
                closed = 1;
                break;
            }

            /* C 字符串/字符常量不能直接跨越未转义换行。 */
            if (*src == '\n') {
                break;
            }

            if (*src == '\\') {
                int escape_char;
                if (len < 127)
                    value[len++] = *src;
                else
                    overflow = 1;
                src++;

                if (*src == '\0' || *src == '\n')
                    break;

                escape_char = (unsigned char)*src;
                if (len < 127)
                    value[len++] = *src;
                else
                    overflow = 1;
                src++;

                /* 字符常量中的八进制、十六进制和通用转义序列整体算一个字符。 */
                if (quote == '\'' && escape_char == 'x') {
                    int digits = 0;
                    while (isxdigit((unsigned char)*src)) {
                        if (len < 127) value[len++] = *src; else overflow = 1;
                        src++;
                        digits++;
                    }
                    if (digits == 0) {
                        printf("Error: 第%d行十六进制转义序列缺少数字！\n", line);
                        lexical_error = 1;
                        goto save_token;
                    }
                } else if (quote == '\'' && escape_char >= '0' && escape_char <= '7') {
                    int digits = 1;
                    while (digits < 3 && *src >= '0' && *src <= '7') {
                        if (len < 127) value[len++] = *src; else overflow = 1;
                        src++;
                        digits++;
                    }
                } else if (quote == '\'' && (escape_char == 'u' || escape_char == 'U')) {
                    int required = (escape_char == 'u') ? 4 : 8;
                    int digits = 0;
                    while (digits < required && isxdigit((unsigned char)*src)) {
                        if (len < 127) value[len++] = *src; else overflow = 1;
                        src++;
                        digits++;
                    }
                    if (digits != required) {
                        printf("Error: 第%d行通用字符转义序列长度不正确！\n", line);
                        lexical_error = 1;
                        goto save_token;
                    }
                }
                logical_chars++;
                continue;
            }

            if (len < 127)
                value[len++] = *src;
            else
                overflow = 1;
            src++;
            logical_chars++;
        }

        value[len] = '\0';

        if (!closed) {
            printf("Error: 第%d行%s未闭合或包含非法换行！\n",
                   line, quote == '"' ? "字符串常量" : "字符常量");
            lexical_error = 1;
            goto save_token;
        }

        if (overflow) {
            printf("Error: 第%d行字符串或字符常量长度超过127个字符！\n", line);
            lexical_error = 1;
            goto save_token;
        }

        if (quote == '\'' && logical_chars != 1) {
            printf("Error: 第%d行字符常量必须且只能包含一个字符！\n", line);
            lexical_error = 1;
            goto save_token;
        }

        key = 66;
        type = (quote == '"') ? StrLit : CharLit;
        token = 1;
    }
    /* 运算符和分隔符。 */
    else {
        ch = (unsigned char)*src;
        src++;

        switch (ch) {
            case '/':
                key = 44; type = Div; strcpy(value, "/"); break;
            case '+':
                if (*src == '+') { src++; key = 45; type = Inc; strcpy(value, "++"); }
                else { key = 41; type = Add; strcpy(value, "+"); }
                break;
            case '-':
                if (*src == '-') { src++; key = 46; type = Dec; strcpy(value, "--"); }
                else { key = 42; type = Sub; strcpy(value, "-"); }
                break;
            case '*': key = 43; type = Mul; strcpy(value, "*"); break;
            case '=':
                if (*src == '=') { src++; key = 57; type = Eq; strcpy(value, "=="); }
                else { key = 47; type = Assign; strcpy(value, "="); }
                break;
            case '!':
                if (*src == '=') { src++; key = 48; type = Ne; strcpy(value, "!="); }
                else { key = 67; type = Not; strcpy(value, "!"); }
                break;
            case '<':
                if (*src == '=') { src++; key = 49; type = Le; strcpy(value, "<="); }
                else if (*src == '<') { src++; key = 50; type = Shl; strcpy(value, "<<"); }
                else { key = 51; type = Lt; strcpy(value, "<"); }
                break;
            case '>':
                if (*src == '=') { src++; key = 52; type = Ge; strcpy(value, ">="); }
                else if (*src == '>') { src++; key = 53; type = Shr; strcpy(value, ">>"); }
                else { key = 54; type = Gt; strcpy(value, ">"); }
                break;
            case '|':
                if (*src == '|') { src++; key = 55; type = Lor; strcpy(value, "||"); }
                else { key = 56; type = Or; strcpy(value, "|"); }
                break;
            case '&':
                if (*src == '&') { src++; key = 58; type = Lan; strcpy(value, "&&"); }
                else { key = 59; type = And; strcpy(value, "&"); }
                break;
            case '^': key = 60; type = Xor; strcpy(value, "^"); break;
            case '%': key = 61; type = Mod; strcpy(value, "%"); break;
            case '[': key = 62; type = Brak; strcpy(value, "["); break;
            case '?': key = 63; type = Cond; strcpy(value, "?"); break;
            case '~': case ';': case '{': case '}': case '(': case ')':
            case ']': case ',': case ':':
                key = 64; type = Separator;
                value[0] = (char)ch; value[1] = '\0';
                break;
            default:
                key = 65; type = Other;
                value[0] = (char)ch; value[1] = '\0';
                printf("Error: 第%d行出现非法字符 '%c'！\n", line, ch);
                lexical_error = 1;
                break;
        }
        token = lexical_error ? 0 : 1;
    }

save_token:
    p->key = key;
    p->type = type;
    memcpy(p->value, value, sizeof(p->value));
    p->value[sizeof(p->value) - 1] = '\0';

    if (token == 1) {
        p->next = (struct node *)malloc(sizeof(struct node));
        if (p->next == NULL) {
            fprintf(stderr, "Memory allocation failed!\n");
            exit(EXIT_FAILURE);
        }
        p->next->key = 0;
        p->next->type = Other;
        p->next->value[0] = '\0';
        p->next->next = NULL;
    } else {
        p->next = NULL;
    }

    return p;
}

/* 词法分析入口：依次读取并输出 Token。 */
void program(struct node *p, FILE *fd2)
{
    printf("词法分析产生的词法二元式为：\n");

    while (1) {
        next(p);
        if (token == 0)
            break;

        printf("< %d , %s >\n", p->key, p->value);
        if (fprintf(fd2, "< %d , %s >\n", p->key, p->value) < 0) {
            fprintf(stderr, "Error: 写入 output.txt 失败！\n");
            lexical_error = 1;
            break;
        }
        p = p->next;
    }

    /* 防止错误前的完整程序前缀被下一阶段误判为成功。 */
    if (lexical_error) fputs("LEXICAL_ERROR\n", fd2);
}

/* 动态读取整个源文件，不再限制为固定的 10240 字节。 */
int read_source_file(FILE *fp, char **buffer_out)
{
    size_t capacity = 4096;
    size_t length = 0;
    char *buffer = (char *)malloc(capacity);
    int ch;

    if (buffer == NULL)
        return 0;

    while ((ch = fgetc(fp)) != EOF) {
        if (length + 1 >= capacity) {
            size_t new_capacity;
            char *new_buffer;

            if (capacity > (size_t)-1 / 2) {
                free(buffer);
                return 0;
            }
            new_capacity = capacity * 2;
            new_buffer = (char *)realloc(buffer, new_capacity);
            if (new_buffer == NULL) {
                free(buffer);
                return 0;
            }
            buffer = new_buffer;
            capacity = new_capacity;
        }
        buffer[length++] = (char)ch;
    }

    if (ferror(fp)) {
        free(buffer);
        return 0;
    }

    buffer[length] = '\0';
    *buffer_out = buffer;
    return 1;
}

int main(int argc, char **argv)
{
    FILE *fd1 = NULL;
    FILE *fd2 = NULL;
    char path[1024];
    struct node *head = NULL;
    int result = EXIT_FAILURE;

    if (argc > 1) {
        if (strlen(argv[1]) >= sizeof path) return EXIT_FAILURE;
        strcpy(path, argv[1]);
    } else {
        printf("词法分析器(chan)\n请输入源语言文件路径： ");
        if (fgets(path, sizeof(path), stdin) == NULL) {
            fprintf(stderr, "Error: 未读取到文件路径。\n");
            return EXIT_FAILURE;
        }
        path[strcspn(path, "\r\n")] = '\0';
    }

    if (path[0] == '\0') {
        fprintf(stderr, "Error: 文件路径不能为空。\n");
        return EXIT_FAILURE;
    }

    fd1 = fopen(path, "rb");
    if (fd1 == NULL) {
        perror("Error: 无法打开源文件");
        goto cleanup;
    }

    if (!read_source_file(fd1, &source_buffer)) {
        fprintf(stderr, "Error: 读取源文件或分配内存失败。\n");
        goto cleanup;
    }
    fclose(fd1);
    fd1 = NULL;
    src = source_buffer;
    if (strncmp(src, "\xEF\xBB\xBF", 3) == 0) src += 3;

    fd2 = fopen("output.txt", "w");
    if (fd2 == NULL) {
        perror("Error: 无法创建 output.txt");
        goto cleanup;
    }

    head = (struct node *)malloc(sizeof(struct node));
    if (head == NULL) {
        fprintf(stderr, "Error: 无法分配 Token 链表头节点。\n");
        goto cleanup;
    }
    head->key = 0;
    head->type = Other;
    head->value[0] = '\0';
    head->next = NULL;

    line = 1;
    token = 0;
    lexical_error = 0;
    program(head, fd2);

    if (fflush(fd2) != 0 || ferror(fd2)) {
        fprintf(stderr, "Error: output.txt 写入不完整。\n");
        lexical_error = 1;
    }

    puts(lexical_error ? "词法分析未通过" : "词法分析通过，已写入 output.txt");
    result = lexical_error ? EXIT_FAILURE : EXIT_SUCCESS;

cleanup:
    if (fd1 != NULL)
        fclose(fd1);
    if (fd2 != NULL)
        fclose(fd2);
    free_nodes(head);
    free(source_buffer);
    source_buffer = NULL;
    src = NULL;
    return result;
}
