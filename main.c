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
#include "Demo_Config.h"
#include "platform/timer_solutions.h"
#include "demo_cmd.h"
#include "AlgoFw/package/cntl/inverter_3ph/inverter_3ph_def.h"

int main(int argc, char* argv[]) {

    // 启动UDP发送线程
    pthread_t udp_thread;
    pthread_t udp_recv_thread;
    pthread_t real_time_thread_obj;
    void* udp_send_thread(void* arg);
    void* udp_receive_thread(void* arg);
    void* real_time_thread(void* arg);

    float debug_cache[UDP_DATA_COUNT * 4] = { 0 };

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
    setup_real_time_thread();

    printf("High precision timer started. Press Ctrl+C to stop.\n");

    // sigset_t set;
    // sigemptyset(&set);
    // sigaddset(&set, SIGRTMIN + 2);
    // pthread_sigmask(SIG_BLOCK, &set, NULL);

    while(1) {
        // 主线程做一些轻量级的监控工作

        usleep(100);  // 主线程休眠100毫秒
    }

    return 0;
}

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

int inv3ph_setAp(int argc, char** argv)
{
    if(argc < 2) {
        printf("Usage: inv3ph_setAp <Ap>\n");
        return -1;
    }

    float ap = atof(argv[1]);
    // inv3ph_sim.params.Ap = ap;
    gInv3Ph_CalcData.pwr_pa_ref = ap;
    return 0;
}
CMD_EXPORT("inv3ph_setAp", inv3ph_setAp, set inv3ph Ap);

int inv3ph_setBp(int argc, char** argv)
{
    if(argc < 2) {
        printf("Usage: inv3ph_setBp <Bp>\n");
        return -1;
    }

    float bp = atof(argv[1]);
    // inv3ph_sim.params.Bp = bp;
    gInv3Ph_CalcData.pwr_pb_ref = bp;
    return 0;
}
CMD_EXPORT("inv3ph_setBp", inv3ph_setBp, set inv3ph Bp);

int inv3ph_setCp(int argc, char** argv)
{
    if(argc < 2) {
        printf("Usage: inv3ph_setCp <Cp>\n");
        return -1;
    }

    float cp = atof(argv[1]);
    // inv3ph_sim.params.Cp = cp;
    gInv3Ph_CalcData.pwr_pc_ref = cp;
    return 0;
}
CMD_EXPORT("inv3ph_setCp", inv3ph_setCp, set inv3ph Cp);

int inv3ph_setAq(int argc, char** argv)
{
    if(argc < 2) {
        printf("Usage: inv3ph_setAq <Aq>\n");
        return -1;
    }

    float aq = atof(argv[1]);
    // inv3ph_sim.params.Aq = aq;
    gInv3Ph_CalcData.pwr_qa_ref = aq;
    return 0;
}
CMD_EXPORT("inv3ph_setAq", inv3ph_setAq, set inv3ph Aq);

int inv3ph_setBq(int argc, char** argv)
{
    if(argc < 2) {
        printf("Usage: inv3ph_setBq <Bq>\n");
        return -1;
    }

    float bq = atof(argv[1]);
    // inv3ph_sim.params.Bq = bq;
    gInv3Ph_CalcData.pwr_qb_ref = bq;
    return 0;
}
CMD_EXPORT("inv3ph_setBq", inv3ph_setBq, set inv3ph Bq);

int inv3ph_setCq(int argc, char** argv)
{
    if(argc < 2) {
        printf("Usage: inv3ph_setCq <Cq>\n");
        return -1;
    }

    float cq = atof(argv[1]);
    // inv3ph_sim.params.Cq = cq;
    gInv3Ph_CalcData.pwr_qc_ref = cq;
    return 0;
}
CMD_EXPORT("inv3ph_setCq", inv3ph_setCq, set inv3ph Cq);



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
