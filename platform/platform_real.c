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
#include "../Demo_Config.h"
#include "AlgoFw/package/sim_spice/sim_inv3ph.h"
#include "AlgoFw/component/Comp_3phDecouple.h"
#include "AlgoFw/component/Comp_Fll_3ph.h"
#include "AlgoFw/package/cntl/inverter_3ph/inverter_3ph_def.h"
#include "AlgoFw/package/cntl/inverter_3ph/inverter_3ph_interface.h"
#include "AlgoFw/package/miscellaneous/gaussian_noise.h"
#include "power_calc_1ph.h"

Sim_Inv3Ph_t inv3ph_sim;
Inv3Ph_Decouple_t gDecouple_vc = { 0 };
Inv3Ph_Decouple_t gDecouple_iL1 = { 0 };
Inv3Ph_Decouple_t gDecouple_iL2 = { 0 };
Inv3Ph_Interface_t gInv3Ph_Interface = { 0 };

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

Power1Ph_t pwr_a;
Power1Ph_t pwr_b;
Power1Ph_t pwr_c;

static volatile unsigned int run_count = 0;
static pthread_t busywait_thread_id;
static pthread_t busywait_thread_id20k;
static int busywait_running = 0;
#define REALTIME_FREQ 1e6
#define REALTIME_TIME (1.0f/REALTIME_FREQ)
#define CNTL_FREQ 20000
#define CNTL_TIME (1.0f/CNTL_FREQ)

void thread_func()
{

    Sim_Inv3Ph_Params_t inv3ph_params;
    inv3ph_params.sample_time = REALTIME_TIME;        /* 采样周期 (s) */
    inv3ph_params.inductor1 = 900e-6;           /* 相电感值 (H) */
    inv3ph_params.inductor1_resistance = 0.08; /* 相电感电阻 (Ω) */
    inv3ph_params.inductor2 = 30e-6;           /* 相电感值 (H) */
    inv3ph_params.inductor2_resistance = 0.01; /* 相电感电阻 (Ω) */
    inv3ph_params.capacitor = 8e-6;          /* 相电容值 (F) */
    inv3ph_params.capacitor_esr = 0.02;      /* 相电容串联电阻 (Ω) */
    inv3ph_params.bus_voltage = 800.0;        /* 总母线初始电压 (V) */
    inv3ph_params.bus_capacitor = 4.76e-3;      /* 总母线电容 (F) */
    inv3ph_params.bus_resistance = 0.08;     /* 总母线电阻 (Ω) */
    inv3ph_params.load_resistance = 30.0;    /* 每相负载电阻 (Ω) */
    inv3ph_params.is_grid_connected = 1;      /* 是否并网模式 (0: 离网, 1: 并网) */
    inv3ph_params.duty_a = 0.0;             /* A相占空比 (-1.0-1.0) */
    inv3ph_params.duty_b = 0.0;             /* B相占空比 (-1.0-1.0) */
    inv3ph_params.duty_c = 0.0;             /* C相占空比 (-1.0-1.0) */
    inv3ph_params.dt = REALTIME_TIME;               /* 仿真时间步长 (s) */
    inv3ph_params.pwm_frequency = 27500.0;     /* PWM频率 (Hz) */
    inv3ph_params.grid_frequency = 50.0;      /* 电网频率 (Hz) */
    inv3ph_params.grid_voltage_amplitude = 325.0; /* 电网电压幅值 (V) */

    Sim_Inv3Ph_Init(&inv3ph_sim, &inv3ph_params);

    AlgoFw_Var_Un_t mean_val = F32_TO_UN(0.0f);
    AlgoFw_Var_Un_t stddev_val = F32_TO_UN(1.0f);
    AlgoFw_GaussianNoise_Init(&noise_bus_vol, mean_val, stddev_val, 666);
    AlgoFw_GaussianNoise_Init(&noise_a_vc, mean_val, stddev_val, 1);
    AlgoFw_GaussianNoise_Init(&noise_b_vc, mean_val, stddev_val, 2);
    AlgoFw_GaussianNoise_Init(&noise_c_vc, mean_val, stddev_val, 3);
    stddev_val = F32_TO_UN(0.2f);
    AlgoFw_GaussianNoise_Init(&noise_a_currL1, mean_val, stddev_val, 4);
    AlgoFw_GaussianNoise_Init(&noise_b_currL1, mean_val, stddev_val, 5);
    AlgoFw_GaussianNoise_Init(&noise_c_currL1, mean_val, stddev_val, 6);
    AlgoFw_GaussianNoise_Init(&noise_a_currL2, mean_val, stddev_val, 7);
    AlgoFw_GaussianNoise_Init(&noise_b_currL2, mean_val, stddev_val, 8);
    AlgoFw_GaussianNoise_Init(&noise_c_currL2, mean_val, stddev_val, 9);

    while(1) {

        if(++run_count > REALTIME_FREQ) {
            run_count = 0;
        }

        Sim_Inv3Ph_Step(&inv3ph_sim);

    }

}

