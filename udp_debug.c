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
#include "../Algorithm_Framework/AlgoFw/component/AlgoFw_Butterworth2Lpf.h"
#include "../Algorithm_Framework/AlgoFw/component/AlgoFw_Comp_Rms.h"
#include "../Algorithm_Framework/AlgoFw/component/AlgoFw_Comp_Pll.h"
#include "../Algorithm_Framework/AlgoFw/package/sim_inv/sim_inv.h"
#include "../Algorithm_Framework/AlgoFw/package/sim_pv/sim_pv.h"
#include "mppt.h"
#include "../Algorithm_Framework/AlgoFw/package/sim_energy/sim_energy.h"
ALGOFW_PLATFORM_IMPORT(timer20k);

ALGOFW_SIGN_IMPORT(grid_vol);
ALGOFW_SIGN_IMPORT(grid_cur);
ALGOFW_SIGN_IMPORT(sigsin_2);
ALGOFW_SIGN_IMPORT(grid_cur_pll);
ALGOFW_SIGN_IMPORT(grid_cur_rms);
ALGOFW_SIGN_IMPORT(sigsin_unit);

extern SimPV_Params_t pv_sim;
extern MPPT_Controller_t g_mppt_ctrl;
extern ALgoFw_Comp_Butterworth2LPF_t lpf_filter;

static algo_float32_t simulate_pv_current(algo_float32_t voltage, 
                                         algo_float32_t irradiance, 
                                         algo_float32_t temperature)
{
    // 简化的光伏模型
    const algo_float32_t voc = 400.0f;      // 开路电压
    const algo_float32_t isc = 9.0f;       // 短路电流
    const algo_float32_t vmp = 320.0f;      // 最大功率点电压
    const algo_float32_t imp = 9.325f;       // 最大功率点电流
    
    // 考虑光照和温度影响
    algo_float32_t irr_factor = irradiance / 1000.0f;
    algo_float32_t temp_factor = 1.0f - 0.004f * (temperature - 25.0f);
    
    // 简化的I-V特性曲线
    algo_float32_t current = 0.0f;
    if (voltage < voc * temp_factor) {
        current = isc * irr_factor * temp_factor * (1.0f - exp((voltage - voc * temp_factor) / 5.0f));
        if (current < 0) current = 0.0f;
    }
    
    return current;
}

extern float pwr_inv;
extern float pwr_load;
extern float pwr_pv;
extern float pwr_chg;
extern ALgoFw_Comp_Notch_t notch;
extern sim_inv_t inverter;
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
        static float v=0;
        v+=0.1*0.01;
        float pw=simulate_pv_current(v, 1000.0f, 25.0f);
        if(v > 1000.0f)v=1000.0f;
        float d = (((ALgoFw_Comp_Spll_t*)(ALGOFW_SIGN_GET_FROM_NAME(grid_cur_pll)->component)))->park.d.f32;
        float q = (((ALgoFw_Comp_Spll_t*)(ALGOFW_SIGN_GET_FROM_NAME(grid_cur_pll)->component)))->park.q.f32;
        // 构造数据包：前4字节为0x00，后跟sinValue，pll.vol_rms，最后加4字节0x00,0x00,0x80,0x7F
        // memcpy(buf, arg, 4*UDP_DATA_COUNT);
        debug_cache[0] = ALGOFW_SIGN_GET_FROM_NAME(grid_cur)->output.signs[0].f32;
        debug_cache[1] = sim_energy_get_pwr_inv();
        debug_cache[2] = sim_energy_get_pwr_load();
        debug_cache[3] = sim_energy_get_pwr_pv();
        debug_cache[4] = sim_energy_get_pwr_bat();
        debug_cache[5] = sim_energy_get_pwr_grid();
        debug_cache[6] = sim_energy_get_pwr_chg();
        debug_cache[7] = sim_energy_get_pwr_nload();
        debug_cache[8] = sim_energy_get_pwr_opcs();
        debug_cache[9] = sim_energy_get_pwr_ct();
        debug_cache[10] = inverter.output.bus_voltage;
        debug_cache[11] = inverter.output.bus_current;
        debug_cache[12] = ((ALgoFw_Comp_SigSin_t*)(ALGOFW_SIGN_GET_FROM_NAME(grid_cur)->component))->wn.f32/3.1415926/2.0;
        debug_cache[13] = (((ALgoFw_Comp_Rms_t*)(ALGOFW_SIGN_GET_FROM_NAME(grid_cur_rms)->component)))->sig_freq.f32; // 保留字段
        debug_cache[14] = (((ALgoFw_Comp_Rms_t*)(ALGOFW_SIGN_GET_FROM_NAME(grid_cur_rms)->component)))->vol_rms.f32; // 保留字段
        debug_cache[15] = inverter.state.bus_vc_diff; // 保留字段

        sendto(sockfd, buf, sizeof(buf), 0, (struct sockaddr*)&servaddr, sizeof(servaddr));

        // 使用nanosleep替代usleep，更不容易被信号中断
        struct timespec req = { 0, 1000000 }; // 1ms = 1000000 nanoseconds
        usleep(100);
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


