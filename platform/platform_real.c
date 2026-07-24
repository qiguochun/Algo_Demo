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
#include "AlgoFw/include/AlgoFw_Core.h"
#include "../Demo_Config.h"
#include "AlgoFw/component/signal/AlgoFw_Comp_SigSin.h"
// #include "../../Algorithm_Framework/AlgoFw/component/Comp_Rms.h"
// #include "../../Algorithm_Framework/AlgoFw/component/Comp_Pll.h"
#include "AlgoFw/component/Comp_3phDecouple.h"
#include "AlgoFw/component/Comp_Fll_3ph.h"
#include "AlgoFw/component/Comp_Diff.h"
#include "AlgoFw/component/Comp_NoiseVar.h"
#include "AlgoFw/component/Comp_Rms.h"
#include "../mppt.h"
#include "AlgoFw/package/sim_energy/sim_energy.h"
#include "AlgoFw/package/sim_pv/sim_pv.h"
#include "AlgoFw/package/cntl/inverter_3ph/inverter_3ph.h"
#include "AlgoFw/package/cntl/inverter_3ph/inverter_3ph_def.h"
#include "AlgoFw/package/cntl/inverter_3ph/inverter_3ph_interface.h"
#include "AlgoFw/package/cntl/sts/sts.h"
#include "AlgoFw/package/cntl/pv/pv.h"
#include "AlgoFw/package/cntl/pv/pv_calc.h"
#include "AlgoFw/package/miscellaneous/gaussian_noise.h"
#include "AlgoFw/package/sim_spice/sim_spice_comp.h"
#include "AlgoFw/package/sim_spice/sim_buck.h"
#include "AlgoFw/package/sim_spice/sim_boost.h"
#include "AlgoFw/package/sim_spice/sim_boost_pv.h"
#include "AlgoFw/package/sim_spice/sim_boost_dual.h"
#include "AlgoFw/package/sim_spice/sim_inv3ph.h"
#include "AlgoFw/package/sim_spice/sim_inv1ph.h"
#include "AlgoFw/package/sim_spice/sim_inv1ph_dual.h"
#include "AlgoFw/package/sim_energy/energy_ctrl.h"
#include "AlgoFw/component/Comp_DcExtract.h"

float pv_power_max = 12000;


ALGOFW_PLATFORM_IMPORT(timer20k);

Comp_Rms_t rms;

ALGOFW_SIGN_IMPORT(grid_vol);
ALGOFW_SIGN_IMPORT(grid_cur);
ALGOFW_SIGN_IMPORT(sigsin_2);
ALGOFW_SIGN_IMPORT(grid_cur_pll);
ALGOFW_SIGN_IMPORT(grid_cur_rms);
ALGOFW_SIGN_IMPORT(sigsin_unit);

static AlgoFw_Platform_t _pfm;
ALGOFW_PLATFORM_REGISTER(&_pfm, timer20k)

#define REALTIME_FREQ 1e7
#define REALTIME_TIME (1.0f/REALTIME_FREQ)

#define CNTL_LOOP_FREQ 5000.0f
#define CNTL_LOOP_TIME (1.0f/CNTL_LOOP_FREQ)

static pthread_t busywait_thread_id;
static pthread_t busywait_thread_id20k;
static pthread_t busywait_thread_id80k;
static volatile int busywait_running = 0;

float test_D = 0.5;
float inv_vol;

float sim_time = 0;
ALgoFw_Comp_GaussianNoise_t noise_bus_vol;
ALgoFw_Comp_GaussianNoise_t noise_a_vc;
ALgoFw_Comp_GaussianNoise_t noise_b_vc;
ALgoFw_Comp_GaussianNoise_t noise_c_vc;
ALgoFw_Comp_GaussianNoise_t noise_a_currL1;
ALgoFw_Comp_GaussianNoise_t noise_b_currL1;
ALgoFw_Comp_GaussianNoise_t noise_c_currL1;
ALgoFw_Comp_GaussianNoise_t noise_a_currL2;
ALgoFw_Comp_GaussianNoise_t noise_b_currL2;
ALgoFw_Comp_GaussianNoise_t noise_c_currL2;


Sim_Boost_PV_t boost_pv;
// Comp_Diff_t diff_pv_power;
// Comp_Diff_t diff_pv_v;

SimPV_Params_t pv_sim[4];
static volatile int run_count = 0;
double theta_real = 0;

