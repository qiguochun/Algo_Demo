#include "demo_cmd.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>

/**
 * 创建并初始化命令解析结果结构体
 */
cmd_parse_result_t* create_command_result(void) {
    cmd_parse_result_t* result = malloc(sizeof(cmd_parse_result_t));
    if(!result) {
        return NULL;
    }

    result->args = malloc(MAX_CMD_ARGS * sizeof(char*));
    if(!result->args) {
        free(result);
        return NULL;
    }

    result->buffer = malloc(MAX_CMD_LENGTH);
    if(!result->buffer) {
        free(result->args);
        free(result);
        return NULL;
    }

    result->argc = 0;
    memset(result->args, 0, MAX_CMD_ARGS * sizeof(char*));
    memset(result->buffer, 0, MAX_CMD_LENGTH);

    return result;
}

/**
 * 释放命令解析结果占用的内存
 */
void free_command_result(cmd_parse_result_t* result) {
    if(!result) {
        return;
    }

    if(result->buffer) {
        free(result->buffer);
    }

    if(result->args) {
        free(result->args);
    }

    free(result);
}

/**
 * 跳过字符串开头的空白字符
 */
static char* skip_whitespace(char* str) {
    while(*str && isspace(*str)) {
        str++;
    }
    return str;
}

/**
 * 查找下一个空白字符的位置
 */
static char* find_next_whitespace(char* str) {
    while(*str && !isspace(*str)) {
        str++;
    }
    return str;
}

/**
 * 解析命令字符串，按空格分隔
 */
int parse_command(const char* input, cmd_parse_result_t* result) {
    if(!input || !result || !result->buffer || !result->args) {
        return -1;
    }

    // 检查输入长度
    size_t input_len = strlen(input);
    if(input_len >= MAX_CMD_LENGTH) {
        printf("Error: Command string too long (max %d characters)\n", MAX_CMD_LENGTH - 1);
        return -1;
    }

    // 复制输入字符串到缓冲区
    strcpy(result->buffer, input);

    char* ptr = result->buffer;
    result->argc = 0;

    while(*ptr && result->argc < MAX_CMD_ARGS) {
        // 跳过前导空白字符
        ptr = skip_whitespace(ptr);

        // 如果到达字符串末尾，退出循环
        if(!*ptr) {
            break;
        }

        // 记录当前参数的起始位置
        result->args[result->argc] = ptr;
        result->argc++;

        // 查找下一个空白字符
        ptr = find_next_whitespace(ptr);

        // 如果找到空白字符，用'\0'替换以分隔字符串
        if(*ptr) {
            *ptr = '\0';
            ptr++;
        }
    }

    // 检查是否超过最大参数个数
    if(result->argc >= MAX_CMD_ARGS) {
        printf("Warning: Command has too many arguments, only first %d will be processed\n", MAX_CMD_ARGS);
    }

    return 0;
}

/**
 * 打印解析结果（用于调试）
 */
void print_command_result(const cmd_parse_result_t* result) {
    if(!result) {
        printf("Command result is NULL\n");
        return;
    }

    printf("Command parsed successfully:\n");
    printf("  Number of arguments: %d\n", result->argc);

    for(int i = 0; i < result->argc; i++) {
        printf("  args[%d]: \"%s\"\n", i, result->args[i]);
    }
}

/**
 * 测试函数 - 演示如何使用命令解析功能
 */
void demo_command_parsing(char* cmd_str) {
    extern const struct cmdcall_desc __start_cmdcall_func;
    extern const struct cmdcall_desc __stop_cmdcall_func;

    cmd_parse_result_t* result = create_command_result();
    if(!result) {
        printf("Failed to create command result\n");
        return;
    }

    if(parse_command(cmd_str, result) == 0) {
        print_command_result(result);
        for(const struct cmdcall_desc* cmd = &__start_cmdcall_func;
            cmd < &__stop_cmdcall_func; cmd++) {
            if(result->argc > 0 && strcmp(result->args[0], cmd->name) == 0) {
                printf("Executing command: %s\n", cmd->name);
                int ret = cmd->func(result->argc, result->args);
                if(ret != 0) {
                    printf("Command execution failed with error code: %d\n", ret);
                }
                return;
            }
        }
    } else {
        printf("Failed to parse command\n");
    }

    free_command_result(result);
}
