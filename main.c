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
#include "../Algorithm_Framework/AlgoFw/component/Comp_Rms.h"
#include "../Algorithm_Framework/AlgoFw/component/Comp_Pll.h"
#include "Demo_Config.h"
#include "platform/timer_solutions.h"
#include "demo_cmd.h"
#include "../Algorithm_Framework/AlgoFw/package/sim_spice/sim_boost_pv.h"
extern Sim_Boost_PV_t boost_pv;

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
#include "../Algorithm_Framework/AlgoFw/package/sim_pv/sim_pv.h"
#include "../Algorithm_Framework/AlgoFw/package/cntl/pv/pv.h"
#include "tests/pv/pv_sim_run_loop.h"

extern SimPV_Params_t pv_sim[4];

float pwr_inv = 0;
float pwr_load = 0;
float pwr_pv = 24000;
float pwr_chg = 0;
float pwr_nload = 0;
float pwr_opcs = 0;
int work_mode;

EnergyCtrlInput_t* energy_ctrl_input = NULL;
EnergyCtrlOutput_t* energy_ctrl_output = NULL;

int main(int argc, char* argv[]) {

    // 启动UDP发送线程
    pthread_t udp_thread;
    pthread_t udp_recv_thread;
    pthread_t real_time_thread_obj;
    void* udp_send_thread(void* arg);
    void* udp_receive_thread(void* arg);
    void* real_time_thread(void* arg);

    algo_f32_t debug_cache[UDP_DATA_COUNT * 4] = { 0 };

    pthread_create(&udp_thread, NULL, udp_send_thread, debug_cache);
    pthread_create(&udp_recv_thread, NULL, udp_receive_thread, NULL);

    // float mpv[4] = { 200,210,220,230 };
    // float mpc[4] = { 10,10,10,10 };
    // pv_loop_run_example();


    int setup_timerfd_10k_timer();
    void stop_timerfd_10k_timer();
    int setup_real_time_thread();
    setup_real_time_thread();

    printf("High precision timer started. Press Ctrl+C to stop.\n");

    while(1) {
        // 主线程做一些轻量级的监控工作

        usleep(1000);  // 主线程休眠100毫秒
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

    return 0;
}
CMD_EXPORT("sig_setfreq", sig_setfreq, set sin sig freq);


extern float test_D;
int buck_setR(int argc, char** argv)
{
    if(argc < 2) {
        printf("Usage: buck_setR <R>\n");
        return -1;
    }

    float r = atof(argv[1]);
    // buck.Rload.f32 = r;

    return 0;
}
CMD_EXPORT("buck_setR", buck_setR, set buck r);

int buck_setD(int argc, char** argv)
{
    if(argc < 2) {
        printf("Usage: buck_setD <D>\n");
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

    gPvCfg.pwr_limit = atof(argv[1]);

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
    sim_energy_set_pwr_load(pwr_load);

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

int pwr_workMode(int argc, char** argv)
{
    if(argc < 2) {
        printf("Usage: pwr_workMode <WorkMode>\n");
        return -1;
    }

    work_mode = atof(argv[1]);

    return 0;
}
CMD_EXPORT("pwr_workMode", pwr_workMode, set pwr work mode);


__attribute__((constructor(102))) int entry1(void)
{
    printf("Entry function called1.\n");
    return 0;
}

__attribute__((constructor(101))) int entry2(void)
{
    printf("Entry function called2.\n");
    return 0;
}
