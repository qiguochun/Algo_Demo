#define _GNU_SOURCE
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <arpa/inet.h>
#include <sys/socket.h>
#include <pthread.h>
#include <math.h>
#include <signal.h>
#include <stdlib.h>
#include <time.h>
#include <sched.h>
#include <sys/mman.h>
#include <unistd.h>
#include <stdio.h>
#include <pthread.h>
#include <stdint.h>
#include <limits.h>
#include <string.h>
#include <dirent.h>
#include "../../Algorithm_Framework/AlgoFw/include/AlgoFw_Core.h"
#include "../Demo_Config.h"
#include "../../Algorithm_Framework/AlgoFw/component/signal/AlgoFw_Comp_SigSin.h"
#include "../../Algorithm_Framework/AlgoFw/include/AlgoFw_Core.h"
#include "../../Algorithm_Framework/AlgoFw/component/signal/AlgoFw_Comp_SigSin.h"
#include "../../Algorithm_Framework/AlgoFw/include/AlgoFw_Core.h"
#include "../../Algorithm_Framework/AlgoFw/component/signal/AlgoFw_Comp_SigSin.h"
#include "../../Algorithm_Framework/AlgoFw/component/AlgoFw_Comp_BiquadLpf2.h"
#include "../../Algorithm_Framework/AlgoFw/component/AlgoFw_Butterworth2Lpf.h"
#include "../../Algorithm_Framework/AlgoFw/component/AlgoFw_Comp_Rms.h"
#include "../../Algorithm_Framework/AlgoFw/component/AlgoFw_Comp_Pll.h"
#include "../../Algorithm_Framework/AlgoFw/package/sim_inv/sim_inv.h"
#include "../../Algorithm_Framework/AlgoFw/package/sim_pv/sim_pv.h"
#include "../mppt.h"
#include "../../Algorithm_Framework/AlgoFw/package/sim_energy/sim_energy.h"


ALGOFW_PLATFORM_IMPORT(timer20k);

ALGOFW_SIGN_IMPORT(grid_vol);
ALGOFW_SIGN_IMPORT(grid_cur);
ALGOFW_SIGN_IMPORT(sigsin_2);
ALGOFW_SIGN_IMPORT(grid_cur_pll);
ALGOFW_SIGN_IMPORT(grid_cur_rms);
ALGOFW_SIGN_IMPORT(sigsin_unit);

static AlgoFw_Platform_t _pfm;
ALGOFW_PLATFORM_REGISTER(&_pfm, timer20k)

sim_inv_t inverter;

#define REALTIME_FREQ 1e6

static pthread_t busywait_thread_id;
static volatile int busywait_running = 0;

float test_D = 0.5;
float inv_vol;

void thread_func()
{
    int run_count = 0;

    sim_inv_init(&inverter,
        1e-6,      // 采样周期 50μs
        640e-6,    // 电感 640μH
        34e-6,     // 电容 34μF
        2200e-6,   // 总线电容 2200μF
        4.0,       // 总线电阻 1Ω
        400.0,     // 总线电压 400V
        0.5,       // 占空比 0.5
        0.0);      // 负载电阻参数被忽略，自动设为断路
    while(1) {

        if(++run_count > REALTIME_FREQ) {
            run_count = 0;
        }

        // inverter.params.duty_cycle = test_D * ((ALgoFw_Comp_SigSin_t*)(ALGOFW_SIGN_GET_FROM_NAME(sigsin_unit)->component))->output[0].f32;
        // sim_inv_step(&inverter);
        algo_float32_t rand_f = rand() % 10 - 5; // 生成-5到+5的随机数
        rand_f /= 5.0f; // 将随机数缩放到-0.5到0.5之间

        inv_vol = inverter.output.voltage+rand_f;
        if(run_count % (50) == 0) {
            AlgoFw_Platform_Run(&_pfm);
        }
        // usleep(0);
        sched_yield();

    }

}

static int optimize_interrupts_for_realtime() {
    FILE* fp;
    char line[256];
    char irq_path[128];
    int irq_num;
    int optimized_count = 0;

    printf("开始优化中断分布...\n");

    // 读取/proc/interrupts找到需要优化的中断
    fp = fopen("/proc/interrupts", "r");
    if(!fp) {
        perror("无法打开 /proc/interrupts");
        return -1;
    }

    // 跳过头行
    fgets(line, sizeof(line), fp);

    while(fgets(line, sizeof(line), fp)) {
        // 解析中断号和名称
        if(sscanf(line, "%d:", &irq_num) == 1) {
            char* irq_name = strchr(line, ':');
            if(irq_name) {
                irq_name += 2; // 跳过 ": "

                // 检查是否是需要重定向的中断
                if(strstr(irq_name, "eth") || strstr(irq_name, "ens") ||
                    strstr(irq_name, "usb") || strstr(irq_name, "xhci") ||
                    strstr(irq_name, "ahci") || strstr(irq_name, "timer") ||
                    strstr(irq_name, "nvme") || strstr(irq_name, "sata") ||
                    strstr(irq_name, "mmc") || strstr(irq_name, "ehci") ||
                    strstr(irq_name, "ohci")) {

                    // 将中断绑定到CPU0
                    snprintf(irq_path, sizeof(irq_path), "/proc/irq/%d/smp_affinity", irq_num);
                    FILE* affinity_fp = fopen(irq_path, "w");
                    if(affinity_fp) {
                        fprintf(affinity_fp, "1"); // CPU0的掩码
                        fclose(affinity_fp);
                        printf("中断 %d (%s) 已绑定到CPU0\n", irq_num,
                            strtok(irq_name, "\n"));
                        optimized_count++;
                    }
                }
            }
        }
    }

    fclose(fp);
    printf("共优化了 %d 个中断\n", optimized_count);
    return optimized_count;
}

