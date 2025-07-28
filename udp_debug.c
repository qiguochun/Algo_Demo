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


ALGOFW_SIGN_IMPORT(grid_vol);
ALGOFW_SIGN_IMPORT(grid_cur);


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
    servaddr.sin_port = htons(12345); // 目标端口
    servaddr.sin_addr.s_addr = inet_addr("192.168.1.101"); // 目标IP

    unsigned char buf[4 + 4 * UDP_DATA_COUNT + 4] = { 0 };
    buf[4 * (UDP_DATA_COUNT + 1) + 0] = 0x00;
    buf[4 * (UDP_DATA_COUNT + 1) + 1] = 0x00;
    buf[4 * (UDP_DATA_COUNT + 1) + 2] = 0x80;
    buf[4 * (UDP_DATA_COUNT + 1) + 3] = 0x7F;

    while (1) {

        // 构造数据包：前4字节为0x00，后跟sinValue，pll.vol_rms，最后加4字节0x00,0x00,0x80,0x7F
        memcpy(buf + 4 * 1, arg, 4*5);

        sendto(sockfd, buf, sizeof(buf), 0, (struct sockaddr*)&servaddr, sizeof(servaddr));
        
        // 使用nanosleep替代usleep，更不容易被信号中断
        struct timespec req = {0, 1000000}; // 1ms = 1000000 nanoseconds
        nanosleep(&req, NULL);
    }

    close(sockfd);
    return NULL;
}