float gVolPv[4];
float gCurPv[4];
float gDutyPv[4];

extern EnergyCtrlOutput_t* energy_ctrl_output;
extern EnergyCtrlInput_t* energy_ctrl_input;
extern algo_f32_t gPwrLim;

Comp_DcExtract_t dc_extract_bus;

float v_ent = 0;
void InitPv(SimPV_Params_t* p_pv_sim, float mpv, float mpc)
{
    SimPV_Init(p_pv_sim);
    SimPV_SetParams(p_pv_sim,
        4000.0f,  // 额定功率 300W
        mpv / 0.8,   // 开路电压 40V
        mpc / 0.9,    // 短路电流 9.5A
        mpv,   // 最大功率点电压 32V
        mpc); // 最大功率点电流 9.375A

    SimPV_SetBoostParams(p_pv_sim,
        0.98f,   // 基础效率 98%
        10.0f,    // 最小输入电压 10V
        450.0f,   // 最大输入电压 400V (略小于开路电压)
        0.99f,   // 最大占空比 98%
        0.01f);  // 最小占空比 2%

    SimPV_SetEnvironment(p_pv_sim, 1000.0f, 25.0f);  // 1000W/m², 30°C
    SimPV_SetBusVoltage(p_pv_sim, 500.0f);  // 400V母线
    SimPV_Enable(p_pv_sim, 1);
}
float test_flag;

float pv_l_cur;

