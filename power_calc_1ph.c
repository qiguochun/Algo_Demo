/**
 * @file power_calc_1ph.c
 * @brief 单相功率计算模块实现
 *
 * 使用 SOGI（二阶广义积分器）+ 瞬时 p-q 理论计算单相有功/无功功率。
 *
 * 离散化方法：前向欧拉（Forward Euler）
 *   v_alpha[n+1] = v_alpha[n] + Ts * (wn * v_beta[n] + k*wn*(x[n] - v_alpha[n]))
 *   v_beta[n+1]  = v_beta[n]  + Ts * (-wn * v_alpha[n])
 *
 * 功率提取（稳态纯正弦验证）：
 *   为使 P/Q 等于真实有效值功率，对瞬时值除以 2：
 *     P = LP{ (v_alpha*i_alpha + v_beta*i_beta) / 2 }
 *     Q = LP{ (v_alpha*i_beta  - v_beta*i_alpha) / 2 }
 *
 * 低通滤波器截止频率 fc = freq_hz / 10（远低于二倍频 2*freq_hz），
 * 用于滤除谐波和非理想条件下的交流分量。
 */

#include "power_calc_1ph.h"
#include <stddef.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846f
#endif

/* ---------- 内部 SOGI 单步更新 ---------- */
static void sogi_step(float k, float wn, float Ts, float x_in,
                      Sogi1Ph_State_t *s)
{
    float d_alpha = wn * s->beta + k * wn * (x_in - s->alpha);
    float d_beta  = -wn * s->alpha;
    s->alpha += Ts * d_alpha;
    s->beta  += Ts * d_beta;
}

/* ---------- 对外接口 ---------- */

int Power1Ph_Init(Power1Ph_t *self, float freq_hz, float sample_hz, float sogi_k)
{
    if (self == NULL) {
        return -1;
    }
    if (freq_hz <= 0.0f || sample_hz <= 0.0f || sogi_k <= 0.0f) {
        return -2;
    }
    /* 建议采样频率 > 10 倍基波频率 */
    if (sample_hz < freq_hz * 10.0f) {
        return -2;
    }

    self->k  = sogi_k;
    self->wn = 2.0f * (float)M_PI * freq_hz;
    self->Ts = 1.0f / sample_hz;

    /* 低通滤波器：截止频率 fc = freq_hz / 10
     * τ = 1 / (2π·fc),  α = Ts / (Ts + τ)               */
    float fc  = freq_hz / 10.0f;
    float tau = 1.0f / (2.0f * (float)M_PI * fc);
    self->lp_a = self->Ts / (self->Ts + tau);

    /* 清零所有状态及输出 */
    self->vol.alpha = 0.0f;
    self->vol.beta  = 0.0f;
    self->cur.alpha = 0.0f;
    self->cur.beta  = 0.0f;
    self->P  = 0.0f;
    self->Q  = 0.0f;
    self->S  = 0.0f;
    self->PF = 0.0f;

    return 0;
}

void Power1Ph_Run(Power1Ph_t *self, float v_in, float i_in)
{
    /* 1. 更新电压、电流 SOGI，生成正交分量 */
    sogi_step(self->k, self->wn, self->Ts, v_in, &self->vol);
    sogi_step(self->k, self->wn, self->Ts, i_in, &self->cur);

    /* 2. 计算瞬时有功 / 无功（稳态 = Vm·Im·cos/sin(φ) = 2·P/Q） */
    float p_inst = self->vol.alpha * self->cur.alpha
                 + self->vol.beta  * self->cur.beta;

    float q_inst = self->vol.alpha * self->cur.beta
                 - self->vol.beta  * self->cur.alpha;

    /* 3. IIR 低通滤波，除以 2 还原为有效值功率 */
    float a  = self->lp_a;
    float ia = 1.0f - a;
    self->P = a * (p_inst * 0.5f) + ia * self->P;
    self->Q = a * (q_inst * 0.5f) + ia * self->Q;

    /* 4. 计算视在功率与功率因数 */
    self->S  = sqrtf(self->P * self->P + self->Q * self->Q);
    self->PF = (self->S > 1e-6f) ? (self->P / self->S) : 0.0f;
}
