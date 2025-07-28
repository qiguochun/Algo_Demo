#define _GNU_SOURCE
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <arpa/inet.h>
#include <sys/socket.h>
#include <pthread.h>
#include <math.h>
#include "../Algorithm_Framework/AlgoFw/include/AlgoFw_Core.h"
#include <stdlib.h>
#include "../Algorithm_Framework/AlgoFw/component/signal/AlgoFw_Comp_SigSin.h"
#include "Demo_Config.h"
#include <signal.h>
#include <time.h>


ALGOFW_PLATFORM_IMPORT(main_while);
ALGOFW_PLATFORM_IMPORT(timer10k);

ALGOFW_SIGN_IMPORT(grid_vol);
ALGOFW_SIGN_IMPORT(grid_cur);

ALGOFW_COMP_SIGSIN_P_VAR_CREATE(sigsin, 0.5f * 2.0f * 3.1415926f, 325.0f, 200.0f);
ALGOFW_COMP_SIGSIN_P_VAR_CREATE(sigsin_irq, 0.5f * 2.0f * 3.1415926f, 325.0f, 10000.0f);

typedef struct {
    float a0, a1, a2;
    float b1, b2;
    float x1, x2;
    float y1, y2;
} BiquadLPF2_t;

BiquadLPF2_t lpf;

// 初始化二阶低通滤波器
/**
 * @brief 初始化二阶低通滤波器结构体。
 *
 * 本函数根据采样频率、截止频率和品质因数(Q)设置二阶低通滤波器的系数和内部状态。
 *
 * @param lpf 指向 BiquadLPF2_t 滤波器结构体的指针。
 * @param fs  采样频率（Hz）。
 * @param fc  截止频率（Hz）。
 * @param Q   品质因数，控制滤波器的谐振特性。
 */
void BiquadLPF2_Init(BiquadLPF2_t* lpf, float fs, float fc, float Q) {
    float w0 = 2.0f * M_PI * fc / fs;
    float alpha = sinf(w0) / (2.0f * Q);
    float cosw0 = cosf(w0);

    float b0 = (1.0f - cosw0) / 2.0f;
    float b1 = 1.0f - cosw0;
    float b2 = (1.0f - cosw0) / 2.0f;
    float a0 = 1.0f + alpha;
    float a1 = -2.0f * cosw0;
    float a2 = 1.0f - alpha;

    lpf->a0 = b0 / a0;
    lpf->a1 = b1 / a0;
    lpf->a2 = b2 / a0;
    lpf->b1 = a1 / a0;
    lpf->b2 = a2 / a0;
    lpf->x1 = lpf->x2 = 0.0f;
    lpf->y1 = lpf->y2 = 0.0f;
}

// 二阶低通滤波器处理函数
float BiquadLPF2_Process(BiquadLPF2_t* lpf, float x) {
    float y = lpf->a0 * x + lpf->a1 * lpf->x1 + lpf->a2 * lpf->x2
        - lpf->b1 * lpf->y1 - lpf->b2 * lpf->y2;
    lpf->x2 = lpf->x1;
    lpf->x1 = x;
    lpf->y2 = lpf->y1;
    lpf->y1 = y;
    return y;
}

typedef struct pwr_cla_compute_stru_t
{
    float vol_in;                // Input: Sine Signal
    float vol_in_last;
    float vol_delta;
    float vol_delta_last;
    float vol_pp;
    float vol_filter;

    float vol_rms;            // Output: RMS Value
    float vol_avg;            // Output: Average Value
    float vol_ema;            // Output: Exponential Moving Average Value
    // internal variables
    float vol_acc_avg;
    float vol_acc_rms;
    float vol_acc_ema;
    float vol_acc_rms_sqrt;
    float vol_sample_norm;    // normalized value of current sample

    float sample_freq;        // Input: Signal Sampling Freq
    float threshold;        // Input: Voltage level corresponding to zero i/p
    float sig_freq;            // Output: Signal Freq
    float inv_nsamples;
    float inv_sqrt_nsamples;
    float max;

    float zcd;                // Output: Zero Cross detected
    float zcd_count;                // Output: Zero Cross detected
    float prev_sign;
    float curr_sign;
    float nsamples;            // samples in half cycle input waveform
    float nsamples_min;
    float nsamples_max;
    float max_freq;
    float compute_complete;
    float sign; //无功功率符号
} PwrClaCompute_t;

