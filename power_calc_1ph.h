#ifndef POWER_CALC_1PH_H
#define POWER_CALC_1PH_H

/**
 * @file power_calc_1ph.h
 * @brief 单相功率计算模块
 *
 * 使用二阶广义积分器（SOGI）分别对电压和电流生成同相分量（alpha）
 * 和正交分量（beta），再由瞬时功率理论计算有功功率和无功功率。
 *
 * 算法原理（p-q 理论单相扩展）：
 *   SOGI 微分方程：
 *     dv_alpha/dt = wn * v_beta + k * wn * (x - v_alpha)
 *     dv_beta/dt  = -wn * v_alpha
 *
 *   稳态下（纯正弦，x = Vm*sin(wt)）：
 *     v_alpha = Vm * sin(wt)        （与输入同相）
 *     v_beta  = Vm * cos(wt)        （超前 90°）
 *
 *   瞬时功率：
 *     p_inst = v_alpha * i_alpha + v_beta * i_beta   —— 稳态 = Vm*Im*cos(phi) = 2P
 *     q_inst = v_alpha * i_beta  - v_beta * i_alpha  —— 稳态 = Vm*Im*sin(phi) = 2Q
 *
 *   对 p_inst / 2 和 q_inst / 2 进行 IIR 低通滤波得到 P 和 Q。
 *
 *   输出约定（IEC 60027-1）：
 *     P > 0  : 负载消耗有功功率
 *     Q > 0  : 感性负载（电流滞后电压）
 */

#include <math.h>

/** @brief SOGI 内部状态（一路信号） */
typedef struct {
    float alpha;  /**< 同相分量 */
    float beta;   /**< 正交分量 */
} Sogi1Ph_State_t;

/** @brief 单相功率计算模块结构体 */
typedef struct {
    /* ---- SOGI 公共参数 ---- */
    float k;    /**< SOGI 阻尼系数，典型值 sqrt(2) ≈ 1.414f */
    float wn;   /**< 基波角频率 (rad/s)，50 Hz 对应 2π×50 ≈ 314.16f */
    float Ts;   /**< 采样周期 (s) */

    /* ---- SOGI 状态 ---- */
    Sogi1Ph_State_t vol;  /**< 电压正交分量状态 */
    Sogi1Ph_State_t cur;  /**< 电流正交分量状态 */

    /* ---- IIR 低通滤波器系数 ---- */
    float lp_a;  /**< 低通系数 α = Ts / (Ts + τ)，τ = 1/(2π·fc) */

    /* ---- 输出 ---- */
    float P;   /**< 有功功率 (W)   */
    float Q;   /**< 无功功率 (Var) */
    float S;   /**< 视在功率 (VA)  */
    float PF;  /**< 功率因数，范围 [-1, 1]，感性时 > 0 */
} Power1Ph_t;

/**
 * @brief 初始化单相功率计算模块
 *
 * @param self       模块指针，不能为 NULL
 * @param freq_hz    基波频率 (Hz)，须 > 0
 * @param sample_hz  采样频率 (Hz)，须 > 10 * freq_hz
 * @param sogi_k     SOGI 阻尼系数，推荐 1.414f
 * @return  0: 成功
 *         -1: self 为 NULL
 *         -2: 参数不合法
 */
int Power1Ph_Init(Power1Ph_t *self, float freq_hz, float sample_hz, float sogi_k);

/**
 * @brief 单步运行功率计算，每个采样点调用一次
 *
 * @param self   模块指针
 * @param v_in   当前电压采样值 (V)
 * @param i_in   当前电流采样值 (A)
 */
void Power1Ph_Run(Power1Ph_t *self, float v_in, float i_in);

#endif /* POWER_CALC_1PH_H */
