#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <cjson/cJSON.h>
#include "config_manager.h"

// 使用cjson库读取配置文件
int load_config(const char* filename, float* sigVol, float* sigFreq) {
    FILE* file = fopen(filename, "r");
    if (!file) {
        printf("Error: Cannot open config file %s\n", filename);
        return -1;
    }
    
    // 读取整个文件内容
    fseek(file, 0, SEEK_END);
    long length = ftell(file);
    fseek(file, 0, SEEK_SET);
    
    char* json_string = malloc(length + 1);
    if (!json_string) {
        printf("Error: Memory allocation failed\n");
        fclose(file);
        return -1;
    }
    
    fread(json_string, 1, length, file);
    json_string[length] = '\0';
    fclose(file);
    
    // 解析JSON
    cJSON* json = cJSON_Parse(json_string);
    free(json_string);
    
    if (!json) {
        printf("Error: Failed to parse JSON file %s\n", filename);
        return -1;
    }
    
    // 获取signal对象
    cJSON* signal = cJSON_GetObjectItem(json, "signal");
    if (!signal) {
        printf("Error: 'signal' object not found in config file\n");
        cJSON_Delete(json);
        return -1;
    }
    
    // 读取sigVol
    cJSON* vol_item = cJSON_GetObjectItem(signal, "sigVol");
    if (cJSON_IsNumber(vol_item)) {
        *sigVol = (float)vol_item->valuedouble;
    } else {
        printf("Error: sigVol not found or not a number\n");
        cJSON_Delete(json);
        return -1;
    }
    
    // 读取sigFreq
    cJSON* freq_item = cJSON_GetObjectItem(signal, "sigFreq");
    if (cJSON_IsNumber(freq_item)) {
        *sigFreq = (float)freq_item->valuedouble;
    } else {
        printf("Error: sigFreq not found or not a number\n");
        cJSON_Delete(json);
        return -1;
    }
    
    cJSON_Delete(json);
    printf("Config loaded successfully: sigVol=%.2f, sigFreq=%.2f\n", *sigVol, *sigFreq);
    return 0;
}

// 使用cjson库保存配置文件
int save_config(const char* filename, float sigVol, float sigFreq) {
    cJSON* json = cJSON_CreateObject();
    cJSON* signal = cJSON_CreateObject();
    cJSON* description = cJSON_CreateObject();
    
    // 创建signal对象
    cJSON_AddNumberToObject(signal, "sigVol", sigVol);
    cJSON_AddNumberToObject(signal, "sigFreq", sigFreq);
    
    // 创建description对象
    cJSON_AddStringToObject(description, "sigVol", "Signal volume level (range: 0.0 - 10.0)");
    cJSON_AddStringToObject(description, "sigFreq", "Signal frequency in Hz (range: 1 - 100000)");
    
    // 添加到主对象
    cJSON_AddItemToObject(json, "signal", signal);
    cJSON_AddItemToObject(json, "description", description);
    
    // 转换为字符串
    char* json_string = cJSON_Print(json);
    if (!json_string) {
        printf("Error: Failed to create JSON string\n");
        cJSON_Delete(json);
        return -1;
    }
    
    // 写入文件
    FILE* file = fopen(filename, "w");
    if (!file) {
        printf("Error: Cannot create config file %s\n", filename);
        free(json_string);
        cJSON_Delete(json);
        return -1;
    }
    
    fprintf(file, "%s", json_string);
    fclose(file);
    
    free(json_string);
    cJSON_Delete(json);
    
    printf("Config saved successfully: sigVol=%.2f, sigFreq=%.2f\n", sigVol, sigFreq);
    return 0;
}

// 从JSON配置文件中读取指定配置项的数值
int get_config_value(const char* filename, const char* object_path, const char* config_name, float* value) {
    FILE* file = fopen(filename, "r");
    if (!file) {
        printf("Error: Cannot open config file %s\n", filename);
        return -1;
    }
    
    // 读取整个文件内容
    fseek(file, 0, SEEK_END);
    long length = ftell(file);
    fseek(file, 0, SEEK_SET);
    
    char* json_string = malloc(length + 1);
    if (!json_string) {
        printf("Error: Memory allocation failed\n");
        fclose(file);
        return -1;
    }
    
    fread(json_string, 1, length, file);
    json_string[length] = '\0';
    fclose(file);
    
    // 解析JSON
    cJSON* json = cJSON_Parse(json_string);
    free(json_string);
    
    if (!json) {
        printf("Error: Failed to parse JSON file %s\n", filename);
        return -1;
    }
    
    // 获取指定的对象
    cJSON* target_object = cJSON_GetObjectItem(json, object_path);
    if (!target_object) {
        printf("Error: '%s' object not found in config file\n", object_path);
        cJSON_Delete(json);
        return -1;
    }
    
    // 读取指定的配置项
    cJSON* config_item = cJSON_GetObjectItem(target_object, config_name);
    if (cJSON_IsNumber(config_item)) {
        *value = (float)config_item->valuedouble;
        printf("Config value '%s.%s' loaded: %.2f\n", object_path, config_name, *value);
        cJSON_Delete(json);
        return 0;
    } else {
        printf("Error: Config '%s.%s' not found or not a number\n", object_path, config_name);
        cJSON_Delete(json);
        return -1;
    }
}

// 向JSON配置文件中设置指定配置项的数值
int set_config_value(const char* filename, const char* object_path, const char* config_name, float value) {
    FILE* file = fopen(filename, "r");
    cJSON* json = NULL;
    cJSON* target_object = NULL;
    
    // 尝试读取现有文件
    if (file) {
        fseek(file, 0, SEEK_END);
        long length = ftell(file);
        fseek(file, 0, SEEK_SET);
        
        char* json_string = malloc(length + 1);
        if (json_string) {
            fread(json_string, 1, length, file);
            json_string[length] = '\0';
            json = cJSON_Parse(json_string);
            free(json_string);
        }
        fclose(file);
    }
    
    // 如果文件不存在或解析失败，创建新的JSON对象
    if (!json) {
        json = cJSON_CreateObject();
    }
    
    // 获取或创建目标对象
    target_object = cJSON_GetObjectItem(json, object_path);
    if (!target_object) {
        target_object = cJSON_CreateObject();
        cJSON_AddItemToObject(json, object_path, target_object);
        
        // 如果是signal对象，添加默认的description
        if (strcmp(object_path, "signal") == 0) {
            cJSON* description = cJSON_CreateObject();
            cJSON_AddStringToObject(description, "sigVol", "Signal volume level (range: 0.0 - 10.0)");
            cJSON_AddStringToObject(description, "sigFreq", "Signal frequency in Hz (range: 1 - 100000)");
            cJSON_AddItemToObject(json, "description", description);
        }
    }
    
    // 设置或更新配置值
    cJSON* existing_item = cJSON_GetObjectItem(target_object, config_name);
    if (existing_item) {
        cJSON_SetNumberValue(existing_item, value);
    } else {
        cJSON_AddNumberToObject(target_object, config_name, value);
    }
    
    // 写入文件
    char* json_string = cJSON_Print(json);
    if (!json_string) {
        printf("Error: Failed to create JSON string\n");
        cJSON_Delete(json);
        return -1;
    }
    
    file = fopen(filename, "w");
    if (!file) {
        printf("Error: Cannot create config file %s\n", filename);
        free(json_string);
        cJSON_Delete(json);
        return -1;
    }
    
    fprintf(file, "%s", json_string);
    fclose(file);
    
    free(json_string);
    cJSON_Delete(json);
    
    printf("Config value '%s.%s' set to: %.2f\n", object_path, config_name, value);
    return 0;
}
