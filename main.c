#define _GNU_SOURCE
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <arpa/inet.h>
#include <sys/socket.h>
#include <pthread.h>
#include <math.h>
#include <stdlib.h>
#include <signal.h>
#include <time.h>
#include "config_manager.h"
#include "../Algorithm_Framework/AlgoFw/include/AlgoFw_Core.h"
#include "../Algorithm_Framework/AlgoFw/component/signal/AlgoFw_Comp_SigSin.h"
#include "../Algorithm_Framework/AlgoFw/component/AlgoFw_Comp_Rms.h"
#include "../Algorithm_Framework/AlgoFw/component/AlgoFw_Comp_BiquadLpf2.h"
#include "../Algorithm_Framework/AlgoFw/component/AlgoFw_Comp_Pll.h"
#include "Demo_Config.h"
#include "platform/timer_solutions.h"
#include "demo_cmd.h"

// ALGOFW_PLATFORM_IMPORT(main_while);
ALGOFW_PLATFORM_IMPORT(timer20k);

ALGOFW_SIGN_IMPORT(grid_vol);
ALGOFW_SIGN_IMPORT(grid_cur);
ALGOFW_SIGN_IMPORT(grid_cur_pll);
ALGOFW_SIGN_IMPORT(grid_cur_rms);
ALGOFW_SIGN_IMPORT(sigsin_unit);

#include "../Algorithm_Framework/AlgoFw/package/sim_energy/sim_energy.h"
#include "../Algorithm_Framework/AlgoFw/package/sim_energy/energy_ctrl.h"
#include "../Algorithm_Framework/AlgoFw/package/sim_energy/simple_eng_mng.h"

float pwr_inv = 0;
float pwr_load = 0;
float pwr_pv = 0;
float pwr_chg = 0;
float pwr_nload = 0;
float pwr_opcs = 0;

EnergyCtrlInput_t* energy_ctrl_input = NULL;
EnergyCtrlOutput_t* energy_ctrl_output = NULL;