void* busywait_timer_thread(void* arg) {

    thread_func();

    return NULL;
}

extern float Calc_theta;

void cla_func()
{

    gInv3Ph_Interface.i_bus_vol = Sim_Get_NodeVoltage(inv3ph_sim.circuit, 2) - Sim_Get_NodeVoltage(inv3ph_sim.circuit, 4) + 0 * AlgoFw_GaussianNoise_Generate_F32(&noise_bus_vol).f32;
    gInv3Ph_Interface.i_A_vol = Sim_Get_NodeVoltage(inv3ph_sim.circuit, 21) + 0 * AlgoFw_GaussianNoise_Generate_F32(&noise_a_vc).f32;
    gInv3Ph_Interface.i_B_vol = Sim_Get_NodeVoltage(inv3ph_sim.circuit, 22) + 0 * AlgoFw_GaussianNoise_Generate_F32(&noise_b_vc).f32;
    gInv3Ph_Interface.i_C_vol = Sim_Get_NodeVoltage(inv3ph_sim.circuit, 23) + 0 * AlgoFw_GaussianNoise_Generate_F32(&noise_c_vc).f32;
    gInv3Ph_Interface.i_A_currL1 = inv3ph_sim.lA1->base.current + 0 * AlgoFw_GaussianNoise_Generate_F32(&noise_a_currL1).f32;
    gInv3Ph_Interface.i_B_currL1 = inv3ph_sim.lB1->base.current + 0 * AlgoFw_GaussianNoise_Generate_F32(&noise_b_currL1).f32;
    gInv3Ph_Interface.i_C_currL1 = inv3ph_sim.lC1->base.current + 0 * AlgoFw_GaussianNoise_Generate_F32(&noise_c_currL1).f32;
    gInv3Ph_Interface.i_A_currL2 = inv3ph_sim.lA2->base.current + 0 * AlgoFw_GaussianNoise_Generate_F32(&noise_a_currL2).f32;
    gInv3Ph_Interface.i_B_currL2 = inv3ph_sim.lB2->base.current + 0 * AlgoFw_GaussianNoise_Generate_F32(&noise_b_currL2).f32;
    gInv3Ph_Interface.i_C_currL2 = inv3ph_sim.lC2->base.current + 0 * AlgoFw_GaussianNoise_Generate_F32(&noise_c_currL2).f32;
    Inv3Ph_Set_InputData(&gInv3Ph_Interface);

    Comp_3phDecouple_Run(&gDecouple_vc, inv3ph_sim.grid_theta, gInv3Ph_Data.phase_A.vol.inst,
        gInv3Ph_Data.phase_B.vol.inst,
        gInv3Ph_Data.phase_C.vol.inst);

    Comp_3phDecouple_Run(&gDecouple_iL1, inv3ph_sim.grid_theta, gInv3Ph_Data.phase_A.cur.inst,
        gInv3Ph_Data.phase_B.cur.inst,
        gInv3Ph_Data.phase_C.cur.inst);

    Comp_3phDecouple_Run(&gDecouple_iL2, inv3ph_sim.grid_theta, gInv3Ph_Data.phase_A.curL2.inst,
        gInv3Ph_Data.phase_B.curL2.inst,
        gInv3Ph_Data.phase_C.curL2.inst);

    gInv3Ph_Data.decouple_vc = gDecouple_vc.o_decouple;
    gInv3Ph_Data.decouple_iL1 = gDecouple_iL1.o_decouple;
    gInv3Ph_Data.decouple_iL2 = gDecouple_iL2.o_decouple;
    float v_alpha = gDecouple_vc.abc_to_pnz.alpha_p;
    float v_beta = gDecouple_vc.abc_to_pnz.beta_p;
    float i_alpha = gDecouple_iL2.abc_to_pnz.alpha_p;
    float i_beta = gDecouple_iL2.abc_to_pnz.beta_p;
    gInv3Ph_Data.pwr_p = (v_alpha * i_alpha + v_beta * i_beta) * 1.5f;
    gInv3Ph_Data.pwr_q = (v_alpha * i_beta - v_beta * i_alpha) * 1.5f;

    gInv3Ph_CalcData.bus_volt = gInv3Ph_Interface.i_bus_vol;
    gInv3Ph_CalcData.vc_dp = gDecouple_vc.o_decouple.dp;
    gInv3Ph_CalcData.vc_qp = gDecouple_vc.o_decouple.qp;
    gInv3Ph_CalcData.vc_zp = gDecouple_vc.o_decouple.zp;
    gInv3Ph_CalcData.iL1_dp = gDecouple_iL1.o_decouple.dp;
    gInv3Ph_CalcData.iL1_qp = gDecouple_iL1.o_decouple.qp;
    gInv3Ph_CalcData.iL2_dp = gDecouple_iL2.o_decouple.dp;
    gInv3Ph_CalcData.iL2_qp = gDecouple_iL2.o_decouple.qp;
    gInv3Ph_CalcData.vc_dn = gDecouple_vc.o_decouple.dn;
    gInv3Ph_CalcData.vc_qn = gDecouple_vc.o_decouple.qn;
    gInv3Ph_CalcData.iL1_dn = gDecouple_iL1.o_decouple.dn;
    gInv3Ph_CalcData.iL1_qn = gDecouple_iL1.o_decouple.qn;
    gInv3Ph_CalcData.iL2_dn = gDecouple_iL2.o_decouple.dn;
    gInv3Ph_CalcData.iL2_qn = gDecouple_iL2.o_decouple.qn;
    gInv3Ph_CalcData.w = 3.1415926 * 2 * 50.0f;
    gInv3Ph_CalcData.Ts = 5e-5f;
    gInv3Ph_CalcData.state = gInv3Ph_Fsm.current_state_id;
    gInv3Ph_CalcData.volt_ref = gInv3Ph_Data.loop_vol_ref;
    gInv3Ph_CalcData.theta = inv3ph_sim.grid_theta;

    Inv3Ph_Calc_Run();

}