void thread_func()
{

    Sim_Boost_PV_Params_t pv_params;
    pv_params.sample_time = REALTIME_TIME;
    pv_params.inductor = 1000e-6;
    pv_params.inductor_2 = 2.2e-3;
    pv_params.inductor_resistance = 0.5;
    pv_params.capacitor = 600e-6;
    pv_params.capacitor_esr = 0.5;
    pv_params.bus_voltage = 480.0f;
    pv_params.bus_resistance = 1.0;
    pv_params.bus_capacitor = 20e-6;
    pv_params.duty_cycle = 0.0f;
    pv_params.load_resistance = 0.1f;
    pv_params.dt = REALTIME_TIME;
    pv_params.pwm_frequency = 30000.0f;
    pv_params.pv_params.irradiance = 1000.0f; // 光照强度 (W/m²)
    pv_params.pv_params.temperature = 25.0f;   // 温度 (°C)
    pv_params.pv_params.rated_power = 6000.0f; // 额定功率 (W)
    pv_params.pv_params.open_voltage = 240 / 0.8;   // 开路电压 Voc (V)
    pv_params.pv_params.short_current = 6.0f / 0.9;  // 短路电流 Isc (A)
    pv_params.pv_params.mpp_voltage = 240.0f;   // 最大功率点电压 Vmp (V)
    pv_params.pv_params.mpp_current = 6.0f;   // 最大功率点电流 Imp (A)

    Sim_Boost_PV_Init(&boost_pv, &pv_params);

    // Comp_Diff_Init(&diff_pv_power, 31.40f, 100, 0.00005f);
    // Comp_Diff_Init(&diff_pv_v, 31.40f, 100, 0.00005f);
    AlgoFw_GaussianNoise_Init(&noise_bus_vol, 0.0f, 0.2f, 666);
    AlgoFw_GaussianNoise_Init(&noise_a_currL1, 0.0f, 0.2f, 4);

    InitPv(&pv_sim[0], 200.0f, 10.0f);
    // InitPv(&pv_sim[1], 350.0f, 12.0f);
    // InitPv(&pv_sim[2], 350.0f, 16.0f);
    // InitPv(&pv_sim[3], 350.0f, 12.0f);
    float theta = 0;
    int isRuned_1 = 1;
    int isRuned_2 = 1;
    // Comp_DcExtract_F32_Init_Notch(&dc_extract_bus,  100.0f * M_2PI, CNTL_LOOP_TIME, 5.0f, 0.00001f);
    Comp_DcExtract_F32_Init_SOGI(&dc_extract_bus, 3.0f, 100.0f * M_2PI, CNTL_LOOP_TIME);
    while(1) {

        if(++run_count > REALTIME_FREQ) {
            run_count = 0;
        }
        // float PvPwrTotal
        //     = pv_sim[0].actual_voltage * pv_sim[0].actual_current
        //     + pv_sim[1].actual_voltage * pv_sim[1].actual_current
        //     + pv_sim[2].actual_voltage * pv_sim[2].actual_current;

        // if(PvPwrTotal > 1000) {
        //     test_flag = 1;
        // }
        // float busCur = PvPwrTotal / pv_sim[0].actual_bus_voltage;
        // SimPV_SetBusVoltage(&pv_sim[0], 800.0f + busCur * pv_sim[0].bus_resistance);
        // SimPV_SetBusVoltage(&pv_sim[1], 800.0f + busCur * pv_sim[1].bus_resistance);
        // SimPV_SetBusVoltage(&pv_sim[2], 800.0f + busCur * pv_sim[2].bus_resistance);
        if(theta > 2.0f * M_PI) {
            theta -= 2.0f * M_PI;
        }
        // if(sim_time < 0.2) {

        //     dc_extract_bus.engine.sogi.wn = 100.0f * M_2PI;
        // } else {
            //     dc_extract_bus.engine.sogi.wn = 120.0f * M_2PI;
            //     theta += 120.0f * M_2PI * REALTIME_TIME;
            //     // boost_pv.v1->base.value = 480.0 + sinf(theta) * 10.0;
            // }
        theta += 100.0f * M_2PI * REALTIME_TIME;
        boost_pv.v1->base.value = 480.0 + sinf(theta) * 20.0;
// boost_pv.params.duty_cycle = 0.5f;
        Sim_Boost_PV_Step(&boost_pv);
        algo_f32_t alpha = (algo_f32_t)1000.0f * M_2PI / REALTIME_FREQ;
        // pv_l_cur = boost_pv.l1->base.current;
        pv_l_cur = pv_l_cur * (1.0f - alpha) + alpha * boost_pv.l1->base.current;
        // SimPV_Calculate(&pv_sim[0]);
        // SimPV_Calculate(&pv_sim[1]);
        // SimPV_Calculate(&pv_sim[2]);
        // SimPV_Calculate(&pv_sim[3]);
        // if(run_count % (int)(REALTIME_FREQ/20000) == 0) {
        //     // cpu_func();
        //     // cla_func();
        // }



        // static float bus_R = 0.1f;
        // if(sim_time >= 40.0f) {

        //     // if(pv_sim[0].bus_resistance < 4)
        //     //     pv_sim[0].bus_resistance += 10 * REALTIME_TIME;
        //     // // pv_sim[0].bus_resistance = 1;
        //     // pv_sim[1].bus_resistance = pv_sim[0].bus_resistance;
        //     // pv_sim[2].bus_resistance = pv_sim[0].bus_resistance;
        //     // if(bus_R < 4)
        //     //     bus_R += 10 * REALTIME_TIME;
        //                 // sim_energy_set_pwr_load(16000.0f);
        //                 // SimPV_SetBusVoltage(&pv_sim[0], 420.0f);
        //                 // SimPV_SetBusVoltage(&pv_sim[1], 420.0f);
        //                 // SimPV_SetBusVoltage(&pv_sim[2], 420.0f);
        //                 // SimPV_SetBusVoltage(&pv_sim[3], 420.0f);
        //                 // pv_sim[0].mpp_voltage = 450.0f;
        //                 // pv_sim[1].mpp_voltage = 450.0f;
        //                 // pv_sim[2].mpp_voltage = 450.0f;
        //                 // pv_sim[0].open_voltage = 500.0f;
        //                 // pv_sim[1].open_voltage = 500.0f;
        //                 // pv_sim[2].open_voltage = 500.0f;
        //     SimPV_SetParams(pv_sim,
        //         4000.0f,  // 额定功率 300W
        //         300.0f / 0.8,   // 开路电压 40V
        //         6.66f / 0.9,    // 短路电流 9.5A
        //         300.0f,   // 最大功率点电压 32V
        //         6.66f); // 最大功率点电流 9.375A
        //     bus_R = 4.0f;
        // } else {
        //     pv_sim[0].bus_resistance = 0.1;
        //     pv_sim[1].bus_resistance = 0.1;
        //     pv_sim[2].bus_resistance = 0.1;
        //     bus_R = 0.1f;
        //     // sim_energy_set_pwr_load(0.0f);
        // }

        // float total_pv_current
        //     = pv_sim[0].actual_current
        //     + pv_sim[1].actual_current
        //     + pv_sim[2].actual_current
        //     + pv_sim[3].actual_current;
        // static float bus_voltage_R = 500.0f;
        // bus_voltage_R = bus_voltage_R * 0.9999 + 0.0001 * (500.0f + bus_R * total_pv_current);
        // SimPV_SetBusVoltage(&pv_sim[0], bus_voltage_R);
        // SimPV_SetBusVoltage(&pv_sim[1], bus_voltage_R);
        // SimPV_SetBusVoltage(&pv_sim[2], bus_voltage_R);
        // SimPV_SetBusVoltage(&pv_sim[3], bus_voltage_R);
        // gPwrLim = 200;

        // sched_yield();

        volatile int run_count_period = run_count % (int)(REALTIME_FREQ / CNTL_LOOP_FREQ);
        if(run_count_period == 0) {

            sim_time += CNTL_LOOP_TIME;
            cla_func();
            cpu_func();
        }
    }

}

