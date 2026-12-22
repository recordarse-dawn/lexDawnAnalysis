#ifndef TOKEN_H
#define TOKEN_H

#include "token_path.h"

#define MAX_TOKENS 20000

/* 词法和语法共用种别码。64 号分隔符还需比较具体词素。 */
enum {
    TK_MAIN=1, TK_IF=2, TK_WHILE=4, TK_INT=8, TK_DOUBLE=9, TK_BREAK=11,
    TK_ELSE=12, TK_CHAR=17, TK_RETURN=18, TK_FLOAT=20, TK_CONTINUE=22,
    TK_FOR=23, TK_ID=39, TK_NUM=40,
    TK_ADD=41, TK_SUB=42, TK_MUL=43, TK_DIV=44, TK_INC=45, TK_DEC=46, TK_ASSIGN=47,
    TK_NE=48, TK_LE=49, TK_LT=51, TK_GE=52, TK_GT=54, TK_OR=55,
    TK_EQ=57, TK_AND=58, TK_MOD=61, TK_SEP=64, TK_STR=66, TK_NOT=67
};

typedef struct {
    int key;
    char text[128];
    unsigned line, column;  /* 列为 0 时只有旧文件的记录行号 */
} Token;

#endif
