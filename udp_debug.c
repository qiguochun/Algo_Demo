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
#include "../Algorithm_Framework/AlgoFw/component/Comp_Rms.h"
#include "../Algorithm_Framework/AlgoFw/component/Comp_Pll.h"
#include "../Algorithm_Framework/AlgoFw/component/Comp_NoiseVar.h"
// #include "../Algorithm_Framework/AlgoFw/component/Comp_GCC.h"
// #include "../Algorithm_Framework/AlgoFw/package/sim_pv/mppt.h"
#include "mppt.h"
#include "../Algorithm_Framework/AlgoFw/package/sim_energy/sim_energy.h"
#include "../Algorithm_Framework/AlgoFw/package/cntl/inverter_3ph/inverter_3ph_def.h"
#include "../Algorithm_Framework/AlgoFw/component/Comp_3phDecouple.h"
#include "../Algorithm_Framework/AlgoFw/package/sim_spice/sim_spice_comp.h"
#include "../Algorithm_Framework/AlgoFw/package/sim_spice/sim_buck.h"
#include "../Algorithm_Framework/AlgoFw/package/sim_spice/sim_boost.h"
#include "../Algorithm_Framework/AlgoFw/package/sim_spice/sim_boost_pv.h"
#include "../Algorithm_Framework/AlgoFw/package/sim_spice/sim_boost_dual.h"
#include "../Algorithm_Framework/AlgoFw/package/sim_spice/sim_inv3ph.h"
#include "../Algorithm_Framework/AlgoFw/package/sim_spice/sim_inv1ph.h"
#include "../Algorithm_Framework/AlgoFw/package/sim_spice/sim_inv1ph_dual.h"
#include "../Algorithm_Framework/AlgoFw/component/Comp_Fll_3ph.h"
#include "../Algorithm_Framework/AlgoFw/component/Comp_Diff.h"
#include "../Algorithm_Framework/AlgoFw/package/sim_energy/energy_ctrl.h"
#include "../Algorithm_Framework/AlgoFw/package/sim_pv/sim_pv.h"
#include "../Algorithm_Framework/AlgoFw/package/cntl/pv/pv.h"
#include "../Algorithm_Framework/AlgoFw/component/Comp_DcExtract.h"
// extern PVObserver_t pv_observer;
ALGOFW_PLATFORM_IMPORT(timer20k);

ALGOFW_SIGN_IMPORT(grid_vol);
ALGOFW_SIGN_IMPORT(grid_cur);
ALGOFW_SIGN_IMPORT(sigsin_2);
ALGOFW_SIGN_IMPORT(grid_cur_pll);
ALGOFW_SIGN_IMPORT(grid_cur_rms);
ALGOFW_SIGN_IMPORT(sigsin_unit);


extern float sim_time;
extern Sim_Boost_PV_t boost_pv;
extern Comp_Diff_t diff_pv_power;
extern Comp_Diff_t diff_pv_v;
extern float dVref_show, Vref_show;
extern EnergyCtrlOutput_t* energy_ctrl_output;
extern SimPV_Params_t pv_sim[4];
extern float i_err_sum;
extern float gCurPv[4];
extern float gPwrLim;
extern Comp_NoiseVar_t noise_var_vol;
extern Comp_NoiseVar_t noise_var_curr;
extern Comp_NoiseVar_t noise_var_pwr1;
extern float sim_time;
// extern Comp_GCC_Handle_t Gcc_handle;
// extern Comp_GCC_Config_t Gcc_config;
// extern Comp_GCC_Result_t Gcc_result;
extern float sina, sinb;
extern Comp_Rms_t rms;
extern float vref, v_ent, ccm_k, ccm_k_i, ccm_k_v, pv_L_est;
extern float o_A_hat;
extern float o_v_pv_hat;
extern float o_p_pv_hat;
extern float pv_l_cur;
extern Comp_DcExtract_t dc_extract_bus;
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
        // float pw=simulate_pv_current(v, 1000.0f, 25.0f);
        // float d = (((Comp_Spll_t*)(ALGOFW_SIGN_GET_FROM_NAME(grid_cur_pll)->component)))->park.d.f32;
        // float q = (((Comp_Spll_t*)(ALGOFW_SIGN_GET_FROM_NAME(grid_cur_pll)->component)))->park.q.f32;
        // 构造数据包：前4字节为0x00，后跟sinValue，pll.vol_rms，最后加4字节0x00,0x00,0x80,0x7F
        // memcpy(buf, arg, 4*UDP_DATA_COUNT);

        if(boost_pv.v1 == 0)
            continue;

        Pv_Channel_Cntl_t* ch = &gPvData.channel_cntl[0];

        algo_f32_t pv_k = 2 * PV_HW_INDUCTANCE_H * PV_HW_SWITCH_FREQ_HZ * ch->curr_filter;
        algo_f32_t duty_dcm = M_F_SQRT(fabsf(pv_k) * (ch->bus_volt_filter - ch->o_vref) / (ch->o_vref * ch->bus_volt_filter));
        algo_f32_t duty_ccm = 1 - ch->o_vref / ch->bus_volt_filter;
        debug_cache[0] = sim_time;
        debug_cache[1] = gPvData.channel_cntl[0].o_vref;
        debug_cache[2] = gPvData.channel_cntl[0].volt_inst;
        debug_cache[3] = gPvData.total_pwr_limit;
        debug_cache[4] = boost_pv.params.duty_cycle;
        debug_cache[5] = gPvData.channel_cntl[0].power_inst;
        debug_cache[6] = gPvData.channel_cntl[0].volt_inst;
        debug_cache[7] = gPvData.channel_cntl[0].curr_inst;
        debug_cache[8] = gPvData.channel_cntl[0].pwr_noise_std;
        debug_cache[9] = gPvData.channel_cntl[0].o_valid;
        debug_cache[10] = gPvData.channel_cntl[0].ch_state;
        debug_cache[11] = gPvData.channel_cntl[0].bus_volt_filter;
        debug_cache[12] = gPvData.channel_cntl[0].bus_voltage;
        debug_cache[13] = boost_pv.l1->base.current;
        debug_cache[14] = pv_l_cur;
        debug_cache[15] = gPvData.channel_cntl[0].curr_ave;
        debug_cache[16] = gPvData.channel_cntl[0].curr_filter;
        debug_cache[17] = ccm_k;
        debug_cache[18] = ccm_k_v;
        debug_cache[19] = ccm_k_i;
        debug_cache[20] = pv_L_est;
        debug_cache[21] = gPvData.channel_cntl[0].observer.alpha_hat_smooth;
        debug_cache[22] = gPvData.channel_cntl[0].observer.alpha_hat_corrected;
        debug_cache[23] = o_p_pv_hat;
        debug_cache[24] = Sim_Get_NodeVoltage(boost_pv.circuit, 3);
        debug_cache[25] = gPvData.channel_cntl[0].observer.Voc_estimate;
        debug_cache[26] = duty_dcm;
        debug_cache[27] = duty_ccm;
        debug_cache[28] = gPvData.channel_cntl[0].observer.L_estimate_H*1000000.0;
        debug_cache[29] = boost_pv.pv1->base.current * Sim_Get_NodeVoltage(boost_pv.circuit, 1);
        debug_cache[30] = gPvData.channel_cntl[0].duty_offset;

        sendto(sockfd, buf, sizeof(buf), 0, (struct sockaddr*)&servaddr, sizeof(servaddr));

        // 使用nanosleep替代usleep，更不容易被信号中断
        struct timespec req = { 0, 1000000 }; // 1ms = 1000000 nanoseconds
        usleep(10000);
        sched_yield();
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