int main(int argc, char* argv[]) {
    // Check if the correct number of arguments is provided
    // Create a temporary data file in /mnt/ramdisk/ with random filename
    char temp_filename[256];
    srand(time(NULL));
    snprintf(temp_filename, sizeof(temp_filename), "/mnt/ramdisk/temp_cmd_%d_%ld.dat",
        rand() % 10000, time(NULL));
    FILE* temp_file = fopen(temp_filename, "w+b");
    if(temp_file == NULL) {
        fprintf(stderr, "Failed to create temporary file: %s\n", temp_filename);
        return -1;
    }
    printf("Created temporary data file: %s\n", temp_filename);
    fclose(temp_file);
    algo_int8_t AlgoFw_Core_Init(void);
    AlgoFw_Core_Init();

    AlgoFw_Platform_t* platform;

    platform = ALGOFW_PLATFORM_GET_FROM_NAME(timer20k);
    printf("platform Name: %s\n", platform->desc->name);
    for(const AlgoFw_SignDesc_t* i = platform->desc->sign_begin; i <= platform->desc->sign_end; i++) {
        printf("    Sign Name: %s\n", i->name);
    }

    // 启动UDP发送线程
    pthread_t udp_thread;
    pthread_t udp_recv_thread;
    pthread_t real_time_thread_obj;
    void* udp_send_thread(void* arg);
    void* udp_receive_thread(void* arg);
    void* real_time_thread(void* arg);

    algo_float32_t debug_cache[UDP_DATA_COUNT * 4] = { 0 };

    pthread_create(&udp_thread, NULL, udp_send_thread, debug_cache);
    pthread_create(&udp_recv_thread, NULL, udp_receive_thread, NULL);
    // pthread_create(&real_time_thread_obj, NULL, real_time_thread, NULL);
    // pthread_create(&udp_thread, NULL, platform_main_while_thread, NULL);

    // 可以选择 pthread_join(udp_thread, NULL); 等待线程结束，或让主线程继续做其他事

    // 选择定时器方案：
    // 方案1：原始信号定时器（抖动较大）
    // void setup_10k_timer();
    // setup_10k_timer();

    // 方案2：TimerFD + epoll（推荐，抖动较小）
    int setup_timerfd_10k_timer();
    void stop_timerfd_10k_timer();
    // setup_timerfd_10k_timer();

    // 方案3：忙等待定时器（最低抖动，但CPU占用高）
    int setup_real_time_thread();
    // void stop_busywait_10k_timer();
    // setup_real_time_thread();

    printf("High precision timer started. Press Ctrl+C to stop.\n");

    // sigset_t set;
    // sigemptyset(&set);
    // sigaddset(&set, SIGRTMIN + 2);
    // pthread_sigmask(SIG_BLOCK, &set, NULL);

    // 从配置文件加载信号参数
    float a = 230.0f;  // 默认值
    float f = 50.0f;   // 默认值
    get_config_value("config.json", "signal", "sigVol", &a);
    get_config_value("config.json", "signal", "sigFreq", &f);
    if(load_config("config.json", &a, &f) != 0) {
        printf("Warning: Using default values - a=%.2f, f=%.2f\n", a, f);
    }

    extern const struct cmdcall_desc __start_cmdcall_func;
    extern const struct cmdcall_desc __stop_cmdcall_func;

    energy_ctrl_input = GetEnergyInput();
    energy_ctrl_output = GetEnergyOutput();

    while(1) {
        // 主线程做一些轻量级的监控工作

        // 每秒打印一次状态
        // printf("Grid voltage: %.2f, Grid current: %.2f\n", debug_cache[0], debug_cache[1]);

        // printf("%d   %d\n", platform->run_period.nsec,platform->run_time.nsec);
        static time_t last_change_time = 0;
        time_t current_time = time(NULL);
        static int direction = 1; // 1 for increasing, -1 for decreasing
        static int directionf = 1; // 1 for increasing, -1 for decreasing

        // 每5秒改变一次频率

        if(directionf == 1) {
            // 增加频率
            f += 0.4f;
            if(f >= 59.0f) {
                directionf = -1;  // 开始减少
            }
        } else {
            // 减少频率
            f -= 0.4f;
            if(f <= 41.0f) {
                directionf = 1;   // 开始增加
            }
        }

        if(direction == 1) {
            // 增加频率
            a += 1.0f;
            if(a >= 300.0f) {
                direction = -1;  // 开始减少
            }
        } else {
            // 减少频率
            a -= 1.0f;
            if(a <= 50.0f) {
                direction = 1;   // 开始增加
            }
        }

        // 更新信号频率
        // ((ALgoFw_Comp_SigSin_t*)(ALGOFW_SIGN_GET_FROM_NAME(grid_cur)->component))->wn.f32 = f * 2.0f * 3.14159265f;

        // ((ALgoFw_Comp_SigSin_t*)(ALGOFW_SIGN_GET_FROM_NAME(grid_cur)->component))->amplitude.f32 =a*1.414;

        // 检查temp_filename文件是否不为空，如果不为空则读取尾行并打印
        FILE* check_file = fopen(temp_filename, "r+w");
        if(check_file != NULL) {
            fseek(check_file, 0, SEEK_END);
            long file_size = ftell(check_file);
            if(file_size > 0) {
                // 文件不为空，读取最后一行
                char buffer[1024];
                char last_line[1024] = { 0 };

                fseek(check_file, 0, SEEK_SET);
                while(fgets(buffer, sizeof(buffer), check_file)) {
                    strcpy(last_line, buffer);
                }

                if(strlen(last_line) > 0) {
                    // 移除末尾的换行符
                    last_line[strcspn(last_line, "\n")] = 0;
                    demo_command_parsing(last_line);
                }
                // 清空文件内容
                fclose(check_file);
                check_file = fopen(temp_filename, "w");
                // if(check_file != NULL) {
                //     fclose(check_file);
                // }
            }
            fclose(check_file);
        }

        energy_ctrl_input->inv_stat = EN_GRID_CONNECT_MODE;
        energy_ctrl_input->work_mode = EN_BAT_PRIORITY_MODE;
        energy_ctrl_input->ev_mode = 0;
        energy_ctrl_input->antireverseflow_enable = 0;
        energy_ctrl_input->power_max_household_get = 10000;
        energy_ctrl_input->power_max_ongrid_get = 5000;
        energy_ctrl_input->power_max_gen_get = 5000;
        energy_ctrl_input->power_max_bat_chg_get = 4000;
        energy_ctrl_input->power_max_bat_dsg_get = 8000;
        energy_ctrl_input->peak_shift_stat = 0;
        energy_ctrl_input->power_pv2bus_get = sim_energy_get_pwr_pv();
        energy_ctrl_input->power_ev2bus_get = sim_energy_get_pwr_chg();
        energy_ctrl_input->power_bat2bus_get = sim_energy_get_pwr_bat();
        energy_ctrl_input->power_act_ct2grid_get = sim_energy_get_pwr_ct();
        energy_ctrl_input->power_act_norload_get = sim_energy_get_pwr_ct();
        energy_ctrl_input->power_act_grid2pcs_get = sim_energy_get_pwr_grid();
        energy_ctrl_input->power_act_gen2pcs_get = 0;
        energy_ctrl_input->power_act_eps_get = fabsf(sim_energy_get_pwr_load());
        energy_ctrl_input->power_react_ct2grid_get = 0;
        energy_ctrl_input->power_react_norload_get = 0;
        energy_ctrl_input->power_react_grid2pcs_get = 0;
        energy_ctrl_input->power_react_gen2pcs_get = 0;
        energy_ctrl_input->power_react_eps_get = 0;
        energy_ctrl_input->power_appar_ct2grid_get = sim_energy_get_pwr_ct();
        energy_ctrl_input->power_appar_norload_get = sim_energy_get_pwr_ct();
        energy_ctrl_input->power_appar_grid2pcs_get = sim_energy_get_pwr_grid();
        energy_ctrl_input->power_appar_gen2pcs_get = 0;
        energy_ctrl_input->power_appar_eps_get = fabsf(sim_energy_get_pwr_load());
        EnergyCtrlProcess();


        // energy_update();
        energy_inv_update(pwr_inv);
        // float pv_set = simple_eng_get_pv_set();
        float inv_set = simple_eng_get_inv_set();

        sim_energy_set_pwr_pv_max(pwr_pv);
        sim_energy_set_pwr_pv(pwr_pv);
        sim_energy_set_pwr_inv(inv_set);
        sim_energy_set_pwr_load(pwr_load);
        sim_energy_set_pwr_chg(pwr_chg);
        sim_energy_set_pwr_nload(pwr_nload);
        sim_energy_set_pwr_opcs(pwr_opcs);
        sim_energy_update();
        usleep(100000);  // 主线程休眠100毫秒
    }

    return 0;
}

