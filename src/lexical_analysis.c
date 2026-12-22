#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include "token.h"

/* 关键字在表中的下标加 1 就是原项目的种别码。 */
static const char *keywords[26] = {
    "main", "if", "unsigned", "while", "do", "static",
    "default", "int", "double", "struct", "break",
    "else", "long", "switch", "case", "typedef",
    "char", "return", "const", "float", "short",
    "continue", "for", "void", "sizeof", "enum"
};

/* 双字符符号优先匹配，防止把 == 拆成两个 =。 */
static const struct {
    char text[3];
    int key;
} operators[] = {
    {"++", TK_INC}, {"--", TK_DEC}, {"!=", TK_NE}, {"<=", TK_LE},
    {"<<", 50}, {">=", TK_GE}, {">>", 53}, {"||", TK_OR},
    {"==", TK_EQ}, {"&&", TK_AND},
    {"+", TK_ADD}, {"-", TK_SUB}, {"*", TK_MUL}, {"/", TK_DIV},
    {"=", TK_ASSIGN}, {"<", TK_LT}, {">", TK_GT}, {"|", 56},
    {"&", 59}, {"^", 60}, {"%", TK_MOD}, {"[", 62}, {"?", 63}, {"!", TK_NOT}
};

static const char *src;
static unsigned line = 1, column = 1;
static Token word;

static int error_at(const char *message)
{
    fprintf(stderr, "词法错误（第 %u 行，第 %u 列）：%s\n",
            word.line, word.column, message);
    return 0;
}

/* 每次只在这里移动扫描指针。CRLF 算一次换行，UTF-8 续字节不加列。 */
static void advance(void)
{
    unsigned char ch = *src++;
    if (ch == '\r' || ch == '\n') {
        if (ch == '\r' && *src == '\n') src++;
        line++;
        column = 1;
    } else if ((ch & 0xc0) != 0x80) {
        column++;
    }
}

static int skip_spaces(void)
{
    for (;;) {
        while (isspace((unsigned char)*src)) advance();
        if (*src == '#' || (src[0] == '/' && src[1] == '/')) {
            while (*src && *src != '\n' && *src != '\r') advance();
        } else if (src[0] == '/' && src[1] == '*') {
            word.line = line;
            word.column = column;
            advance();
            advance();
            while (*src && !(src[0] == '*' && src[1] == '/')) advance();
            if (!*src) return error_at("多行注释未闭合");
            advance();
            advance();
        } else {
            return 1;
        }
    }
}

static int scan_number(void)
{
    while (isdigit((unsigned char)*src)) advance();
    if (*src == '.') {
        advance();
        while (isdigit((unsigned char)*src)) advance();
    }
    if (*src == 'e' || *src == 'E') {
        advance();
        if (*src == '+' || *src == '-') advance();
        if (!isdigit((unsigned char)*src)) return error_at("指数部分缺少数字");
        while (isdigit((unsigned char)*src)) advance();
    }
    if (isalpha((unsigned char)*src) || *src == '_' || *src == '.')
        return error_at("数值格式错误或后缀不受支持");
    return TK_NUM;
}

/* 反斜杠已经读过，整个转义序列算一个字符。 */
static int scan_escape(void)
{
    char ch = *src;
    if (!ch || ch == '\n' || ch == '\r') return error_at("转义序列不完整");
    advance();
    if (ch >= '0' && ch <= '7') {
        for (int i = 1; i < 3 && *src >= '0' && *src <= '7'; i++) advance();
    } else if (ch == 'x') {
        if (!isxdigit((unsigned char)*src)) return error_at("十六进制转义缺少数字");
        while (isxdigit((unsigned char)*src)) advance();
    } else if (ch == 'u' || ch == 'U') {
        int digits = ch == 'u' ? 4 : 8;
        for (int i = 0; i < digits; i++) {
            if (!isxdigit((unsigned char)*src)) return error_at("通用字符转义长度错误");
            advance();
        }
    } else if (!strchr("'\"?\\abfnrtv", ch)) {
        return error_at("未知转义字符");
    }
    return 1;
}