void cpu_func()
{
    Inv3Ph_Set_EnRun(1);
    Inv3Ph_Run();
    static float theta_real;
    theta_real += 314.15926 * CNTL_TIME;
    float duty_a = gInv3Ph_CalcData.duty_A;
    float duty_b = gInv3Ph_CalcData.duty_B;
    float duty_c = gInv3Ph_CalcData.duty_C;
    // duty_a = 0.5 * sin(theta_real);
    // duty_c = 0.5 * sin(theta_real + 2.0 * 3.1415926 / 3.0);
    // duty_b = 0.5 * sin(theta_real + 4.0 * 3.1415926 / 3.0);
    inv3ph_sim.params.duty_a = duty_a;
    inv3ph_sim.params.duty_b = duty_b;
    inv3ph_sim.params.duty_c = duty_c;

    Power1Ph_Run(&pwr_a, gInv3Ph_Data.phase_A.vol.inst, gInv3Ph_Data.phase_A.cur.inst);
    Power1Ph_Run(&pwr_b, gInv3Ph_Data.phase_B.vol.inst, gInv3Ph_Data.phase_B.cur.inst);
    Power1Ph_Run(&pwr_c, gInv3Ph_Data.phase_C.vol.inst, gInv3Ph_Data.phase_C.cur.inst);
}


void thread_func20k()
{
    int isRuned_1 = 1;
    int isRuned_2 = 1;
    Inv3Ph_Init();
    Inv3Ph_Calc_Init();
    Power1Ph_Init(&pwr_a, 50.0f, CNTL_FREQ, 1.414f);
    Power1Ph_Init(&pwr_b, 50.0f, CNTL_FREQ, 1.414f);
    Power1Ph_Init(&pwr_c, 50.0f, CNTL_FREQ, 1.414f);

    gInv3Ph_CalcData.pwr_pa_ref = 0;
    gInv3Ph_CalcData.pwr_pb_ref = 0;
    gInv3Ph_CalcData.pwr_pc_ref = 0;
    gInv3Ph_CalcData.pwr_qa_ref = 0;
    gInv3Ph_CalcData.pwr_qb_ref = 0;
    gInv3Ph_CalcData.pwr_qc_ref = 0;

    while(1) {
        volatile int run_count_period = run_count % (int)(REALTIME_FREQ / 20000);
        if(run_count_period < (int)(REALTIME_FREQ / CNTL_FREQ / 4)) {
            if(!isRuned_1) {

                isRuned_1 = 1;
                cla_func();
                cpu_func();
            }
        } else {
            isRuned_1 = 0;
        }
        if(run_count_period > (int)(REALTIME_FREQ / CNTL_FREQ / 4 * 3)) {
            if(isRuned_2)
                continue;
            isRuned_2 = 1;

        } else {
            isRuned_2 = 0;
        }
    }
}

void* busywait_timer_thread20k(void* arg) {

    thread_func20k();

    return NULL;
}

int setup_real_time_thread() {

    // 启动忙等待定时器线程
    busywait_running = 1;
    if(pthread_create(&busywait_thread_id, NULL, busywait_timer_thread, NULL) != 0) {
        perror("pthread_create failed");
        busywait_running = 0;
        return -1;
    }

    if(pthread_create(&busywait_thread_id20k, NULL, busywait_timer_thread20k, NULL) != 0) {
        perror("pthread_create failed");
        busywait_running = 0;
        return -1;
    }

    return 0;
}

