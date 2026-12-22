#ifndef TOKEN_PATH_H
#define TOKEN_PATH_H

#include <sys/stat.h>
#ifdef _WIN32
#include <direct.h>
#endif

/* VS Code 常从 src 启动，终端则可能在项目根目录或 build。 */
static const char *token_path(int writing)
{
    struct stat info;
    const char *dir, *path;
    if (stat("src/lexical_analysis.c", &info) == 0) {
        dir = "build";
        path = "build/output.txt";
    } else if (stat("lexical_analysis.c", &info) == 0 &&
               stat("../src/lexical_analysis.c", &info) == 0) {
        dir = "../build";
        path = "../build/output.txt";
    } else {
        return "output.txt"; /* build、独立运行或临时测试目录 */
    }
    if (writing && stat(dir, &info) != 0) {
#ifdef _WIN32
        _mkdir(dir);
#else
        mkdir(dir, 0755);
#endif
        /* 创建失败时，后续 fopen 会报告具体路径和原因。 */
    }
    return path;
}
#endif
