#define _GNU_SOURCE
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <arpa/inet.h>
#include <sys/socket.h>
#include <pthread.h>
#include <math.h>
#include <signal.h>
#include "../Algorithm_Framework/AlgoFw/include/AlgoFw_Core.h"
#include <stdlib.h>
#include "../Algorithm_Framework/AlgoFw/component/signal/AlgoFw_Comp_SigSin.h"
#include "Demo_Config.h"
#include "../Algorithm_Framework/AlgoFw/include/AlgoFw_Core.h"
#include "../Algorithm_Framework/AlgoFw/component/signal/AlgoFw_Comp_SigSin.h"
#include "../Algorithm_Framework/AlgoFw/include/AlgoFw_Core.h"
#include "../Algorithm_Framework/AlgoFw/component/signal/AlgoFw_Comp_SigSin.h"
#include "../Algorithm_Framework/AlgoFw/component/AlgoFw_Comp_BiquadLpf2.h"
#include "../Algorithm_Framework/AlgoFw/component/AlgoFw_Comp_Rms.h"
#include "../Algorithm_Framework/AlgoFw/component/AlgoFw_Comp_Pll.h"


ALGOFW_PLATFORM_IMPORT(timer10k);

ALGOFW_SIGN_IMPORT(grid_vol);
ALGOFW_SIGN_IMPORT(grid_cur);
ALGOFW_SIGN_IMPORT(grid_cur_pll);
ALGOFW_SIGN_IMPORT(grid_cur_rms);


void* udp_send_thread(void* arg) {
    // 屏蔽实时信号，避免usleep被中断
    sigset_t set;
    sigemptyset(&set);
    sigaddset(&set, SIGRTMIN + 2);
    pthread_sigmask(SIG_BLOCK, &set, NULL);
    
    // UDP socket 初始化
    int sockfd = socket(AF_INET, SOCK_DGRAM, 0);
    if (sockfd < 0) {
        perror("socket creation failed");
        return NULL;
    }

    struct sockaddr_in servaddr;
    memset(&servaddr, 0, sizeof(servaddr));
    servaddr.sin_family = AF_INET;
    servaddr.sin_port = htons(1347); // 目标端口
    servaddr.sin_addr.s_addr = inet_addr("127.0.0.1"); // 目标IP

    unsigned char buf[4 * UDP_DATA_COUNT + 4] = { 0 };
    buf[4 * (UDP_DATA_COUNT) + 0] = 0x00;
    buf[4 * (UDP_DATA_COUNT) + 1] = 0x00;
    buf[4 * (UDP_DATA_COUNT) + 2] = 0x80;
    buf[4 * (UDP_DATA_COUNT) + 3] = 0x7F;

    float* debug_cache=buf;

    while (1) {

        // 构造数据包：前4字节为0x00，后跟sinValue，pll.vol_rms，最后加4字节0x00,0x00,0x80,0x7F
        // memcpy(buf, arg, 4*UDP_DATA_COUNT);
        debug_cache[ 0] = ALGOFW_SIGN_GET_FROM_NAME(grid_cur)->output.signs[0].f32;
        debug_cache[ 1] = ALGOFW_SIGN_GET_FROM_NAME(grid_cur_rms)->output.f32;
        debug_cache[ 2] = 0;
        debug_cache[ 3] = ((ALgoFw_Comp_Rms_t*)(ALGOFW_SIGN_GET_FROM_NAME(grid_cur_rms)->component))->sig_freq.f32;
        debug_cache[ 4] = ((ALgoFw_Comp_Spll_t*)(ALGOFW_SIGN_GET_FROM_NAME(grid_cur_pll)->component))->w.f32;
        debug_cache[ 5] = ((ALgoFw_Comp_Rms_t*)(ALGOFW_SIGN_GET_FROM_NAME(grid_cur_rms)->component))->kalman.state.angle;
        debug_cache[ 6] = (((ALgoFw_Comp_Spll_t*)(ALGOFW_SIGN_GET_FROM_NAME(grid_cur_pll)->component)))->park.d.f32;
        debug_cache[ 7] = (((ALgoFw_Comp_Spll_t*)(ALGOFW_SIGN_GET_FROM_NAME(grid_cur_pll)->component)))->d_filter.f32;
        debug_cache[ 8] = (((ALgoFw_Comp_Spll_t*)(ALGOFW_SIGN_GET_FROM_NAME(grid_cur_pll)->component)))->f_filter.f32;
        debug_cache[ 9] = 0;
        debug_cache[10] = ((ALgoFw_Comp_Rms_t*)(ALGOFW_SIGN_GET_FROM_NAME(grid_cur_rms)->component))->vol_rms.f32;
        debug_cache[11] = 0;

        sendto(sockfd, buf, sizeof(buf), 0, (struct sockaddr*)&servaddr, sizeof(servaddr));
        
        // 使用nanosleep替代usleep，更不容易被信号中断
        struct timespec req = {0, 1000000}; // 1ms = 1000000 nanoseconds
        usleep(100);
    }

    close(sockfd);
    return NULL;
}