void* busywait_timer_thread(void* arg) {

    thread_func();

    return NULL;
}

extern float Calc_theta;

void cla_func()
{


    // Calc_theta = theta_real;
    // Calc_Data();
    // if(sim_time >= 0.1)
    //     boost_cntl_run();
    gPvData.bus_volt = Sim_Get_NodeVoltage(boost_pv.circuit, 3);
    // gPvData.bus_volt = Comp_DcExtract_F32_Run(&dc_extract_bus, Sim_Get_NodeVoltage(boost_pv.circuit, 3));
    gVolPv[0] = Sim_Get_NodeVoltage(boost_pv.circuit, 1) + 2.0f * AlgoFw_GaussianNoise_Generate_F32(&noise_bus_vol);
    gCurPv[0] = pv_l_cur + 0.2f * AlgoFw_GaussianNoise_Generate_F32(&noise_a_currL1);
    Pv_LoopData_Calc();
}
float dVref_show;
float Vref_show;
double mppt_dP(float V, float I)
{
    static double V_prev = 0;
    static double I_prev = 0;
    static double P_prev = 0;
    static double Vref = 350;
    double P = V * I;
    double dP = P - P_prev;
    double dV = V - V_prev;
    V_prev = V;
    I_prev = I;
    P_prev = P;
    if(fabs(dV) < 0.01f)
        dV = 0.01f; // 防止除零

    double dVref = dP / dV * 0.5;
    // dVref = diff_pv_power.output/diff_pv_v.output*0.05;
    if(dVref > 10.0f)
        dVref = 10.0f;
    if(dVref < -10.0f)
        dVref = -10.0f;

    Vref += dVref;
    dVref_show = dVref;
    Vref_show = Vref;
    return Vref;
}
float i_err_sum = 0;
Comp_NoiseVar_t noise_var_vol;
Comp_NoiseVar_t noise_var_curr;
Comp_NoiseVar_t noise_var_pwr0;
Comp_NoiseVar_t noise_var_pwr1;
Comp_NoiseVar_t noise_var_pwr2;

float sina = 0;
float sinb = 0;

