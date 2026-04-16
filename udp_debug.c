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
#include "Demo_Config.h"
#include "AlgoFw/package/sim_spice/sim_inv3ph.h"
#include "AlgoFw/component/Comp_3phDecouple.h"
#include "AlgoFw/component/Comp_Fll_3ph.h"
#include "AlgoFw/package/cntl/inverter_3ph/inverter_3ph_def.h"
#include "power_calc_1ph.h"

extern Sim_Inv3Ph_t inv3ph_sim;
extern Inv3Ph_Decouple_t gDecouple_iL1;
extern Power1Ph_t pwr_a;
extern Power1Ph_t pwr_b;
extern Power1Ph_t pwr_c;

void* udp_send_thread(void* arg) {
    // 屏蔽实时信号，避免usleep被中断
    sigset_t set;
    sigemptyset(&set);
    sigaddset(&set, SIGRTMIN + 2);
    pthread_sigmask(SIG_BLOCK, &set, NULL);

    // UDP socket 初始化
    int sockfd = socket(AF_INET, SOCK_DGRAM, 0);
    if(sockfd < 0) {
        perror("socket creation failed");
        return NULL;
    }

    struct sockaddr_in servaddr;
    memset(&servaddr, 0, sizeof(servaddr));
    servaddr.sin_family = AF_INET;
    servaddr.sin_port = htons(UDP_SEND_PORT); // 目标端口
    servaddr.sin_addr.s_addr = inet_addr("127.0.0.1"); // 目标IP

    unsigned char buf[4 * UDP_DATA_COUNT + 4] = { 0 };
    buf[4 * (UDP_DATA_COUNT)+0] = 0x00;
    buf[4 * (UDP_DATA_COUNT)+1] = 0x00;
    buf[4 * (UDP_DATA_COUNT)+2] = 0x80;
    buf[4 * (UDP_DATA_COUNT)+3] = 0x7F;

    float* debug_cache = buf;

    while(1) {
        static float v = 0;
        v += 0.1 * 0.01;
        // float pw=simulate_pv_current(v, 1000.0f, 25.0f);
        if(v > 1000.0f)v = 1000.0f;
        // float d = (((Comp_Spll_t*)(ALGOFW_SIGN_GET_FROM_NAME(grid_cur_pll)->component)))->park.d.f32;
        // float q = (((Comp_Spll_t*)(ALGOFW_SIGN_GET_FROM_NAME(grid_cur_pll)->component)))->park.q.f32;
        // 构造数据包：前4字节为0x00，后跟sinValue，pll.vol_rms，最后加4字节0x00,0x00,0x80,0x7F
        // memcpy(buf, arg, 4*UDP_DATA_COUNT);

        if(inv3ph_sim.cA1==0)
            continue;

        debug_cache[0] = 0;
        debug_cache[1] = Sim_Get_NodeVoltage(inv3ph_sim.circuit, 21);
        debug_cache[2] = Sim_Get_NodeVoltage(inv3ph_sim.circuit, 22);
        debug_cache[3] = Sim_Get_NodeVoltage(inv3ph_sim.circuit, 23);
        debug_cache[4] = Sim_Get_NodeVoltage(inv3ph_sim.circuit, 24);
        debug_cache[5] = Sim_Get_NodeVoltage(inv3ph_sim.circuit, 25);
        debug_cache[6] = Sim_Get_NodeVoltage(inv3ph_sim.circuit, 26);
        debug_cache[7] = inv3ph_sim.lA1->base.current;
        debug_cache[8] = inv3ph_sim.lB1->base.current;
        debug_cache[9] = inv3ph_sim.lC1->base.current;
        debug_cache[10] = gDecouple_iL1.o_decouple.dp;
        debug_cache[11] = gDecouple_iL1.o_decouple.qp;
        debug_cache[12] = gDecouple_iL1.o_decouple.dn;
        debug_cache[13] = gDecouple_iL1.o_decouple.qn;
        debug_cache[14] = pwr_a.P;
        debug_cache[15] = pwr_b.P;
        debug_cache[16] = pwr_c.P;
        debug_cache[17] = pwr_a.Q;
        debug_cache[18] = pwr_b.Q;
        debug_cache[19] = pwr_c.Q;
        debug_cache[20] = 20;
        debug_cache[21] = 21;
        debug_cache[22] = 22;
        debug_cache[23] = 23;
        debug_cache[24] = 24;
        debug_cache[25] = 25;
        debug_cache[26] = 26;
        debug_cache[27] = 27;
        debug_cache[28] = 28;
        debug_cache[29] = 29;
        debug_cache[30] = 30;
        debug_cache[31] = 31;



        sendto(sockfd, buf, sizeof(buf), 0, (struct sockaddr*)&servaddr, sizeof(servaddr));

        // 使用nanosleep替代usleep，更不容易被信号中断
        struct timespec req = { 0, 1000000 }; // 1ms = 1000000 nanoseconds
        usleep(10000);
    }

    close(sockfd);
    return NULL;
}

void* udp_receive_thread(void* arg) {
    // 屏蔽实时信号，避免被中断
    sigset_t set;
    sigemptyset(&set);
    sigaddset(&set, SIGRTMIN + 2);
    pthread_sigmask(SIG_BLOCK, &set, NULL);

    // UDP socket 初始化
    int sockfd = socket(AF_INET, SOCK_DGRAM, 0);
    if(sockfd < 0) {
        perror("UDP receive socket creation failed");
        return NULL;
    }

    // 绑定本地地址和端口
    struct sockaddr_in servaddr;
    memset(&servaddr, 0, sizeof(servaddr));
    servaddr.sin_family = AF_INET;
    servaddr.sin_port = htons(UDP_RECV_PORT); // 接收端口（不同于发送端口）
    servaddr.sin_addr.s_addr = INADDR_ANY; // 监听所有接口

    if(bind(sockfd, (struct sockaddr*)&servaddr, sizeof(servaddr)) < 0) {
        perror("UDP bind failed");
        close(sockfd);
        return NULL;
    }

    printf("UDP receive thread started, listening on port 1348...\n");

    unsigned char recv_buf[4 * UDP_DATA_COUNT + 4] = { 0 };
    struct sockaddr_in clientaddr;
    socklen_t client_len = sizeof(clientaddr);

    while(1) {
        // 接收数据
        ssize_t recv_len = recvfrom(sockfd, recv_buf, sizeof(recv_buf), 0,
            (struct sockaddr*)&clientaddr, &client_len);

        if(recv_len > 0) {
            // printf("Received %zd bytes from %s:%d\n", 
            //        recv_len, inet_ntoa(clientaddr.sin_addr), ntohs(clientaddr.sin_port));

            // 打印原始字节数据（十六进制格式）
            // printf("Raw data (hex): ");
            // for (int i = 0; i < recv_len && i < 64; i++) { // 限制打印前64字节
            //     printf("%02x ", recv_buf[i]);
            //     if ((i + 1) % 16 == 0) printf("\n                ");
            // }
            // printf("\n\n");

            demo_command_parsing(recv_buf);
        } else if(recv_len < 0) {
            perror("recvfrom failed");
        }
    }

    close(sockfd);
    return NULL;
}


