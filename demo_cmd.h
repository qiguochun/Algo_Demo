#ifndef DEMO_CMD_H
#define DEMO_CMD_H

#include <stddef.h>

// 最大支持的命令参数个数
#define MAX_CMD_ARGS 32
// 最大命令字符串长度
#define MAX_CMD_LENGTH 512

/**
 * 命令解析结果结构体
 */
typedef struct {
    char **args;        // 解析后的参数数组
    int argc;           // 参数个数
    char *buffer;       // 内部缓冲区，用于存储分割后的字符串
} cmd_parse_result_t;

/**
 * 解析命令字符串，按空格分隔
 * @param input 输入的命令字符串
 * @param result 解析结果，调用者需要提供已分配内存的结构体
 * @return 0 成功，-1 失败
 */
int parse_command(const char *input, cmd_parse_result_t *result);

/**
 * 释放命令解析结果占用的内存
 * @param result 需要释放的解析结果
 */
void free_command_result(cmd_parse_result_t *result);

/**
 * 创建并初始化命令解析结果结构体
 * @return 初始化后的结果结构体指针，失败时返回NULL
 */
cmd_parse_result_t* create_command_result(void);

/**
 * 打印解析结果（用于调试）
 * @param result 解析结果
 */
void print_command_result(const cmd_parse_result_t *result);

/**
 * 测试函数 - 演示如何使用命令解析功能
 */
void demo_command_parsing(char* cmd_str);

typedef int (*cmdcall_func)(int argc, char **argv);
struct cmdcall_desc {
    const char *name;          // 命令名称
    const char *description;   // 命令描述
    cmdcall_func func;         // 命令处理函数
};

#define CMD_EXPORT(name,cmd,desc)\
    const char cmdcall_name_##cmd[] __attribute__((section(".cmdcall_name"))) = name;\
    const char cmdcall_desc_##cmd[] __attribute__((section(".cmdcall_desc"))) = #desc;\
    __attribute__((used, aligned(4))) const struct cmdcall_desc cmdcall_##cmd __attribute__((section(".cmdcall_func"))) = {\
        cmdcall_name_##cmd,\
        cmdcall_desc_##cmd,\
        (cmdcall_func)cmd\
    };

#endif // DEMO_CMD_H
