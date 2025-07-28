#define _GNU_SOURCE
#include <signal.h>
#include <time.h>
#include <bits/sigaction.h>

#include "../Algorithm_Framework/AlgoFw/include/AlgoFw_Core.h"
#include <sys/timerfd.h>
#include <sys/epoll.h>
#include <pthread.h>
#include <time.h>
#include <unistd.h>
#include <stdio.h>

static timer_t _timer;

static AlgoFw_Platform_t _pfm;
void* timer_thread(void* arg);

ALGOFW_PLATFORM_REGISTER(&_pfm, timer10k)

void timer_handler(int sig, siginfo_t* si, void* uc) {
    // 这里可以放周期性任务
    AlgoFw_Platform_Run(&_pfm);
}

void setup_10k_timer()
{
    // struct sigaction sa;
    // struct sigevent sev;
    // struct itimerspec its;

    // // 设置信号处理函数
    // sa.sa_flags = SA_SIGINFO;
    // sigemptyset(&sa.sa_mask);
    // sa.sa_sigaction = timer_handler;
    // sigaction(SIGRTMIN + 2, &sa, NULL);

    // // 创建定时器
    // sev.sigev_notify = SIGEV_SIGNAL;
    // sev.sigev_signo = SIGRTMIN + 2;
    // sev.sigev_value.sival_ptr = &_timer;
    // timer_create(CLOCK_REALTIME, &sev, &_timer);

    // // 配置定时器为5ms周期
    // its.it_value.tv_sec = 0;
    // its.it_value.tv_nsec = 1 * 100 * 1000;
    // its.it_interval.tv_sec = 0;
    // its.it_interval.tv_nsec = 1 * 100 * 1000;
    // timer_settime(_timer, 0, &its, NULL);

    pthread_t thread;
    pthread_create(&thread, NULL, timer_thread, NULL);
    pthread_join(thread, NULL);
}

void* timer_thread(void* arg) {
    struct sched_param param = { .sched_priority = 99 }; // 最高实时优先级
    pthread_setschedparam(pthread_self(), SCHED_FIFO, &param);

    int tfd = timerfd_create(CLOCK_MONOTONIC, TFD_NONBLOCK);
    struct itimerspec its = {
        .it_interval = { .tv_sec = 0, .tv_nsec = 100000 }, // 100μs
        .it_value    = { .tv_sec = 0, .tv_nsec = 100000 }
    };
    timerfd_settime(tfd, 0, &its, NULL);

    while (1) {
        uint64_t expirations;
        read(tfd, &expirations, sizeof(expirations)); // 阻塞等待
        // 执行定时任务 (保持短小精悍！)
        AlgoFw_Platform_Run(&_pfm);
    }
    close(tfd);
    return NULL;
}

// int main() {
//     pthread_t thread;
//     pthread_create(&thread, NULL, timer_thread, NULL);
//     pthread_join(thread, NULL);
//     return 0;
// }
