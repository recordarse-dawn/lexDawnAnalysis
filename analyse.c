#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define SIZE 10240 //默认大小

int token;            // 当前标记
char *src;         // 指向源代码字符串指针
int line = 1;        // 源码行号

char *keywords[26] = {
    "main", "if", "unsigned", "while", "do", "static",
    "default", "int", "double", "struct", "break",
    "else", "long", "switch", "case", "typedef",
    "char", "return", "const", "float", "short",
    "continue", "for", "void", "sizeof", "enum"
};

//能够支持的标记符
enum{
    Num = 128, Fun, Sys, Glo, Loc, Id,
    Char, Else, Enum, If, Int, Return, Sizeof, While,
    Assign, Cond, Lor, Lan, Or, Xor, And, Eq, Ne, Lt, Gt, Le, Ge, Shl, Shr, Add, Sub, Mul, Div, Mod, Inc, Dec, Brak,
    Var, Separator, Keyw, Other,

    Not, //逻辑非运算符
    StrLit, //字符串常量
    CharLit, //字符常量

};

typedef struct node{
    int key;
    int type;
    char value[128];
    struct node *next;
}node;

//用于词法分析，获取下一个标记，它将自动忽略空白字符。

struct node* next(struct node *p)
{
    int key = 0;
    int type = Other;
    int i = 0;
    int j = 0;
    int len = 0;
    int ch = 0;  //暂存当前读取的字符
    char value[128] = {0};

    //跳过空白字符、预处理行和注释
    while (*src != '\0')
    {
        //空格、Tab、回车、换行
        if (*src == ' ' || *src == '\t' || *src == '\r')
        {
            src++;
            continue;
        }

        if (*src == '\n')
        {
            line++;
            src++;
            continue;
        }

        //跳过以 # 开头的整行
        if (*src == '#')
        {
            while (*src != '\0' && *src != '\n')
                src++;
            continue;
        }

        //单行注释
        if (*src == '/' && *(src + 1) == '/')
        {
            src += 2;

            while (*src != '\0' && *src != '\n')
                src++;

            continue;
        }

        // 多行注释
        if (*src == '/' && *(src + 1) == '*')
        {
            int closed = 0;
            src += 2;

            while (*src != '\0')
            {
                if (*src == '\n')
                    line++;

                if (*src == '*' && *(src + 1) == '/')
                {
                    src += 2;
                    closed = 1;
                    break;
                }

                src++;
            }

            if (!closed)
            {
                printf("Error: 第%d行多行注释未闭合！\n", line);
                token = 0;
                key = 0;
                type = Other;
                value[0] = '\0';
                break;
            }

            continue;
        }

        break;
    }

    //文件结束
    if (*src == '\0')
    {
        token = 0;
        key = 0;
        type = Other;
        value[0] = '\0';
    }

    //标识符和关键字
    else if ((*src >= 'a' && *src <= 'z') ||
             (*src >= 'A' && *src <= 'Z') ||
             *src == '_')
    {
        while ((*src >= 'a' && *src <= 'z') ||
               (*src >= 'A' && *src <= 'Z') ||
               (*src >= '0' && *src <= '9') ||
               *src == '_')
        {
            if (len < 127)
                value[len++] = *src;

            src++;
        }

        value[len] = '\0';

        type = Var;
        key = 39;

        //查询关键字表
        for (j = 0; j < 26; j++)
        {
            if (strcmp(value, keywords[j]) == 0)
            {
                type = Keyw;
                key = j + 1;
                break;
            }
        }

        token = 1;
    }

    //整数
    else if (*src >= '0' && *src <= '9')
    {
        while (*src >= '0' && *src <= '9')
        {
            if (len < 127)
                value[len++] = *src;

            src++;
        }

        value[len] = '\0';
        key = 40;
        type = Num;
        token = 1;
    }

    //字符串和字符常量 
    else if (*src == '"' || *src == '\'')
    {
        char quote = *src;

        if (len < 127)
        value[len++] = *src;
        src++;

        while (*src != '\0' && *src != quote)
        {
            if (*src == '\n')
                line++;

            if (*src == '\\' && *(src + 1) != '\0')
            {
                if (len < 126)
                    value[len++] = *src;

                src++;

                if (len < 127)
                    value[len++] = *src;

                src++;
                continue;
            }

            if (len < 127)
                value[len++] = *src;

            src++;
        }

        if (*src == quote)
        {
            if (len < 127)
                value[len++] = *src;

            src++;

            value[len] = '\0';
            key = 66;

            if (quote == '"')
                type = StrLit;
            else
                type = CharLit;

            token = 1;
        }
        else
        {
            printf("Error: 第%d行字符串或字符常量未闭合!\n", line);

            value[0] = '\0';
            key = 0;
            type = Other;
            token = 0;
        }
    }

