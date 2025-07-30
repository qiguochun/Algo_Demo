#ifndef TIMER_SOLUTIONS_H
#define TIMER_SOLUTIONS_H

// 方案1: 信号定时器 (原始)
void setup_10k_timer();

// 方案2: TimerFD定时器 (推荐)
int setup_timerfd_10k_timer();
void stop_timerfd_10k_timer();

// 方案3: 忙等待定时器 (最低抖动)
int setup_busywait_10k_timer();
void stop_busywait_10k_timer();

#endif // TIMER_SOLUTIONS_H
