#define _GNU_SOURCE
#include <signal.h>
#include <time.h>
#include <bits/sigaction.h>
#include <sched.h>
#include <errno.h>

#include "../../Algorithm_Framework/AlgoFw/include/AlgoFw_Core.h"
#include <sys/timerfd.h>
#include <sys/epoll.h>
#include <sys/mman.h>
#include <pthread.h>
#include <time.h>
#include <unistd.h>
#include <stdio.h>
#include <limits.h>

static timer_t _timer;

// static AlgoFw_Platform_t _pfm;
void* timer_thread(void* arg);

#define DEBUG_TIMER_JITTER

// 10kHz高精度定时器平台
// 优化措施：
// 1. 实时调度(SCHED_FIFO)最高优先级
// 2. CPU亲和性绑定减少调度延迟  
// 3. 内存锁定防止页面交换
// 4. 使用CLOCK_MONOTONIC_RAW避免时钟调整
// 5. 绝对时间模式减少累积误差
// 6. 优化信号掩码减少中断延迟
// ALGOFW_PLATFORM_REGISTER(&_pfm, timer20k)
void monitor_timer_performance() ;

void timer_handler(int sig, siginfo_t* si, void* uc) {
    // 使用更轻量级的处理方式，减少函数调用开销
    static volatile int timer_flag = 0;
    timer_flag = 1;  // 设置标志位，在主循环中处理
    // monitor_timer_performance();
    // 直接调用平台运行函数，减少延迟
    // AlgoFw_Platform_Run(&_pfm);
    
    // 可选：统计定时器抖动（调试时启用）
    #ifdef DEBUG_TIMER_JITTER
    static struct timespec last_time = {0, 0};
    struct timespec now;
    clock_gettime(CLOCK_MONOTONIC, &now);
    
    if (last_time.tv_sec != 0) {
        long long diff_ns = (now.tv_sec - last_time.tv_sec) * 1000000000LL + 
                           (now.tv_nsec - last_time.tv_nsec);
        if (diff_ns > 110000 || diff_ns < 90000) { // 超出±10%
            printf("Timer jitter: %lld ns\n", diff_ns - 100000);
        }
    }
    last_time = now;
    #endif
}

void setup_10k_timer()
{
    struct sigaction sa;
    struct sigevent sev;
    struct itimerspec its;
    struct sched_param param;
    cpu_set_t cpuset;
    
    // 设置CPU亲和性，绑定到特定CPU核心减少调度延迟
    CPU_ZERO(&cpuset);
    CPU_SET(0, &cpuset);  // 绑定到CPU0
    if (sched_setaffinity(0, sizeof(cpuset), &cpuset) == -1) {
        perror("sched_setaffinity failed");
    }
    
    // 设置进程为实时调度，最高优先级
    param.sched_priority = sched_get_priority_max(SCHED_FIFO);
    if (sched_setscheduler(0, SCHED_FIFO, &param) == -1) {
        perror("sched_setscheduler failed, need root privileges for real-time scheduling");
    }

    // 锁定内存，防止页面交换影响实时性能（提前锁定）
    if (mlockall(MCL_CURRENT | MCL_FUTURE) == -1) {
        perror("mlockall failed, need root privileges for memory locking");
    }

    // 设置信号处理函数，优化信号掩码
    sa.sa_flags = SA_SIGINFO | SA_RESTART | SA_NODEFER;  // 添加SA_NODEFER减少信号处理延迟
    sigemptyset(&sa.sa_mask);  // 只阻塞必要的信号
    sigaddset(&sa.sa_mask, SIGRTMIN + 1);  // 阻塞相邻的实时信号
    sigaddset(&sa.sa_mask, SIGRTMIN + 3);
    sa.sa_sigaction = timer_handler;
    sigaction(SIGRTMIN + 2, &sa, NULL);

    // 创建定时器，使用高精度时钟和优化配置
    sev.sigev_notify = SIGEV_SIGNAL;
    sev.sigev_signo = SIGRTMIN + 2;
    sev.sigev_value.sival_ptr = &_timer;
    // 使用CLOCK_MONOTONIC_RAW避免NTP调整影响
    if (timer_create(CLOCK_MONOTONIC_RAW, &sev, &_timer) == -1) {
        // 如果MONOTONIC_RAW不支持，回退到MONOTONIC
        timer_create(CLOCK_MONOTONIC, &sev, &_timer);
    }

    // 预热系统，执行一些内存访问减少首次执行延迟
    volatile int dummy = 0;
    for (int i = 0; i < 1000; i++) {
        dummy += i;
    }

    // 配置定时器为100us周期 (10kHz)，使用绝对时间模式减少累积误差
    struct timespec start_time;
    clock_gettime(CLOCK_MONOTONIC, &start_time);
    
    its.it_value.tv_sec = start_time.tv_sec;
    its.it_value.tv_nsec = start_time.tv_nsec + 100000;  // 100微秒后开始
    if (its.it_value.tv_nsec >= 1000000000) {
        its.it_value.tv_sec++;
        its.it_value.tv_nsec -= 1000000000;
    }
    
    its.it_interval.tv_sec = 0;
    its.it_interval.tv_nsec = 100000;  // 100微秒周期
    
    // 使用TIMER_ABSTIME确保精确的周期性
    if (timer_settime(_timer, TIMER_ABSTIME, &its, NULL) == -1) {
        // 如果绝对时间模式失败，使用相对时间模式
        its.it_value.tv_sec = 0;
        its.it_value.tv_nsec = 100000;
        timer_settime(_timer, 0, &its, NULL);
    }
}

// 定时器性能监控函数（可选）
void monitor_timer_performance() {
    static struct timespec last_time = {0, 0};
    static long long min_interval = LLONG_MAX;
    static long long max_interval = 0;
    static long long total_intervals = 0;
    static int count = 0;
    
    struct timespec now;
    clock_gettime(CLOCK_MONOTONIC, &now);
    
    if (last_time.tv_sec != 0) {
        long long interval_ns = (now.tv_sec - last_time.tv_sec) * 1000000000LL + 
                               (now.tv_nsec - last_time.tv_nsec);
        
        if (interval_ns < min_interval) min_interval = interval_ns;
        if (interval_ns > max_interval) max_interval = interval_ns;
        total_intervals += interval_ns;
        count++;
        
        // 每1000次打印统计信息
        if (count % 1000 == 0) {
            long long avg_interval = total_intervals / count;
            printf("Timer stats - Min: %lld ns, Max: %lld ns, Avg: %lld ns, Jitter: %lld ns\n",
                   min_interval, max_interval, avg_interval, max_interval - min_interval);
        }
    }
    last_time = now;
}