// 禁用指定CPU上的RCU回调和内核线程
int optimize_cpu_isolation(int cpu_id) {
    char path[256];
    FILE* fp;

    printf("优化CPU%d的内核线程分布...\n", cpu_id);

    // 尝试将RCU回调移出专用CPU
    snprintf(path, sizeof(path), "/sys/devices/system/cpu/cpu%d/rcu_nocbs", cpu_id);
    fp = fopen(path, "w");
    if(fp) {
        fprintf(fp, "1");
        fclose(fp);
        printf("CPU%d RCU回调已禁用\n", cpu_id);
    } else {
        printf("警告: 无法禁用CPU%d的RCU回调 (可能需要内核参数支持)\n", cpu_id);
    }

    return 0;
}

void* busywait_timer_thread(void* arg) {
    struct timespec start_time, current_time, target_time;
    const long long period_ns = 100000; // 100微秒 = 100,000纳秒
    long long accumulated_ns = 0;
    int cycle_count = 0;

    // 设置线程为实时调度，最高优先级
    struct sched_param param;
    param.sched_priority = sched_get_priority_max(SCHED_FIFO);
    if(pthread_setschedparam(pthread_self(), SCHED_FIFO, &param) != 0) {
        perror("pthread_setschedparam failed");
    }

    // 设置CPU亲和性到专用核心
    cpu_set_t cpuset;
    CPU_ZERO(&cpuset);
    CPU_SET(10, &cpuset);  // 使用CPU10作为专用定时器核心
    pthread_setaffinity_np(pthread_self(), sizeof(cpuset), &cpuset);

    // 进一步优化线程设置
    // 设置线程名称便于调试
    pthread_setname_np(pthread_self(), "RT_Timer_Real");

    // 预热CPU缓存，执行一些计算来填充缓存
    volatile long long warmup_sum = 0;
    for(int i = 0; i < 10000; i++) {
        warmup_sum += i * i;
    }

    // 预分配和锁定栈内存
    char stack_warmup[8192];
    memset(stack_warmup, 0, sizeof(stack_warmup));
    if(mlock(stack_warmup, sizeof(stack_warmup)) == 0) {
        printf("线程栈内存已锁定\n");
    }

    // 获取起始时间
    clock_gettime(CLOCK_MONOTONIC, &start_time);
    target_time = start_time;

    printf("BusyWait timer started on CPU10 with SCHED_FIFO (最高优先级)\n");
    printf("预热完成，开始高精度定时循环...\n");

    thread_func();

    return NULL;
}

int setup_real_time_thread() {
    printf("正在设置BusyWait高精度定时器...\n");

    // 优化系统中断分布和CPU隔离
    if(getuid() == 0) {  // 检查是否有root权限
        optimize_interrupts_for_realtime();
        optimize_cpu_isolation(10);  // 优化CPU10 (专用定时器核心)

        // 尝试停止irqbalance服务来防止中断重新分布
        printf("尝试停止irqbalance服务...\n");
        system("systemctl stop irqbalance 2>/dev/null || service irqbalance stop 2>/dev/null || true");

        // 设置CPU调度器为性能模式
        printf("设置CPU频率调节器为performance模式...\n");
        system("echo performance > /sys/devices/system/cpu/cpu10/cpufreq/scaling_governor 2>/dev/null || true");

        // 禁用CPU10上的自动NUMA平衡
        system("echo 0 > /proc/sys/kernel/numa_balancing 2>/dev/null || true");

    } else {
        printf("警告: 需要root权限来优化中断分布和系统设置\n");
        printf("建议使用: sudo ./your_program\n");
    }

    // 设置进程级别的实时调度
    struct sched_param param;
    param.sched_priority = sched_get_priority_max(SCHED_FIFO) - 1;
    if(sched_setscheduler(0, SCHED_FIFO, &param) == -1) {
        perror("sched_setscheduler failed, need root privileges");
    }

    // 锁定内存
    if(mlockall(MCL_CURRENT | MCL_FUTURE) == -1) {
        perror("mlockall failed, need root privileges");
    }

    // 启动忙等待定时器线程
    busywait_running = 1;
    if(pthread_create(&busywait_thread_id, NULL, busywait_timer_thread, NULL) != 0) {
        perror("pthread_create failed");
        busywait_running = 0;
        return -1;
    }

    printf("BusyWait-based 10kHz timer started successfully\n");
    return 0;
}





