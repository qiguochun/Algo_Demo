#define _GNU_SOURCE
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

static pthread_t busywait_thread_id;
static volatile int busywait_running = 0;
// static AlgoFw_Platform_t _pfm;

// // #define DEBUG_TIMER_JITTER

// ALGOFW_PLATFORM_REGISTER(&_pfm, timer10k)

// 中断优化函数
static int optimize_interrupts_for_realtime() {
    FILE *fp;
    char line[256];
    char irq_path[128];
    int irq_num;
    int optimized_count = 0;
    
    printf("开始优化中断分布...\n");
    
    // 读取/proc/interrupts找到需要优化的中断
    fp = fopen("/proc/interrupts", "r");
    if (!fp) {
        perror("无法打开 /proc/interrupts");
        return -1;
    }
    
    // 跳过头行
    fgets(line, sizeof(line), fp);
    
    while (fgets(line, sizeof(line), fp)) {
        // 解析中断号和名称
        if (sscanf(line, "%d:", &irq_num) == 1) {
            char *irq_name = strchr(line, ':');
            if (irq_name) {
                irq_name += 2; // 跳过 ": "
                
                // 检查是否是需要重定向的中断
                if (strstr(irq_name, "eth") || strstr(irq_name, "ens") || 
                    strstr(irq_name, "usb") || strstr(irq_name, "xhci") ||
                    strstr(irq_name, "ahci") || strstr(irq_name, "timer") ||
                    strstr(irq_name, "nvme") || strstr(irq_name, "sata") ||
                    strstr(irq_name, "mmc") || strstr(irq_name, "ehci") ||
                    strstr(irq_name, "ohci")) {
                    
                    // 将中断绑定到CPU0
                    snprintf(irq_path, sizeof(irq_path), "/proc/irq/%d/smp_affinity", irq_num);
                    FILE *affinity_fp = fopen(irq_path, "w");
                    if (affinity_fp) {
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
    FILE *fp;
    
    printf("优化CPU%d的内核线程分布...\n", cpu_id);
    
    // 尝试将RCU回调移出专用CPU
    snprintf(path, sizeof(path), "/sys/devices/system/cpu/cpu%d/rcu_nocbs", cpu_id);
    fp = fopen(path, "w");
    if (fp) {
        fprintf(fp, "1");
        fclose(fp);
        printf("CPU%d RCU回调已禁用\n", cpu_id);
    } else {
        printf("警告: 无法禁用CPU%d的RCU回调 (可能需要内核参数支持)\n", cpu_id);
    }
    
    return 0;
}

// 高精度忙等待定时器线程
void* busywait_timer_thread(void* arg) {
    struct timespec start_time, current_time, target_time;
    const long long period_ns = 100000; // 100微秒 = 100,000纳秒
    long long accumulated_ns = 0;
    int cycle_count = 0;
    
#ifdef DEBUG_TIMER_JITTER
    static struct timespec last_exec_time = {0, 0};
    static long long min_interval = LLONG_MAX;
    static long long max_interval = 0;
    static long long total_intervals = 0;
    static int count = 0;
#endif

    // 设置线程为实时调度，最高优先级
    struct sched_param param;
    param.sched_priority = sched_get_priority_max(SCHED_FIFO);
    if (pthread_setschedparam(pthread_self(), SCHED_FIFO, &param) != 0) {
        perror("pthread_setschedparam failed");
    }

    // 设置CPU亲和性到专用核心
    cpu_set_t cpuset;
    CPU_ZERO(&cpuset);
    CPU_SET(10, &cpuset);  // 使用CPU10作为专用定时器核心
    pthread_setaffinity_np(pthread_self(), sizeof(cpuset), &cpuset);

    // 进一步优化线程设置
    // 设置线程名称便于调试
    pthread_setname_np(pthread_self(), "RT_Timer_10k");
    
    // 预热CPU缓存，执行一些计算来填充缓存
    volatile long long warmup_sum = 0;
    for (int i = 0; i < 10000; i++) {
        warmup_sum += i * i;
    }
    
    // 预分配和锁定栈内存
    char stack_warmup[8192];
    memset(stack_warmup, 0, sizeof(stack_warmup));
    if (mlock(stack_warmup, sizeof(stack_warmup)) == 0) {
        printf("线程栈内存已锁定\n");
    }

    // 获取起始时间
    clock_gettime(CLOCK_MONOTONIC, &start_time);
    target_time = start_time;
    
    printf("BusyWait timer started on CPU10 with SCHED_FIFO (最高优先级)\n");
    printf("预热完成，开始高精度定时循环...\n");
    
    while (busywait_running) {
        // 计算下一个目标时间
        accumulated_ns += period_ns;
        target_time.tv_sec = start_time.tv_sec + accumulated_ns / 1000000000LL;
        target_time.tv_nsec = start_time.tv_nsec + (accumulated_ns % 1000000000LL);
        
        if (target_time.tv_nsec >= 1000000000LL) {
            target_time.tv_sec++;
            target_time.tv_nsec -= 1000000000LL;
        }
        
        // 忙等待直到目标时间
        do {
            clock_gettime(CLOCK_MONOTONIC, &current_time);
            
            // 如果距离目标时间还有超过1微秒，让出CPU
            long long remaining_ns = (target_time.tv_sec - current_time.tv_sec) * 1000000000LL + 
                                   (target_time.tv_nsec - current_time.tv_nsec);
            
            if (remaining_ns > 1000) {  // 超过1微秒
                sched_yield();  // 让出CPU给其他任务
            }
            
        } while ((current_time.tv_sec < target_time.tv_sec) || 
                 (current_time.tv_sec == target_time.tv_sec && current_time.tv_nsec < target_time.tv_nsec));
        
#ifdef DEBUG_TIMER_JITTER
        if (last_exec_time.tv_sec != 0) {
            long long diff_ns = (current_time.tv_sec - last_exec_time.tv_sec) * 1000000000LL + 
                               (current_time.tv_nsec - last_exec_time.tv_nsec);
            
            if (diff_ns < min_interval) min_interval = diff_ns;
            if (diff_ns > max_interval) max_interval = diff_ns;
            total_intervals += diff_ns;
            count++;
            
            if (count % 10000 == 0) {
                long long avg_interval = total_intervals / count;
                printf("BusyWait stats - Min: %lld ns, Max: %lld ns, Avg: %lld ns, Jitter: %lld ns\n",
                       min_interval, max_interval, avg_interval, max_interval - min_interval);
                
                // 重置统计
                min_interval = LLONG_MAX;
                max_interval = 0;
                total_intervals = 0;
                count = 0;
            }
        }
        last_exec_time = current_time;
#endif
        
        // 执行定时任务
        // AlgoFw_Platform_Run(&_pfm);
        cycle_count++;
        
        // 检查累积误差，每10000次重新同步
        if (cycle_count % 10000 == 0) {
            clock_gettime(CLOCK_MONOTONIC, &current_time);
            long long expected_ns = cycle_count * period_ns;
            long long actual_ns = (current_time.tv_sec - start_time.tv_sec) * 1000000000LL + 
                                 (current_time.tv_nsec - start_time.tv_nsec);
            long long drift_ns = actual_ns - expected_ns;
            
            if (abs(drift_ns) > period_ns) {  // 如果漂移超过一个周期
                printf("Timer drift correction: %lld ns after %d cycles\n", drift_ns, cycle_count);
                // 重新校准
                start_time = current_time;
                accumulated_ns = 0;
                cycle_count = 0;
            }
        }
    }
    
    return NULL;
}

int setup_busywait_10k_timer() {
    printf("正在设置BusyWait高精度定时器...\n");
    
    // 优化系统中断分布和CPU隔离
    if (getuid() == 0) {  // 检查是否有root权限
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
    if (sched_setscheduler(0, SCHED_FIFO, &param) == -1) {
        perror("sched_setscheduler failed, need root privileges");
    }
    
    // 锁定内存
    if (mlockall(MCL_CURRENT | MCL_FUTURE) == -1) {
        perror("mlockall failed, need root privileges");
    }
    
    // 启动忙等待定时器线程
    busywait_running = 1;
    if (pthread_create(&busywait_thread_id, NULL, busywait_timer_thread, NULL) != 0) {
        perror("pthread_create failed");
        busywait_running = 0;
        return -1;
    }
    
    printf("BusyWait-based 10kHz timer started successfully\n");
    return 0;
}

void stop_busywait_10k_timer() {
    if (busywait_running) {
        printf("正在停止BusyWait定时器...\n");
        busywait_running = 0;
        pthread_join(busywait_thread_id, NULL);
        
        // 恢复系统设置（如果有root权限）
        if (getuid() == 0) {
            printf("恢复系统设置...\n");
            
            // 重启irqbalance服务
            system("systemctl start irqbalance 2>/dev/null || service irqbalance start 2>/dev/null || true");
            
            // 恢复CPU频率调节为按需模式
            system("echo ondemand > /sys/devices/system/cpu/cpu10/cpufreq/scaling_governor 2>/dev/null || true");
            
            printf("系统设置已恢复\n");
        }
        
        printf("BusyWait-based timer stopped\n");
    }
}