// Comp_GCC_Handle_t Gcc_handle;
// Comp_GCC_Config_t Gcc_config;
// Comp_GCC_Result_t Gcc_result;
float vref = 400;
float ccm_k_i;
float ccm_k_v;
float ccm_k;
float pv_L_est;
float testglag = 0;
float o_A_hat;
float o_v_pv_hat;
float o_p_pv_hat;
void cpu_func()
{
    static int cnt = 0;
    cnt++;
    // boost_pv.params.duty_cycle += 1.0 * 0.00005;
    // gVolPv[0] = pv_sim[0].actual_voltage + 1.0f * AlgoFw_GaussianNoise_Generate_F32(&noise_bus_vol).f32;
    // gVolPv[1] = pv_sim[1].actual_voltage + 1.0f * AlgoFw_GaussianNoise_Generate_F32(&noise_bus_vol).f32;
    // gVolPv[2] = pv_sim[2].actual_voltage + 1.0f * AlgoFw_GaussianNoise_Generate_F32(&noise_bus_vol).f32;
    // gVolPv[3] = pv_sim[3].actual_voltage + 1.0f * AlgoFw_GaussianNoise_Generate_F32(&noise_bus_vol).f32;
    // gCurPv[0] = pv_sim[0].actual_current + 1.0f * AlgoFw_GaussianNoise_Generate_F32(&noise_a_currL1).f32;
    // gCurPv[1] = pv_sim[1].actual_current + 1.0f * AlgoFw_GaussianNoise_Generate_F32(&noise_a_currL1).f32;
    // gCurPv[2] = pv_sim[2].actual_current + 1.0f * AlgoFw_GaussianNoise_Generate_F32(&noise_a_currL1).f32;
    // gCurPv[3] = pv_sim[3].actual_current + 1.0f * AlgoFw_GaussianNoise_Generate_F32(&noise_a_currL1).f32;

    double vol = gVolPv[0];
    double curr = gCurPv[0];
    double power = vol * curr;

    if(cnt == CNTL_LOOP_FREQ) {

        // gPvData.channel_cntl[0].o_vref = 450;
        // gPvData.channel_cntl[1].o_vref = 450;
        // gPvData.channel_cntl[2].o_vref = 450;

    } else {

    }

    static double sum_v = 0;
    static double sum_i = 0;
    static double filter_v = 0;
    static double filter_i = 0;
    // if(energy_ctrl_output != NULL)
    //     MpptSetPvPwr(energy_ctrl_output->power_pv2bus_set);

    // gPwrLim = energy_ctrl_output->power_pv2bus_set;

    filter_v = 0.01f * vol + 0.99f * filter_v;
    filter_i = 0.01f * curr + 0.99f * filter_i;
    // if(cnt > 20000) {
    //     sum_v += vol;
    //     sum_i += curr;
    //     if(cnt % 2000 == 0) {
    //         gPvData.channel_cntl[0].volt = sum_v / 2000.0f;
    //         gPvData.channel_cntl[0].curr = sum_i / 2000.0f;
    //         // gPvData.channel_mppt[0].volt = vol;
    //         // gPvData.channel_mppt[0].curr = curr;
    //         gPvData.channel_cntl[0].power = gPvData.channel_cntl[0].volt * gPvData.channel_cntl[0].curr;
    //         gPvData.pv_bus_voltage = pv_sim[0].actual_bus_voltage;

    //         Pv_Mppt_Trace();
    //         sum_v = 0;
    //         sum_i = 0;
    //     }
    // } else {
    //     sum_v = 0;
    //     sum_i = 0;
    //     gPvData.channel_cntl[0].o_vref = pv_sim[0].actual_bus_voltage;
    // }
    if(gPvData.channel_cntl[0].curr_ave < 0.01f)
        gPvData.channel_cntl[0].curr_ave = 0.01f;

    // gPvData.bus_volt = pv_sim[0].actual_bus_voltage;

    // gPvData.bus_volt = Comp_DcExtract_F32_Run(&dc_extract_bus, Sim_Get_NodeVoltage(boost_pv.circuit, 3));
    gPvData.channel_cntl[0].volt_inst = gVolPv[0];
    gPvData.channel_cntl[0].curr_inst = gCurPv[0];
    gPvData.channel_cntl[0].power_inst = gPvData.channel_cntl[0].volt_inst * gPvData.channel_cntl[0].curr_inst;
    gPvData.channel_cntl[1].volt_inst = gVolPv[1];
    gPvData.channel_cntl[1].curr_inst = gCurPv[1];
    gPvData.channel_cntl[1].power_inst = gPvData.channel_cntl[1].volt_inst * gPvData.channel_cntl[1].curr_inst;
    gPvData.channel_cntl[2].volt_inst = gVolPv[2];
    gPvData.channel_cntl[2].curr_inst = gCurPv[2];
    gPvData.channel_cntl[2].power_inst = gPvData.channel_cntl[2].volt_inst * gPvData.channel_cntl[2].curr_inst;
    // gPvData.channel_cntl[3].volt_inst = gVolPv[3];
    // gPvData.channel_cntl[3].curr_inst = gCurPv[3];
    // gPvData.channel_cntl[3].power_inst = gPvData.channel_cntl[3].volt_inst * gPvData.channel_cntl[3].curr_inst;

    if(gPvData.channel_cntl[0].power_inst < 0)
        gPvData.channel_cntl[0].power_inst = 0;
    if(gPvData.channel_cntl[1].power_inst < 0)
        gPvData.channel_cntl[1].power_inst = 0;
    if(gPvData.channel_cntl[2].power_inst < 0)
        gPvData.channel_cntl[2].power_inst = 0;
    // if(gPvData.channel_cntl[3].power_inst < 0)
    //     gPvData.channel_cntl[3].power_inst = 0;
    // gPvCfg.pwr_limit = 2000;
    float cur_limit;
    float busR = 1;
    if(sim_time > 40.0f) {
        // SimPV_SetBusVoltage(&pv_sim[0], 420.0f);
        // gCurLim = 10;
        // gPwrLim = 3000;
    } else {
        // SimPV_SetBusVoltage(&pv_sim[0], 480.0f);
        cur_limit = 15;
        // gPwrLim = 20000;
    }
    // Pv_Channel_Trace();
    Pv_Run();
    Comp_NoiseVar_Run_F32(&noise_var_vol, gVolPv[0]);
    Comp_NoiseVar_Run_F32(&noise_var_curr, gCurPv[0]);
    Comp_NoiseVar_Run_F32(&noise_var_pwr0, gVolPv[0] * gCurPv[0]);
    Comp_NoiseVar_Run_F32(&noise_var_pwr1, gVolPv[1] * gCurPv[1]);
    Comp_NoiseVar_Run_F32(&noise_var_pwr2, gVolPv[2] * gCurPv[2]);
    gPvData.channel_cntl[0].pwr_noise_std = noise_var_pwr0.noise_std;
    gPvData.channel_cntl[1].pwr_noise_std = noise_var_pwr1.noise_std;
    gPvData.channel_cntl[2].pwr_noise_std = noise_var_pwr2.noise_std;
    // gPvData.channel_cntl[3].pwr_noise_std = noise_var_pwr2.noise_std;
    // gPwrLim = 6000;

    static float theta = 0;
    theta += 104.0 * 3.1415926 / CNTL_LOOP_FREQ;

    // sina = sinf(theta) * 325 + 4.0f * AlgoFw_GaussianNoise_Generate_F32(&noise_bus_vol);
    // sinb = sinf(theta + 1) * 2 + 3.0f * AlgoFw_GaussianNoise_Generate_F32(&noise_bus_vol).f32;

    if(cnt % 10 == 0) {

        // Comp_GCC_Feed_F32(&Gcc_handle, sina, sinb);
        // Comp_GCC_Compute_F32(&Gcc_handle, &Gcc_result);
        // Comp_Rms_Run_F32(&rms, sina);
    }
    PV_FaultCheck_Run();

    if(cnt % (int)(CNTL_LOOP_FREQ / 10) == 0) {
        Pv_Mppt_Run();
        // if(gPvData.channel_cntl[0].ch_state == CH_PV_WORKING)
        //     PVObserver_Update_SageHusa(
        //         &pv_observer,
        //         boost_pv.params.duty_cycle,
        //         gPvData.channel_cntl[0].curr_ave,
        //         480,
        //         &gPvData.channel_cntl[0].volt_ave,
        //         &o_A_hat,
        //         &o_v_pv_hat,
        //         &o_p_pv_hat);
    }
    // Pv_Set_Pwr_Limit(2000.0f);
    // gPvData.channel_cntl[0].bus_volt_filter = Comp_DcExtract_F32_Run(&dc_extract_bus, gPvData.channel_cntl[0].bus_voltage);

    gDutyPv[0] = gPvData.channel_cntl[0].o_duty;
    gDutyPv[1] = gPvData.channel_cntl[1].o_duty;
    gDutyPv[2] = gPvData.channel_cntl[2].o_duty;
    // gDutyPv[3] = PvDutyRead(3);
    if(boost_pv.params.duty_cycle > 0.95)
        boost_pv.params.duty_cycle = 0.95;
    if(boost_pv.params.duty_cycle < 0.05)
        boost_pv.params.duty_cycle = 0.05;
    vref -= 30 * 0.00005;
    // boost_pv.params.duty_cycle = gDutyPv[0];
    // boost_pv.params.duty_cycle += 1*0.00005;
    // boost_pv.params.duty_cycle =0.5;
    // boost_pv.params.duty_cycle = 1.0 - vref / boost_pv.params.bus_voltage;
    // gPvData.channel_cntl[0].o_vref = 350;
    static float test_i = 0;
    float duty_offset = test_i * 0.000f;
    float pv_L = 1000e-6;
    float pv_f = boost_pv.params.pwm_frequency;
    float pv_I = gPvData.channel_cntl[0].curr_ave;
    if(pv_I < 0.0f)
        pv_I = 0.0f;
    float pv_Vbus = 800;
    float pv_V = gPvData.channel_cntl[0].o_vref;
    float pv_k = 2 * pv_L * pv_f * pv_I;
    float pv_d = boost_pv.params.duty_cycle;
    float l_est = gPvData.channel_cntl[0].volt_inst * pv_d * pv_d * pv_Vbus
        / (2 * pv_f * gPvData.channel_cntl[0].curr_inst)
        / (pv_Vbus - gPvData.channel_cntl[0].volt_inst);


        // if(l_est - pv_L_est > 0.0001f)
        //     l_est = pv_L_est + 0.0001f;
        // if(l_est - pv_L_est < -0.0001f)
        //     l_est = pv_L_est - 0.0001f;
    pv_L_est = pv_L_est * 0.9999f + l_est * 0.0001f;
    if(pv_V <= 10)
        pv_V = 10.0f;

    float v_ent_ccm = (1 - pv_d) * pv_Vbus;
    float v_ent_dcm = pv_k * pv_Vbus
        / (pv_d * pv_d * pv_Vbus + pv_k);

    float e_ccm = fabsf(v_ent_ccm - gPvData.channel_cntl[0].volt_ave);
    float e_dcm = fabsf(v_ent_dcm - gPvData.channel_cntl[0].volt_ave);
    // if(e_dcm < 0.01f)
    //     e_dcm = 0.01f;
    // if(e_ccm < 0.01f)
    //     e_ccm = 0.01f;

    ccm_k_v = e_dcm / (e_ccm + e_dcm);
    ccm_k_i = 2 * pv_L * pv_f * pv_I / (1 - pv_d) / pv_d / pv_Vbus;



    /* 在线更新 Voc 估计（利用低电流工况下的电压测量值） */
    // PVObserver_UpdateVoc(&pv_observer,
    //     gPvData.channel_cntl[0].volt_inst,
    //     gPvData.channel_cntl[0].curr_inst);

/* 在线估计 Boost 电感（DCM 工况下用 V_meas 反算） */
// PVObserver_UpdateInductance(&pv_observer,
//                             gPvData.channel_cntl[0].volt_inst,
//                             gPvData.channel_cntl[0].curr_inst,
//                             pv_Vbus, pv_d);

// ccm_k = k * 0.001f + ccm_k * 0.999f;
// ccm_k = k > 0.9f;
    if(ccm_k_v < 0.3) {
        testglag = 1;
    }
    /* α̂ 平滑已在观测器内部完成，直接使用 */
    ccm_k = o_A_hat;
    if(ccm_k > 1)
        ccm_k = 1;
    if(ccm_k < 0)
        ccm_k = 0;

    float duty_dcm = sqrtf(pv_k * (pv_Vbus - pv_V) / (pv_V * pv_Vbus));
    float duty_ccm = 1 - pv_V / pv_Vbus;
    pv_d = ccm_k * duty_ccm + (1 - ccm_k) * duty_dcm;
    // pv_d = ccm_k > 0.5f ? duty_ccm : duty_dcm;
    // pv_d = duty_ccm;

    /* D 下限限制：基于在线 Voc 估计，防止 D 进入 Boost 无法控制 PV 电压的区域 */
    // {
    //     float d_min_voc = 1.0f - pv_observer.Voc_estimate / pv_Vbus;
    //     if (d_min_voc < 0.05f) d_min_voc = 0.05f;
    //     if (d_min_voc > 0.30f) d_min_voc = 0.30f;
    //     if (pv_d < d_min_voc && pv_observer.model_validity < 0.7f) {
    //         pv_d = d_min_voc;
    //     }
    // }

    /* 模型有效时才执行 Newton-Raphson 精修；模型无效时插值结果已足够 */
    // if (pv_observer.model_validity > PV_OBS_MODEL_INVALID_THRESHOLD) {
    //     for(int i = 0; i < 1; i++) {
    //         v_ent_ccm = (1 - pv_d) * pv_Vbus;
    //         v_ent_dcm = pv_k * pv_Vbus / (pv_d * pv_d * pv_Vbus + pv_k);
    //         float F = ccm_k * v_ent_ccm + (1 - ccm_k) * v_ent_dcm - pv_V;
    //         float dF = -ccm_k * pv_Vbus - 2 * (1 - ccm_k) * pv_k * pv_Vbus * pv_Vbus * pv_d
    //             / ((pv_d * pv_d * pv_Vbus + pv_k) * (pv_d * pv_d * pv_Vbus + pv_k));
    //         if(gPvData.channel_cntl[0].o_valid == 1)
    //             pv_d = pv_d - F / dF;
    //         else
    //             pv_d = 0.05f;
    //     }
    // }

    v_ent = v_ent_dcm;

    // float  k = 2 * pv_L * pv_f * pv_I / (1 - pv_d) / pv_d / pv_Vbus;
    // ccm_k = k > 0.9f;
    // ccm_k = 0.3;
    // if(gPvData.channel_cntl[0].o_valid == 1) {
        //     // test_i -= (gPvData.channel_cntl[0].volt_inst - gPvData.channel_cntl[0].o_vref) * 0.00005f;
        //     // boost_pv.params.duty_cycle = pv_d;
        //     boost_pv.params.duty_cycle = pv_d;
        // } else
        //     boost_pv.params.duty_cycle = 0.05f;
        // if(boost_pv.params.duty_cycle > 0.98)
        //     boost_pv.params.duty_cycle = 0.98;
        // if(boost_pv.params.duty_cycle < 0.05)
        //     boost_pv.params.duty_cycle = 0.05;

        // SimPV_SetDutyCycle(&pv_sim[0], gDutyPv[0]);
        // SimPV_SetDutyCycle(&pv_sim[1], gDutyPv[1]);
        // SimPV_SetDutyCycle(&pv_sim[2], gDutyPv[2]);
        // SimPV_SetDutyCycle(&pv_sim[3], gDutyPv[3]);

    boost_pv.params.duty_cycle = gPvData.channel_cntl[0].o_duty;
// Comp_Diff_Execute(&diff_pv_v, vol);
// Comp_Diff_Execute(&diff_pv_power, power);

}
float s_buf_x[128];
float s_buf_y[128];