void RmsPwrClaCalcStep(PwrClaCompute_t* data, float vol_input)
{
    float sign = 1.0f;
    float isnsamples = 0.0f;
    data->vol_in = vol_input;
    // data->vol_filter=data->vol_filter*0.995+data->vol_in*0.005;
    data->vol_filter = BiquadLPF2_Process(&lpf, data->vol_in);
    data->vol_delta = data->vol_filter - data->vol_in_last;
    data->vol_in_last = data->vol_filter;

    if ((data->vol_delta > 0 && data->vol_delta_last < 0)
        || (data->vol_delta < 0 && data->vol_delta_last>0)
        || (data->vol_delta == 0)) {
        data->vol_pp = fabs(data->vol_filter);
    }
    // if (data->vol_delta < 0 && data->vol_delta_last>0) {
    //     data->vol_pp = -1;
    // }
    data->vol_delta_last = data->vol_delta;


    data->sign = sign;

    data->vol_sample_norm = data->vol_in * data->vol_in;
    if (data->vol_in > data->threshold) {
        data->curr_sign = 1.0f;
    } else {
        data->curr_sign = 0.0f;
    }

    if (data->compute_complete >= 1.0f) {
        // data->sig_freq = 0;
        data->vol_acc_avg = 0.0f;
        data->vol_acc_rms = 0.0f;
        data->nsamples = 0.0f;
        data->zcd_count = 0.0f;
        data->compute_complete = 0.0f;
    }
    if (((data->prev_sign != data->curr_sign) && (data->curr_sign == 1.0f)) || (data->nsamples >= data->nsamples_max)) {
        data->zcd_count = data->zcd_count + 1.0f;
        if (data->nsamples_min < data->nsamples) {
            isnsamples = (1.0f / data->nsamples);
            data->inv_sqrt_nsamples = sqrtf(data->nsamples);
            data->vol_acc_rms_sqrt = sqrtf(data->vol_acc_rms);
            data->sig_freq = (data->sample_freq * isnsamples) * data->zcd_count;
            data->vol_rms = 1.0f / data->inv_sqrt_nsamples * data->vol_acc_rms_sqrt;
            data->vol_avg = data->vol_acc_avg * isnsamples;
            data->compute_complete = 2.0f;
        }
    }
    data->nsamples = data->nsamples + 1.0f;
    data->vol_acc_rms = data->vol_acc_rms + data->vol_sample_norm;
    data->vol_acc_avg = data->vol_acc_avg + data->vol_in;
    data->prev_sign = data->curr_sign;
}

void RmsPwrClaInit(PwrClaCompute_t* data, float compute_freq, float low_freq, float high_freq, float ac_period)
{
    data->sample_freq = compute_freq;
    data->threshold = 0.0f;
    data->nsamples_max = data->sample_freq / (low_freq)*ac_period;
    data->nsamples_min = data->sample_freq / (high_freq)*ac_period;
    data->nsamples = 0.0f;
    data->vol_acc_avg = 0.0f;
    data->vol_acc_rms = 0.0f;
    data->zcd_count = 0.0f;
    data->compute_complete = 0.0f;
}

PwrClaCompute_t pll;

void* platform_main_while_thread(void* argv)
{
    sigset_t set;
    sigemptyset(&set);
    sigaddset(&set, SIGRTMIN + 2);
    pthread_sigmask(SIG_BLOCK, &set, NULL);
    AlgoFw_Platform_t* platform = ALGOFW_PLATFORM_GET_FROM_NAME(main_while);
    while (1) {

        AlgoFw_Platform_Run(platform);
        usleep(5000);
    }
}