void AlgoFw_Clock_GetTime(AlgoFw_TimeSpec_t* timeSpec)
{
    // 默认实现为空，子系统可以重载此函数以提供具体的时间获取逻辑
    // 例如，可以使用系统时钟或其他计时器来获取当前时间
    // 这里可以添加日志或调试信息以便跟踪调用情况
    struct timespec ts;
    clock_gettime(CLOCK_REALTIME, &ts);
    timeSpec->sec = ts.tv_sec % 0xFFFFFFFF; // 32-bit seconds
    timeSpec->nsec = ts.tv_nsec;
}

int sig_setvol(int argc, char** argv)
{
    if(argc < 2) {
        printf("Usage: sig_setvol <volume>\n");
        return -1;
    }

    float volume = atof(argv[1]);
    ((ALgoFw_Comp_SigSin_t*)(ALGOFW_SIGN_GET_FROM_NAME(grid_cur)->component))->amplitude.f32 = volume * 1.414f;

    return 0;
}
CMD_EXPORT("sig_setvol", sig_setvol, set sin sig vol);
int sig_setfreq(int argc, char** argv)
{
    if(argc < 2) {
        printf("Usage: sig_setfreq <frequency>\n");
        return -1;
    }

    float frequency = atof(argv[1]);
    ((ALgoFw_Comp_SigSin_t*)(ALGOFW_SIGN_GET_FROM_NAME(grid_cur)->component))->wn.f32 = frequency * 2.0f * 3.14159265f;

    return 0;
}
CMD_EXPORT("sig_setfreq", sig_setfreq, set sin sig freq);

#include "../Algorithm_Framework/AlgoFw/package/sim_inv/sim_inv.h"
extern sim_inv_t inverter;
extern float test_D;
int buck_setR(int argc, char** argv)
{
    if(argc < 2) {
        printf("Usage: buck_setR <R>\n");
        return -1;
    }

    float r = atof(argv[1]);
    // buck.Rload.f32 = r;
    inverter.params.load_resistance = r;
    return 0;
}
CMD_EXPORT("buck_setR", buck_setR, set buck r);

int buck_setD(int argc, char** argv)
{
    if(argc < 2) {
        printf("Usage: buck_setR <R>\n");
        return -1;
    }

    float d = atof(argv[1]);
    test_D = d;

    return 0;
}
CMD_EXPORT("buck_setD", buck_setD, set buck d);

int pwr_setInv(int argc, char** argv)
{
    if(argc < 2) {
        printf("Usage: buck_setR <R>\n");
        return -1;
    }

    pwr_inv = atof(argv[1]);

    return 0;
}
CMD_EXPORT("pwr_setInv", pwr_setInv, set pwr inv);

int pwr_setPv(int argc, char** argv)
{
    if(argc < 2) {
        printf("Usage: pwr_setPv <Pv>\n");
        return -1;
    }

    pwr_pv = atof(argv[1]);

    return 0;
}
CMD_EXPORT("pwr_setPv", pwr_setPv, set pwr pv);

int pwr_setLoad(int argc, char** argv)
{
    if(argc < 2) {
        printf("Usage: pwr_setLoad <Load>\n");
        return -1;
    }

    pwr_load = atof(argv[1]);

    return 0;
}
CMD_EXPORT("pwr_setLoad", pwr_setLoad, set pwr load);

int pwr_setChg(int argc, char** argv)
{
    if(argc < 2) {
        printf("Usage: pwr_setChg <Chg>\n");
        return -1;
    }

    pwr_chg = atof(argv[1]);

    return 0;
}
CMD_EXPORT("pwr_setChg", pwr_setChg, set pwr chg);

int pwr_setNload(int argc, char** argv)
{
    if(argc < 2) {
        printf("Usage: pwr_setNload <Nload>\n");
        return -1;
    }

    pwr_nload = atof(argv[1]);

    return 0;
}
CMD_EXPORT("pwr_setNload", pwr_setNload, set pwr nload);

int pwr_setOpcs(int argc, char** argv)
{
    if(argc < 2) {
        printf("Usage: pwr_setOpcs <Opcs>\n");
        return -1;
    }

    pwr_opcs = atof(argv[1]);

    return 0;
}
CMD_EXPORT("pwr_setOpcs", pwr_setOpcs, set pwr opcs);