void thread_func20k()
{
    int isRuned_1 = 1;
    int isRuned_2 = 1;
    while(1) {
        volatile int run_count_period = run_count % (int)(REALTIME_FREQ / CNTL_LOOP_FREQ);
        if(run_count_period < (int)(REALTIME_FREQ / CNTL_LOOP_FREQ / 4)) {
            if(!isRuned_1) {

                isRuned_1 = 1;
                // duty+=0.000001*(err);
                sim_time += CNTL_LOOP_TIME;
                cla_func();
                cpu_func();
            }
        } else {
            isRuned_1 = 0;
        }
        if(run_count_period > (int)(REALTIME_FREQ / CNTL_LOOP_FREQ / 4 * 3)) {
            if(isRuned_2)
                continue;
            isRuned_2 = 1;
            // duty+=0.000001*(err);
            // sim_time += 0.00005f;
        } else {
            isRuned_2 = 0;
        }
        // sched_yield();
    }
}

void* busywait_timer_thread20k(void* arg) {

    thread_func20k();

    return NULL;
}

int setup_real_time_thread() {

    Inv3Ph_Init();
    Pv_Init();
    // PVObserver_Init(&pv_observer, 1000e-6, 0.1f);
    // sleep(1);
    // cla_func();
    // cpu_func();
    gPvCfg.en_run = 1;
    Comp_NoiseVar_F32_Init(&noise_var_vol, 2000, 0.01f, 1);
    Comp_NoiseVar_F32_Init(&noise_var_curr, 2000, 0.01f, 1);
    Comp_NoiseVar_F32_Init(&noise_var_pwr0, 2000, 0.01f, 2);
    Comp_NoiseVar_F32_Init(&noise_var_pwr1, 2000, 0.01f, 2);
    Comp_NoiseVar_F32_Init(&noise_var_pwr2, 2000, 0.01f, 2);
    // Gcc_config.buf_len = 128;
    // Gcc_config.max_lag = 5;
    // Gcc_config.corr_threshold = 0.3f;

    // Comp_GCC_Init(&Gcc_handle, &Gcc_config, s_buf_x, s_buf_y);
    Comp_Rms_F32_Init(&rms, 2000.0f, 0.0f, 40.0f, 60.0f, 1.0f);

    // 启动忙等待定时器线程
    busywait_running = 1;
    if(pthread_create(&busywait_thread_id, NULL, busywait_timer_thread, NULL) != 0) {
        perror("pthread_create failed");
        busywait_running = 0;
        return -1;
    }

    // if(pthread_create(&busywait_thread_id20k, NULL, busywait_timer_thread20k, NULL) != 0) {
    //     perror("pthread_create failed");
    //     busywait_running = 0;
    //     return -1;
    // }

    return 0;
}

