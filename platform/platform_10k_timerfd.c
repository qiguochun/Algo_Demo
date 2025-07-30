#define _GNU_SOURCE
#include <sys/timerfd.h>
#include <sys/epoll.h>
#include <unistd.h>
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <time.h>
#include <sched.h>
#include <sys/mman.h>
#include <errno.h>
#include <pthread.h>

#include "../../Algorithm_Framework/AlgoFw/include/AlgoFw_Core.h"
#include "../../Algorithm_Framework/AlgoFw/component/signal/AlgoFw_Comp_SigSin.h"
#include <limits.h>
#include <string.h>
#include <dirent.h>
#include <AlgoFw_Comp_SigSin.h>
#include "../../Algorithm_Framework/AlgoFw/component/AlgoFw_Comp_Rms.h"
#include "../../Algorithm_Framework/AlgoFw/component/AlgoFw_Comp_Pll.h"

ALGOFW_SIGN_IMPORT(grid_cur);
ALGOFW_SIGN_IMPORT(grid_cur_pll);
ALGOFW_SIGN_IMPORT(grid_cur_rms);

static AlgoFw_Platform_t _pfm;

// #define DEBUG_TIMER_JITTER

ALGOFW_PLATFORM_REGISTER(&_pfm, timer10k)

// 中断优化函数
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
                    strstr(irq_name, "ahci") || strstr(irq_name, "timer")) {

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
static int timer_fd = -1;
static int epoll_fd = -1;
static pthread_t timer_thread_id;
static volatile int timer_running = 0;

// static AlgoFw_Platform_t _pfm;

// #define DEBUG_TIMER_JITTER

// ALGOFW_PLATFORM_REGISTER(&_pfm, timer10k)

// 高精度定时器线程
void* high_precision_timer_thread(void* arg) {
    struct epoll_event event;
    uint64_t expirations;
    struct timespec start_time, current_time;

#ifdef DEBUG_TIMER_JITTER
    static struct timespec last_time = { 0, 0 };
    static long long min_interval = LLONG_MAX;
    static long long max_interval = 0;
    static long long total_intervals = 0;
    static int count = 0;
#endif

    // 设置线程为实时调度
    struct sched_param param;
    param.sched_priority = sched_get_priority_max(SCHED_FIFO);
    if(pthread_setschedparam(pthread_self(), SCHED_FIFO, &param) != 0) {
        perror("pthread_setschedparam failed");
    }

    // 设置CPU亲和性
    cpu_set_t cpuset;
    CPU_ZERO(&cpuset);
    CPU_SET(9, &cpuset);  // 使用CPU9，专用实时核心
    pthread_setaffinity_np(pthread_self(), sizeof(cpuset), &cpuset);

    clock_gettime(CLOCK_MONOTONIC, &start_time);
    float a = 230.0f; // 初始振幅
    float f = 50.0f; // 初始频率
    while(timer_running) {
        int nfds = epoll_wait(epoll_fd, &event, 1, -1);

        if(nfds == 1) {
            // 读取定时器过期次数
            if(read(timer_fd, &expirations, sizeof(expirations)) != sizeof(expirations)) {
                perror("read timer_fd failed");
                continue;
            }


#ifdef DEBUG_TIMER_JITTER
            clock_gettime(CLOCK_MONOTONIC, &current_time);
            if(last_time.tv_sec != 0) {
                long long diff_ns = (current_time.tv_sec - last_time.tv_sec) * 1000000000LL +
                    (current_time.tv_nsec - last_time.tv_nsec);

                if(diff_ns < min_interval) min_interval = diff_ns;
                if(diff_ns > max_interval) max_interval = diff_ns;
                total_intervals += diff_ns;
                count++;

                if(count % 10000 == 0) {
                    long long avg_interval = total_intervals / count;
                    printf("TimerFD stats - Min: %lld ns, Max: %lld ns, Avg: %lld ns, Jitter: %lld ns, Missed: %llu\n",
                        min_interval, max_interval, avg_interval, max_interval - min_interval, expirations - 1);

                    // 重置统计
                    min_interval = LLONG_MAX;
                    max_interval = 0;
                    total_intervals = 0;
                    count = 0;
                }
            }
            last_time = current_time;
#endif

            // 检查是否有遗漏的定时器事件
            // if (expirations > 1) {
            //     printf("Warning: Missed %llu timer events\n", expirations - 1);
            // }
            ((ALgoFw_Comp_Rms_t*)(ALGOFW_SIGN_GET_FROM_NAME(grid_cur_rms)->component))->sogi.wn
            =(((ALgoFw_Comp_Spll_t*)(ALGOFW_SIGN_GET_FROM_NAME(grid_cur_pll)->component)))->f_filter;
            // 执行定时任务
            AlgoFw_Platform_Run(&_pfm);

        }
    }

    return NULL;
}

int setup_timerfd_10k_timer() {
    struct itimerspec timer_spec;
    struct epoll_event event;

    printf("正在设置高精度TimerFD定时器...\n");

    // 优化系统中断分布
    if(getuid() == 0) {  // 检查是否有root权限
        optimize_interrupts_for_realtime();
    } else {
        printf("警告: 需要root权限来优化中断分布\n");
    }

    // 设置进程级别的实时调度
    struct sched_param param;
    param.sched_priority = sched_get_priority_max(SCHED_FIFO) - 1; // 稍低于定时器线程
    if(sched_setscheduler(0, SCHED_FIFO, &param) == -1) {
        perror("sched_setscheduler failed, need root privileges");
    }

    // 锁定内存
    if(mlockall(MCL_CURRENT | MCL_FUTURE) == -1) {
        perror("mlockall failed, need root privileges");
    }

    // 创建timerfd
    timer_fd = timerfd_create(CLOCK_MONOTONIC, TFD_CLOEXEC);
    if(timer_fd == -1) {
        perror("timerfd_create failed");
        return -1;
    }

    // 创建epoll
    epoll_fd = epoll_create1(EPOLL_CLOEXEC);
    if(epoll_fd == -1) {
        perror("epoll_create1 failed");
        close(timer_fd);
        return -1;
    }

    // 将timerfd添加到epoll
    event.events = EPOLLIN;
    event.data.fd = timer_fd;
    if(epoll_ctl(epoll_fd, EPOLL_CTL_ADD, timer_fd, &event) == -1) {
        perror("epoll_ctl failed");
        close(timer_fd);
        close(epoll_fd);
        return -1;
    }

    // 配置定时器：100us周期 (10kHz)
    timer_spec.it_value.tv_sec = 0;
    timer_spec.it_value.tv_nsec = 50000;  // 50微秒初始延迟
    timer_spec.it_interval.tv_sec = 0;
    timer_spec.it_interval.tv_nsec = 50000;  // 50微秒周期

    if(timerfd_settime(timer_fd, 0, &timer_spec, NULL) == -1) {
        perror("timerfd_settime failed");
        close(timer_fd);
        close(epoll_fd);
        return -1;
    }

    // 启动定时器线程
    timer_running = 1;
    if(pthread_create(&timer_thread_id, NULL, high_precision_timer_thread, NULL) != 0) {
        perror("pthread_create failed");
        timer_running = 0;
        close(timer_fd);
        close(epoll_fd);
        return -1;
    }

    printf("TimerFD-based 10kHz timer started successfully\n");
    return 0;
}

void stop_timerfd_10k_timer() {
    if(timer_running) {
        timer_running = 0;
        pthread_join(timer_thread_id, NULL);
        close(timer_fd);
        close(epoll_fd);
        printf("TimerFD-based timer stopped\n");
    }
}