    //运算符和分隔符
    else
    {
        ch = *src;
        src++;

        switch (ch)
        {
            case '/':
                key = 44;
                type = Div;
                value[0] = '/';
                break;

            case '+':
                if (*src == '+')
                {
                    src++;
                    key = 45;
                    type = Inc;
                    strcpy(value, "++");
                }
                else
                {
                    key = 41;
                    type = Add;
                    strcpy(value, "+");
                }
                break;

            case '-':
                if (*src == '-')
                {
                    src++;
                    key = 46;
                    type = Dec;
                    strcpy(value, "--");
                }
                else
                {
                    key = 42;
                    type = Sub;
                    strcpy(value, "-");
                }
                break;

            case '*':
                key = 43;
                type = Mul;
                strcpy(value, "*");
                break;

            case '=':
                if (*src == '=')
                {
                    src++;
                    key = 57;
                    type = Eq;
                    strcpy(value, "==");
                }
                else
                {
                    key = 47;
                    type = Assign;
                    strcpy(value, "=");
                }
                break;

            case '!':
                if (*src == '=')
                {
                    src++;
                    key = 48;
                    type = Ne;
                    strcpy(value, "!=");
                }
                else
                {
                    key = 67;
                    type = Not;
                    strcpy(value, "!");
                }
                break;

            case '<':
                if (*src == '=')
                {
                    src++;
                    key = 49;
                    type = Le;
                    strcpy(value, "<=");
                }
                else if (*src == '<')
                {
                    src++;
                    key = 50;
                    type = Shl;
                    strcpy(value, "<<");
                }
                else
                {
                    key = 51;
                    type = Lt;
                    strcpy(value, "<");
                }
                break;

            case '>':
                if (*src == '=')
                {
                    src++;
                    key = 52;
                    type = Ge;
                    strcpy(value, ">=");
                }
                else if (*src == '>')
                {
                    src++;
                    key = 53;
                    type = Shr;
                    strcpy(value, ">>");
                }
                else
                {
                    key = 54;
                    type = Gt;
                    strcpy(value, ">");
                }
                break;

            case '|':
                if (*src == '|')
                {
                    src++;
                    key = 55;
                    type = Lor;
                    strcpy(value, "||");
                }
                else
                {
                    key = 56;
                    type = Or;
                    strcpy(value, "|");
                }
                break;

            case '&':
                if (*src == '&')
                {
                    src++;
                    key = 58;
                    type = Lan;
                    strcpy(value, "&&");
                }
                else
                {
                    key = 59;
                    type = And;
                    strcpy(value, "&");
                }
                break;

            case '^':
                key = 60;
                type = Xor;
                strcpy(value, "^");
                break;

            case '%':
                key = 61;
                type = Mod;
                strcpy(value, "%");
                break;

            case '[':
                key = 62;
                type = Brak;
                strcpy(value, "[");
                break;

            case '?':
                key = 63;
                type = Cond;
                strcpy(value, "?");
                break;

            case '~':
            case ';':
            case '{':
            case '}':
            case '(':
            case ')':
            case ']':
            case ',':
            case ':':
                key = 64;
                type = Separator;
                value[0] = (char)ch;
                value[1] = '\0';
                break;

            default:
                key = 65;
                type = Other;
                value[0] = (char)ch;
                value[1] = '\0';

                printf("Error: 第%d行出现非法字符 '%c'！\n",
                       line, ch);
                break;
        }
        token = 1; // 当前成功识别了一个Token
    }

    // 7. 保存 Token
    p->key = key;
    p->type = type;
    strcpy(p->value, value);

    // 8. 创建下一个链表节点
    p->next = (struct node *)malloc(sizeof(struct node));

    if (p->next == NULL)
    {
        printf("Memory allocation failed!\n");
        exit(1);
    }

    p->next->next = NULL;

    return p;
}


//语法分析的入口，分析整个 C 语言程序。
void program(struct node *p, FILE *fd2)
{
    printf("词法分析产生的词法二元式为: \n");

    while (1)
    {
        next(p);

        //key为0表示词法分析结束
        if (p->key == 0)
            break;
        
        printf("< %d , %s >\n", p->key, p->value);
        fprintf(fd2,"< %d , %s >\n", p->key, p->value);
        p = p->next;
    }
    printf("\n\n数据已写入output.txt\n\n");
}

//主函数
int main(void)
{
    int i;
    FILE *fd1,*fd2;
    char path[50];
    struct node *head;

    head = (node *)malloc(sizeof(node));
    head->next = NULL;

    printf("词法分析器(chan)\n"
           "请输入源语言文件绝对路径： ");
    scanf("%49s", path);

    if ((fd1 = fopen(path, "r")) == NULL)
    {
        printf("could not open(%s)\n", path);
        return -1;
    }

    if ((fd2 = fopen("output.txt", "w")) == NULL)
    {
        printf("could not open(output.txt)\n");
        return -1;
    }

    if (!(src = (char *)malloc(SIZE + 1)))
    {
        printf("could not malloc(%d) for source area\n", SIZE + 1);
        return -1;
    }

    // 读取源文件
    if ((i = fread(src,1,SIZE,fd1)) <= 0)
    {
        printf("read() returned %d\n", i);
        return -1;
    }

    src[i] = '\0';
    fclose(fd1);
    program(head,fd2);
    fclose(fd2);
    return 0;
}