int main(int argc, char* argv[]) {
    // Check if the correct number of arguments is provided
    algo_int8_t AlgoFw_Core_Init(void);
    AlgoFw_Core_Init();

    RmsPwrClaInit(&pll, 200, 0.4, 0.6, 1);
    BiquadLPF2_Init(&lpf, 200, 0.5, 0.707);

    AlgoFw_Platform_t* platform;
    platform = ALGOFW_PLATFORM_GET_FROM_NAME(main_while);
    printf("platform Name: %s\n", platform->desc->name);
    for (const AlgoFw_SignDesc_t* i = platform->desc->sign_begin; i <= platform->desc->sign_end; i++) {
        printf("    Sign Name: %s\n", i->name);
    }

    platform = ALGOFW_PLATFORM_GET_FROM_NAME(timer10k);
    printf("platform Name: %s\n", platform->desc->name);
    for (const AlgoFw_SignDesc_t* i = platform->desc->sign_begin; i <= platform->desc->sign_end; i++) {
        printf("    Sign Name: %s\n", i->name);
    }

    // 启动UDP发送线程
    pthread_t udp_thread;
    void* udp_send_thread(void* arg);

    algo_float32_t debug_cache[UDP_DATA_COUNT * 4] = { 0 };

    // pthread_create(&udp_thread, NULL, udp_send_thread, debug_cache);
    // pthread_create(&udp_thread, NULL, platform_main_while_thread, NULL);

    // 可以选择 pthread_join(udp_thread, NULL); 等待线程结束，或让主线程继续做其他事
    void setup_10k_timer();
    setup_10k_timer();

    // sigset_t set;
    // sigemptyset(&set);
    // sigaddset(&set, SIGRTMIN + 2);
    // pthread_sigmask(SIG_BLOCK, &set, NULL);

    while (1) {
        // 主线程可以做其他事情，或直接sleep

        debug_cache[0] = ALGOFW_SIGN_GET_FROM_NAME(grid_vol)->output.signs[0].f32;
        debug_cache[1]=ALGOFW_SIGN_GET_FROM_NAME(grid_cur)->output.signs[0].f32;
        struct timespec ts;
        clock_gettime(CLOCK_REALTIME, &ts);
        printf("%d\n",platform->run_period.nsec);
        struct timespec req = {1, 0}; // 1 second = 1秒 + 0纳秒
        nanosleep(&req, NULL);
    }

    return 0;
}

AlgoFw_Sign_t sign0 = {
    .component = (ALgoFw_Component_t*)&sigsin,
    .input = NULL
};
AlgoFw_Sign_t sign1 = {
    .component = (ALgoFw_Component_t*)&sigsin_irq,
    .input = NULL
};
AlgoFw_Sign_t sign2;
AlgoFw_Sign_t sign3;
AlgoFw_Sign_t sign4;
AlgoFw_Sign_t sign5;
AlgoFw_Sign_t sign6;
AlgoFw_Sign_t sign7;
AlgoFw_Sign_t sign8;

ALGOFW_SIGN_F_REGISTER(&sign6, moto_vol, main_while, 2);
ALGOFW_SIGN_F_REGISTER(&sign7, moto_cur, timer10k, 2);
ALGOFW_SIGN_P_VAR_REGISTER(&sign0, grid_vol, main_while, 0);
ALGOFW_SIGN_P_VAR_REGISTER(&sign1, grid_cur, timer10k, 0);
ALGOFW_SIGN_F_REGISTER(&sign3, load_vol, main_while, 1);
ALGOFW_SIGN_F_REGISTER(&sign4, load_cur, timer10k, 1);

void AlgoFw_Clock_GetTime(AlgoFw_TimeSpec_t* timeSpec)
{
    // 默认实现为空，子系统可以重载此函数以提供具体的时间获取逻辑
    // 例如，可以使用系统时钟或其他计时器来获取当前时间
    // 这里可以添加日志或调试信息以便跟踪调用情况
    struct timespec ts;
    clock_gettime(CLOCK_REALTIME, &ts);
    timeSpec->sec = ts.tv_sec%0xFFFFFFFF; // 32-bit seconds
    // 确保纳秒部分在32位范围内
    if (ts.tv_nsec < 0 || ts.tv_nsec >= 1000000000) {
        ts.tv_nsec = 0; // 如果纳秒值不合法，设置为0
    }
    timeSpec->nsec = ts.tv_nsec;
}
