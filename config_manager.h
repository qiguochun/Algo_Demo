#ifndef CONFIG_MANAGER_H
#define CONFIG_MANAGER_H

/**
 * @brief 从JSON配置文件加载信号参数
 * @param filename 配置文件路径
 * @param sigVol 信号音量指针
 * @param sigFreq 信号频率指针
 * @return 成功返回0，失败返回-1
 */
int load_config(const char* filename, float* sigVol, float* sigFreq);

/**
 * @brief 保存信号参数到JSON配置文件
 * @param filename 配置文件路径
 * @param sigVol 信号音量
 * @param sigFreq 信号频率
 * @return 成功返回0，失败返回-1
 */
int save_config(const char* filename, float sigVol, float sigFreq);

/**
 * @brief 从JSON配置文件中读取指定配置项的数值
 * @param filename 配置文件路径
 * @param object_path JSON对象路径（如"signal"、"system"等）
 * @param config_name 配置项名称（如"sigVol"、"sigFreq"）
 * @param value 返回的配置值指针
 * @return 成功返回0，失败返回-1
 */
int get_config_value(const char* filename, const char* object_path, const char* config_name, float* value);

/**
 * @brief 向JSON配置文件中设置指定配置项的数值
 * @param filename 配置文件路径
 * @param object_path JSON对象路径（如"signal"、"system"等）
 * @param config_name 配置项名称（如"sigVol"、"sigFreq"）
 * @param value 要设置的配置值
 * @return 成功返回0，失败返回-1
 */
int set_config_value(const char* filename, const char* object_path, const char* config_name, float value);

#endif // CONFIG_MANAGER_H