static int scan_literal(void)
{
    char quote = *src;
    int count = 0;
    advance();
    while (*src != quote) {
        if (!*src || *src == '\n' || *src == '\r') return error_at("引号未闭合");
        if (*src == '\\') {
            advance();
            if (!scan_escape()) return 0;
        } else {
            advance();
        }
        count++;
    }
    advance();
    if (quote == '\'' && count != 1) return error_at("字符常量必须包含一个字符");
    return TK_STR;
}

static int scan_symbol(void)
{
    for (size_t i = 0; i < sizeof operators / sizeof operators[0]; i++) {
        size_t length = strlen(operators[i].text);
        if (strncmp(src, operators[i].text, length) == 0) {
            advance();
            if (length == 2) advance();
            return operators[i].key;
        }
    }
    if (strchr("~;{}()],:", *src)) {
        advance();
        return TK_SEP;
    }
    return error_at("非法字符");
}

static int scan_word(void)
{
    const char *start = src;
    word.line = line;
    word.column = column;
    if (isalpha((unsigned char)*src) || *src == '_') {
        while (isalnum((unsigned char)*src) || *src == '_') advance();
        word.key = TK_ID;
    } else if (isdigit((unsigned char)*src) || (*src == '.' && isdigit((unsigned char)src[1]))) {
        word.key = scan_number();
    } else if (*src == '\'' || *src == '"') {
        word.key = scan_literal();
    } else {
        word.key = scan_symbol();
    }
    if (!word.key) return 0;

    size_t length = src - start;
    if (length >= sizeof word.text) return error_at("单词超过 127 字节");
    memcpy(word.text, start, length);
    word.text[length] = '\0';
    if (word.key == TK_ID) {
        for (int i = 0; i < 26; i++) {
            if (strcmp(word.text, keywords[i]) == 0) {
                word.key = i + 1;
                break;
            }
        }
    }
    return 1;
}

static int tokenize(FILE *out)
{
    int count = 0;
    while (skip_spaces()) {
        if (!*src) {
            /* 文件末尾可能有空行，用实际结束位置报告缺失的右括号等。 */
            return fprintf(out, "%u:%u EOF\n", line, column) > 0;
        }
        if (!scan_word()) break;
        if (++count > MAX_TOKENS) {
            error_at("Token 数量超过上限");
            break;
        }
        printf("%u:%u < %d , %s >\n", word.line, word.column, word.key, word.text);
        if (fprintf(out, "%u:%u < %d , %s >\n",
                    word.line, word.column, word.key, word.text) < 0) return 0;
    }
    fputs("LEXICAL_ERROR\n", out);
    return 0;
}

static char *read_source(FILE *file)
{
    if (fseek(file, 0, SEEK_END) != 0) return NULL;
    long size = ftell(file);
    if (size < 0) return NULL;
    rewind(file);
    char *buffer = malloc((size_t)size + 1);
    if (!buffer) return NULL;
    if (fread(buffer, 1, size, file) != (size_t)size || memchr(buffer, '\0', size)) {
        free(buffer);
        return NULL;
    }
    buffer[size] = '\0';
    return buffer;
}

int main(int argc, char *argv[])
{
    char input[1024];
    const char *path = argv[1];
    if (argc == 1) {
        printf("请输入源文件路径：");
        if (!fgets(input, sizeof input, stdin)) return EXIT_FAILURE;
        input[strcspn(input, "\r\n")] = '\0';
        path = input;
    }
    FILE *file = fopen(path, "rb");
    if (!file) {
        perror(path);
        return EXIT_FAILURE;
    }
    char *buffer = read_source(file);
    fclose(file);
    if (!buffer) {
        fprintf(stderr, "无法读取源文件或文件包含空字节\n");
        return EXIT_FAILURE;
    }

    const char *output = token_path(1);
    FILE *out = fopen(output, "w");
    if (!out) {
        perror(output);
        free(buffer);
        return EXIT_FAILURE;
    }
    src = buffer;
    if (strncmp(src, "\xEF\xBB\xBF", 3) == 0) src += 3;
    int ok = tokenize(out);
    if (fclose(out) != 0) ok = 0;
    free(buffer);
    if (!ok) {
        fprintf(stderr, "词法分析未通过或输出写入失败\n");
        return EXIT_FAILURE;
    }
    printf("词法分析通过，已写入 %s\n", output);
    return EXIT_SUCCESS;
}
