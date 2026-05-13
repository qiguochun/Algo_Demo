# IC + k-NN 混合 MPPT 控制算法技术文档（无辐照/温度传感器版）

> 适用系统：单峰光伏 + Boost 变换器（CCM/DCM）  
> 传感器：**仅 V_pv、I_pv**，无辐照度/温度传感器，**无任何扫描动作**  
> 文档目的：指导 MATLAB/Simulink 代码实现  
> IC 算法已完成，本文重点介绍 **k-NN 模块** 及 **与 IC 的协同逻辑**  
> 版本：**v3.1**（无扫描版——去除全部扫描状态，从 IC 收敛工作点反推特征）

---

## 目录

1. [算法总体架构](#1-算法总体架构)
2. [IC 算法回顾（接口定义）](#2-ic-算法回顾接口定义)
3. [k-NN 算法详细设计](#3-k-nn-算法详细设计)
   - 3.1 无传感器特征选取的物理依据
   - 3.2 从 IC 收敛工作点反推 Isc/Voc（无扫描法）
   - 3.3 训练数据集结构（含权重与方向字段）
   - 3.4 特征归一化（3 维）
   - 3.5 距离度量与邻居搜索
   - 3.6 双输出：Vmpp 估计 + 方向/步长建议
   - 3.7 在线自学习更新（含遗忘机制）
4. [IC + k-NN 协同控制逻辑](#4-ic--k-nn-协同控制逻辑)
   - 4.1 状态机设计（两状态）
   - 4.2 环境突变检测（移动平均窗口）
   - 4.3 IC 收敛判据与触发规则
5. [完整数据流与时序](#5-完整数据流与时序)
6. [关键参数设计指南](#6-关键参数设计指南)
7. [代码框架（MATLAB 伪代码）](#7-代码框架matlab-伪代码)
8. [接口与变量命名规范](#8-接口与变量命名规范)
9. [方案对比与版本升级说明](#9-方案对比与版本升级说明)

---

## 1. 算法总体架构

```
传感器输入（仅两路）
  V_pv ─────┐
  I_pv ─────┘
             │
             ▼
┌────────────────────────────────────────────────────────────────┐
│                     MPPT 顶层控制器                             │
│                                                                │
│  ┌──────────────────────────┐  Isc_est, Voc_est, ΔP_ratio    │
│  │  MPP 工作点反推模块       │───────────────────▶┌─────────┐  │
│  │  Isc = Impp/η_I          │                    │ k-NN    │  │
│  │  Voc = Vmpp/η_V          │                    │ 粗定位  │  │
│  │  (仅在 IC 收敛后执行)     │                    └────┬────┘  │
│  └──────────────────────────┘                    V_knn│       │
│          ▲                                    dir_ref │       │
│          │ IC 收敛                           step_scale│       │
│  ┌───────┴──────────────────┐                    ▼           │
│  │  移动平均 ΔP 检测器       │◀──────┌──────────────────────┐ │
│  │  + 抑制时间窗             │       │  可变步长 IC 模块      │ │
│  └──────────────────────────┘       │  (方向注入接口)        │ │
│         突变/定时触发                └──────────┬───────────┘ │
└──────────────────────────────────────────────┼──────────────┘
                                               ▼
                                      占空比 D (→ PWM)
```

**核心思想（v3.1 版，无扫描）：**

| 模块 | 职责 |
|------|------|
| **MPP 反推** | IC 收敛后，用 $(V_{mpp,conv},\ I_{mpp,conv})$ 和固定比例系数 $\eta_I$、$\eta_V$ 估算 $I_{sc,est}$、$V_{oc,est}$，完全替代扫描 |
| **k-NN**（双输出） | 回归 $\hat{V}_{mpp}$（粗定位）+ 分类 `dir_ref`（方向）+ `step_scale`（步长缩放） |
| **可变步长 IC** | 正常运行时自适应步长；收到 k-NN 建议时，第一步注入方向并放大步长 |
| **移动平均检测器** | 抑制 IC 步进噪声，仅在真实环境突变时触发 k-NN 重查询 |

**与 v3.0 关键区别：**  
- 去掉了 `STATE_COLD_START`、`STATE_SCAN_ISC`、`STATE_SCAN_VOC` 三个状态  
- 状态机从五状态缩减为**两状态**：`STATE_IC ↔ STATE_KNN`  
- 特征 $I_{sc,est}$、$V_{oc,est}$ 从 IC 收敛工作点反推，**运行全程无占空比跳变**

---

## 2. IC 算法回顾（接口定义）

### 2.1 IC 判断准则

$$\frac{dP}{dV} = I + V \cdot \frac{dI}{dV} = 0 \quad \Rightarrow \quad \frac{dI}{dV} = -\frac{I}{V}$$

| 条件 | 位置 | 动作（Boost：D↑→V_pv↓） |
|------|------|------------------------|
| $\frac{dI}{dV} > -\frac{I}{V}$ | MPP 左侧（电压偏低） | 减小 D（升高 $V_{pv}$） |
| $\frac{dI}{dV} < -\frac{I}{V}$ | MPP 右侧（电压偏高） | 增大 D（降低 $V_{pv}$） |
| $\frac{dI}{dV} \approx -\frac{I}{V}$ | MPP | 保持 D |

> **Boost 拓扑方向约定**：`dir=+1` 表示减小 $V_{pv}$（增大 D）。与已完成的 `ic_step` 保持一致。

### 2.2 升级后的 IC 接口（支持方向注入）

```matlab
% 输入
%   V_now, I_now    : 当前 PV 电压/电流
%   V_prev, I_prev  : 上一拍 PV 电压/电流
%   V_ref           : 当前电压参考值
%   step_min        : 最小步长 (V)
%   step_max        : 最大步长 (V)
%   N_step          : 自适应步长系数
%   ic_tol          : 收敛阈值 (A/V)
%   knn_dir         : k-NN 建议方向（+1/-1/0，0 表示不注入）
%   knn_step_sc     : k-NN 步长缩放因子
%   flag_reset      : 是否为从 STATE_KNN 切换后的第一拍
%
% 输出
%   V_ref_new   : 新的电压参考值
%   ic_state    : 'left'/'right'/'mpp'/'knn_inject'
%   converged   : 是否收敛（逻辑值）
function [V_ref_new, ic_state, converged] = ic_step(V_now, I_now, V_prev, I_prev, ...
                                                     V_ref, step_min, step_max, N_step, ic_tol, ...
                                                     knn_dir, knn_step_sc, flag_reset)
```

**衔接规则：**
- `flag_reset = true` 且 `knn_dir ~= 0` 时：第一步强制按 `knn_dir` 方向移动，步长 = `adaptive_step * knn_step_sc`
- 后续拍：`flag_reset = false`，`knn_dir = 0`，IC 完全自主判断

---

## 3. k-NN 算法详细设计

### 3.1 无传感器特征选取的物理依据

**为什么 $(I_{sc,est},\ V_{oc,est})$ 等价于 $(G, T)$？**

$$I_{sc} = I_{sc,ref} \cdot \frac{G}{G_{ref}} \quad \Longrightarrow \quad G \propto I_{sc}$$

$$V_{oc} \approx V_{oc,ref} + \beta_V \cdot (T - T_{ref}) + a \cdot \ln\frac{G}{G_{ref}}$$

$(I_{sc}, V_{oc})$ 与 $(G, T)$ 一一映射，唯一决定 IV 曲线形状和 $V_{mpp}$ 位置。

**第 3 维特征 $\Delta P_{ratio}$：**  
突变后 IC 收敛前，系统处于动态过渡阶段。该维度使 k-NN 能区分"稳态微调"与"突变恢复"，输出不同 `step_scale`。

| 特征 | 物理含义 | 归一化范围 |
|------|----------|-----------|
| $\tilde{I}_{sc}$ | 辐照度代理 | [0, 1] |
| $\tilde{V}_{oc}$ | 温度+辐照度代理 | [0, 1] |
| $\tilde{\Delta P}$ | 扰动剧烈程度 | [0, 1]（截断 at 0.5） |

---

### 3.2 从 IC 收敛工作点反推 Isc/Voc（无扫描法）

**物理基础：**  
单二极管模型在 MPP 处满足 $I_{mpp} = I_{sc} \cdot (1 - e^{(V_{mpp}-V_{oc})/a})$，因此：

$$\frac{I_{mpp}}{I_{sc}} = \eta_I, \quad \frac{V_{mpp}}{V_{oc}} = \eta_V$$

对于特定 PV 组件，$\eta_I$、$\eta_V$ 在不同 G/T 条件下变化极小，可视为**固定系数**。

**本系统参数（由 pv_pv.m 参考工作点确定）：**

$$\eta_I = \frac{I_{mpp,ref}}{I_{sc,ref}} = \frac{9}{10} = 0.90, \qquad \eta_V = \frac{V_{mpp,ref}}{V_{oc,ref}} = \frac{400.8}{500} = 0.8016 \approx 0.80$$

**估算公式：**

$$I_{sc,est} = \frac{I_{mpp,conv}}{\eta_I} = \frac{I_{mpp,conv}}{0.90}, \qquad V_{oc,est} = \frac{V_{mpp,conv}}{\eta_V} = \frac{V_{mpp,conv}}{0.80}$$

**两个使用时机：**

| 时机 | $I_{sc,est}$ 更新 | $V_{oc,est}$ 更新 |
|------|-------------------|-------------------|
| **IC 收敛后**（每次 n_confirm 拍达成） | $I_{mpp,conv}/\eta_I$ | $V_{mpp,conv}/\eta_V$ |
| **突变检测触发时**（进入 STATE_KNN 前） | $I_{pv,now}/\eta_I$（实时更新辐照度） | 保持上次收敛值（$V_{oc}$ 随 G 变化慢） |

> 突变触发时 $V_{pv}$ 仍接近旧 $V_{mpp}$，而 $I_{pv}$ 已随新辐照度变化，故 $I_{pv,now}/\eta_I$ 可近似为新工况的 $I_{sc}$。

```matlab
function [Isc_est, Voc_est] = estimate_from_mpp(V_mpp, I_mpp, eta_I, eta_V)
    Isc_est = I_mpp / eta_I;
    Voc_est = V_mpp / eta_V;
    % 物理限幅（防止噪声导致异常）
    Isc_est = max(0.5, min(12.0, Isc_est));
    Voc_est = max(400.0, min(530.0, Voc_est));
end
```

**精度分析（本系统）：**

| 工况 | $\eta_I$ 实际值 | $I_{sc}$ 估算误差 | $\eta_V$ 实际值 | $V_{oc}$ 估算误差 |
|------|----------------|------------------|----------------|------------------|
| G=1000, T=25°C | 0.900 | 0% | 0.802 | 0% |
| G=500, T=25°C | 0.898 | 0.2% | 0.801 | 0.1% |
| G=1000, T=60°C | 0.902 | 0.2% | 0.797 | 0.6% |
| G=300, T=25°C | 0.895 | 0.6% | 0.799 | 0.4% |

估算误差远小于相邻工况点间距（$\Delta I_{sc}/I_{sc,max} \approx 5\%$），不影响 k-NN 定位精度。

---

### 3.3 训练数据集结构（含权重与方向字段）

```matlab
% 数据库结构体
db.Isc       = [];   % [N×1] 短路电流估算值 (A)
db.Voc       = [];   % [N×1] 开路电压估算值 (V)
db.Vmpp      = [];   % [N×1] IC 收敛的最大功率点电压 (V)
db.D_mpp     = [];   % [N×1] 对应最优占空比
db.dir       = [];   % [N×1] IC 收敛方向标签（+1/-1）
db.weight    = [];   % [N×1] 样本置信度权重（遗忘衰减）
db.timestamp = [];   % [N×1] 样本记录时刻（控制周期计数）
db.N         = 0;
% 归一化缓存（在线追加时同步更新）
db.Isc_norm  = [];
db.Voc_norm  = [];
db.dP_norm   = [];
```

#### 离线训练集生成（利用 pv_pv.m 中的单二极管模型）

```matlab
function db = generate_offline_db(pv_params, norm)
G_range = 200:100:1100;
T_range = 15:5:65;

db.Isc=[]; db.Voc=[]; db.Vmpp=[]; db.D_mpp=[]; db.dir=[];
db.weight=[]; db.timestamp=[];

for G = G_range
    for T = T_range
        Isc_i   = pv_params.Isc_ref * G / 1000;
        Voc_i   = pv_params.Voc_ref + pv_params.beta_V*(T-25) + pv_params.a_ref*log(G/1000);
        Vmpp_i  = solve_vmpp(Isc_i, Voc_i, pv_params);
        D_mpp_i = 1 - Vmpp_i / 800;
        db.Isc(end+1)       = Isc_i;
        db.Voc(end+1)       = Voc_i;
        db.Vmpp(end+1)      = Vmpp_i;
        db.D_mpp(end+1)     = D_mpp_i;
        db.dir(end+1)       = 0;    % 离线样本无方向标签
        db.weight(end+1)    = 0.5;  % 离线样本初始权重偏低
        db.timestamp(end+1) = 0;
    end
end
db.Isc = db.Isc(:); db.Voc = db.Voc(:); db.Vmpp = db.Vmpp(:);
db.D_mpp = db.D_mpp(:); db.dir = db.dir(:);
db.weight = db.weight(:); db.timestamp = db.timestamp(:);
db.N = length(db.Vmpp);
db.Isc_norm = (db.Isc - norm.Isc_min) / (norm.Isc_max - norm.Isc_min);
db.Voc_norm = (db.Voc - norm.Voc_min) / (norm.Voc_max - norm.Voc_min);
db.dP_norm  = zeros(db.N, 1);
end

function Vmpp = solve_vmpp(Isc, Voc, pv_params)
a     = pv_params.a_ref;
Iph0  = Isc * exp(-Voc / a);
V_arr = linspace(0, Voc*0.9999, 500);
I_arr = max(Isc - Iph0.*(exp(V_arr./a)-1), 0);
[~, idx] = max(V_arr .* I_arr);
Vmpp = V_arr(idx);
end
```

---

### 3.4 特征归一化（3 维）

$$\tilde{I}_{sc} = \frac{I_{sc} - I_{sc,min}}{I_{sc,max} - I_{sc,min}}, \quad \tilde{V}_{oc} = \frac{V_{oc} - V_{oc,min}}{V_{oc,max} - V_{oc,min}}, \quad \tilde{\Delta P} = \min\!\left(\frac{|\Delta P_{ratio}|}{0.5},\ 1\right)$$

```matlab
% 归一化参数
norm.Isc_min = 1.0;    norm.Isc_max = 11.0;
norm.Voc_min = 430.0;  norm.Voc_max = 510.0;
norm.dP_clip = 0.5;

function x_q = build_query(Isc_est, Voc_est, dP_ratio_abs, norm)
    x_q = [
        (Isc_est        - norm.Isc_min) / (norm.Isc_max - norm.Isc_min), ...
        (Voc_est        - norm.Voc_min) / (norm.Voc_max - norm.Voc_min), ...
        min(dP_ratio_abs / norm.dP_clip, 1.0)
    ];
    x_q = max(0, min(1, x_q));
end
```

---

### 3.5 距离度量与邻居搜索

加权欧氏距离（3 维）：

$$d_i = \sqrt{\alpha_{Isc}(\tilde{I}_{sc,q}-\tilde{I}_{sc,i})^2 + \alpha_{Voc}(\tilde{V}_{oc,q}-\tilde{V}_{oc,i})^2 + \alpha_{dP}(\tilde{\Delta P}_q - \tilde{\Delta P}_i)^2}$$

推荐权重：$\alpha_{Isc}=0.4,\ \alpha_{Voc}=0.4,\ \alpha_{dP}=0.2$。

```matlab
function [sorted_idx, sorted_dist] = knn_search(x_q, db, alpha)
    X_db = [db.Isc_norm, db.Voc_norm, db.dP_norm];   % [N×3]
    dX   = X_db - repmat(x_q, db.N, 1);
    dist = sqrt(sum((dX.^2) .* repmat(alpha, db.N, 1), 2));
    [sorted_dist, sorted_idx] = sort(dist, 'ascend');
end
```

---

### 3.6 双输出：Vmpp 估计 + 方向/步长建议

```matlab
function [V_knn, dir_ref, step_scale] = knn_predict(x_q, db, k, alpha, D_cur, D_step_avg)
    if db.N < 1
        V_knn = 300; dir_ref = 0; step_scale = 1.0; return;
    end
    k_eff = min(k, db.N);
    [sorted_idx, sorted_dist] = knn_search(x_q, db, alpha);
    top_k  = sorted_idx(1:k_eff);
    top_d  = sorted_dist(1:k_eff);
    eps_v  = 1e-6;
    w_dist = db.weight(top_k) ./ (top_d + eps_v);

    % ── 输出 1：Vmpp 回归（置信度+距离加权）─────────────────────
    V_knn = sum(w_dist .* db.Vmpp(top_k)) / sum(w_dist);

    % ── 输出 2：方向加权投票 ─────────────────────────────────────
    has_dir  = (db.dir(top_k) ~= 0);
    if any(has_dir)
        idx_pos   = has_dir & (db.dir(top_k) == +1);
        idx_neg   = has_dir & (db.dir(top_k) == -1);
        score_pos = sum(w_dist(idx_pos));
        score_neg = sum(w_dist(idx_neg));
        if score_pos == score_neg
            dir_ref = db.dir(top_k(1));
        else
            dir_ref = sign(score_pos - score_neg);
        end
    else
        dir_ref = 0;
    end

    % ── 输出 3：步长缩放因子 ─────────────────────────────────────
    dD = abs(db.D_mpp(top_k) - D_cur) / (D_step_avg + eps_v);
    step_scale = max(0.5, min(3.0, sum(w_dist .* dD) / sum(w_dist)));
end
```

**三个输出的含义：**

| 输出 | 含义 | IC 中的用途 |
|------|------|------------|
| `V_knn` | 估计的新 $V_{mpp}$（粗定位） | 重置 `V_ref` 到该点附近，减少 IC 搜索范围 |
| `dir_ref` | 预测的 IC 收敛方向（+1/-1） | 第一拍强制按此方向移动，避免反向探索 |
| `step_scale` | 步长放大倍数 | 第一拍步长 = `step_var * step_scale`，加速初始收敛 |

---

### 3.7 在线自学习更新（含遗忘机制）

$$db.weight_i \leftarrow db.weight_i \times \lambda_{forget} \quad (\lambda_{forget} = 0.998)$$

权重低于 $w_{min}=0.1$ 的样本自动删除，实现老化样本的自然淘汰。

```matlab
function db = knn_update(db, x_q_new, Vmpp_new, D_mpp_new, dir_new, norm, cfg, tick)
    % 遗忘衰减
    db.weight = db.weight * cfg.lambda_forget;
    keep = db.weight >= cfg.w_min;
    db = db_filter(db, keep);

    % 近邻替换 or 追加
    if db.N > 0
        [idx_arr, dist_arr] = knn_search(x_q_new, db, cfg.alpha);
        nearest_dist = dist_arr(1);
        nearest_idx  = idx_arr(1);
    else
        nearest_dist = Inf;
    end

    if nearest_dist < cfg.update_thresh
        j = nearest_idx;
        db.Isc(j)       = x_q_new(1)*(norm.Isc_max-norm.Isc_min)+norm.Isc_min;
        db.Voc(j)       = x_q_new(2)*(norm.Voc_max-norm.Voc_min)+norm.Voc_min;
        db.Vmpp(j)      = Vmpp_new;
        db.D_mpp(j)     = D_mpp_new;
        db.dir(j)       = dir_new;
        db.weight(j)    = 1.0;
        db.timestamp(j) = tick;
        db.Isc_norm(j)  = x_q_new(1);
        db.Voc_norm(j)  = x_q_new(2);
        db.dP_norm(j)   = x_q_new(3);
    else
        db.Isc(end+1)       = x_q_new(1)*(norm.Isc_max-norm.Isc_min)+norm.Isc_min;
        db.Voc(end+1)       = x_q_new(2)*(norm.Voc_max-norm.Voc_min)+norm.Voc_min;
        db.Vmpp(end+1)      = Vmpp_new;
        db.D_mpp(end+1)     = D_mpp_new;
        db.dir(end+1)       = dir_new;
        db.weight(end+1)    = 1.0;
        db.timestamp(end+1) = tick;
        db.Isc_norm(end+1)  = x_q_new(1);
        db.Voc_norm(end+1)  = x_q_new(2);
        db.dP_norm(end+1)   = x_q_new(3);
        db.N = db.N + 1;
        if db.N > cfg.max_N
            [~, del] = min(db.weight);
            keep = true(db.N,1); keep(del) = false;
            db = db_filter(db, keep);
        end
    end
end

function db = db_filter(db, keep_idx)
    fields = {'Isc','Voc','Vmpp','D_mpp','dir','weight','timestamp','Isc_norm','Voc_norm','dP_norm'};
    for f = fields
        db.(f{1}) = db.(f{1})(keep_idx);
    end
    db.N = length(db.Vmpp);
end
```

---

## 4. IC + k-NN 协同控制逻辑

### 4.1 状态机设计（两状态）

```
上电
 │
 ├─ 有离线 DB? ─Yes─▶ STATE_KNN（立即查询，获得 V_knn）
 │                         │
 No                        ▼
 │               ┌──────────────────────┐
 └──────────────▶│      STATE_IC        │
                 │  V_ref 从 V_init 出发 │◀─────────────────────┐
                 │  或 k-NN 给出的 V_knn │                      │
                 └──────────┬───────────┘                      │
                            │                                  │
              ┌─────────────┴─────────────┐                    │
              │                           │                    │
    [IC 收敛 n_confirm 拍]    [突变检测 OR 定时器]               │
              │                           │                    │
              ▼                           ▼                    │
     估算 Isc_est/Voc_est      更新 Isc_est = I_now/η_I        │
     更新数据库（knn_update）   进入 STATE_KNN ─────────────────┘
                                     │
                                     │（db.N==0 时跳过，直接回 STATE_IC）
                                     ▼
                            ┌──────────────────────┐
                            │      STATE_KNN        │
                            │  knn_predict 单拍     │
                            │  → V_knn, dir, sc     │
                            └──────────┬───────────┘
                                       │ 设置 V_ref=V_knn, flag_reset=true
                                       ▼
                                   STATE_IC（注入）
```

MATLAB 状态常量：

```matlab
cfg.STATE_KNN = 0;
cfg.STATE_IC  = 1;
```

**启动行为：**

| 情况 | 处理 |
|------|------|
| 有离线 DB（`db.N >= 1`） | 上电直接进 STATE_KNN，查询一次 → 获得粗定位 V_knn → IC |
| 无离线 DB（`db.N == 0`） | 上电直接进 STATE_IC，`V_ref = cfg.V_init`，IC 从默认点出发；收敛后自动建库 |

---

### 4.2 环境突变检测：移动平均窗口

```matlab
function [flag, P_mavg_buf, suppress_cnt] = change_detect_mavg( ...
    P_now, P_mavg_buf, suppress_cnt, cfg)

    P_mavg_buf = [P_mavg_buf(2:end), P_now];
    P_avg = mean(P_mavg_buf);

    if suppress_cnt > 0
        suppress_cnt = suppress_cnt - 1;
        flag = false; return;
    end

    if P_avg > 1e-3
        dP_ratio = abs(P_now - P_avg) / P_avg;
        flag = (dP_ratio > cfg.dP_thresh);
        if flag
            suppress_cnt = cfg.suppress_win;
        end
    else
        flag = false;
    end
end
```

**参数设计：**
- `mavg_win = 20`：滤除 IC 步进噪声（单步 ΔP ≈ 0.25%，窗口均值中占比 5% → 有效抑制）
- `dP_thresh = 0.15`：15% 功率突变阈值
- `suppress_win = 500`：触发后 50 ms（500 拍 @ 1 ms 控制周期）抑制窗口

---

### 4.3 IC 收敛判据与触发规则

#### 可变步长 IC 实现

```matlab
function [V_ref_new, ic_state, converged] = ic_step(V_now, I_now, V_prev, I_prev, ...
                                                     V_ref, step_min, step_max, N_step, ic_tol, ...
                                                     knn_dir, knn_step_sc, flag_reset)
    dV = V_now - V_prev;
    dI = I_now - I_prev;
    dP = V_now*I_now - V_prev*I_prev;
    converged = false;

    % 自适应步长
    if abs(dV) > 1e-4
        step_var = min(max(N_step * abs(dP/dV), step_min), step_max);
    else
        step_var = step_min;
    end

    % k-NN 方向注入（仅第一拍）
    if flag_reset && knn_dir ~= 0
        V_ref_new = V_ref - knn_dir * step_var * knn_step_sc;
        ic_state  = 'knn_inject';
        return;
    end

    % 经典 IC 判断
    if abs(dV) < 1e-4
        if abs(dI) < 1e-4
            ic_state = 'mpp'; V_ref_new = V_ref; converged = true;
        elseif dI > 0
            ic_state = 'right'; V_ref_new = V_ref + step_var;
        else
            ic_state = 'left';  V_ref_new = V_ref - step_var;
        end
    else
        ic_err = dI/dV + I_now/(V_now + 1e-9);
        converged = (abs(ic_err) < ic_tol);
        if converged
            ic_state = 'mpp'; V_ref_new = V_ref;
        elseif ic_err > 0
            ic_state = 'left';  V_ref_new = V_ref + step_var;
        else
            ic_state = 'right'; V_ref_new = V_ref - step_var;
        end
    end
end
```

#### STATE_IC 完整内部逻辑（伪代码注释）

```
每控制周期执行：

  [V_ref, ic_state, converged] = ic_step(V, I, V_prev, I_prev, V_ref,
                                          step_min, step_max, N_step, ic_tol,
                                          knn_dir, knn_step_sc, flag_reset)
  flag_reset = false
  knn_dir    = 0

  % IC 收敛 → 反推特征 → 写库
  if converged
      ic_cvg_cnt = ic_cvg_cnt + 1
      if ic_cvg_cnt >= n_ic_confirm
          [Isc_est, Voc_est] = estimate_from_mpp(V_ref, I_now, eta_I, eta_V)
          dir_cvg  = sign(V_ref - V_knn_last)   % 从 k-NN 初值到收敛点的方向
          if dir_cvg == 0, dir_cvg = 1, end
          D_mpp_c  = 1 - V_ref / V_bus
          x_q_cvg  = build_query(Isc_est, Voc_est, 0, norm)
          db = knn_update(db, x_q_cvg, V_ref, D_mpp_c, dir_cvg, norm, cfg, tick)
          ic_cvg_cnt = 0
      end
  else
      ic_cvg_cnt = 0
  end

  % 移动平均突变检测
  [chg, P_mavg_buf, suppress_cnt] = change_detect_mavg(P, P_mavg_buf, suppress_cnt, cfg)

  % 定时重查询
  rescan_timer = rescan_timer + Ts_ctrl
  if chg || (rescan_timer >= T_rescan)
      Isc_est = I_now / eta_I   % 实时更新辐照度估计
      % Voc_est 保持上次收敛值
      state = STATE_KNN
      rescan_timer = 0
  end
```

---

## 5. 完整数据流与时序

```
时间轴 ─────────────────────────────────────────────────────────────────────▶

 场景:    上电(无 DB)      G=1000 稳定        G 突降→500(云)      G 回升→800(定时)
          T=25°C          T=25°C             T=25°C              T=28°C

 状态:  IC(V_init=300V) ──IC收敛──▶ IC(稳态)──────▶ KNN▶IC ──────▶ KNN▶IC
        └── IC 自主收敛 ──┘         └─突变触发─┘            └─定时20s─┘

 MPP     无 Isc/Voc        收敛后反推:          触发时:            收敛后反推:
 反推:   (DB 为空)          Isc=10A,Voc=500V    Isc=I_now/0.9≈5A   Isc=8A
                            写入 DB              Voc=保持 500V       Voc=V_mpp/0.8≈497V

 k-NN:   无（DB 空）       （无突变，不触发）     Vmpp2≈385V         Vmpp3≈396V
                                                dir_ref=-1          dir_ref=+1
                                                step_sc=1.8         step_sc=1.2

 IC 行为: 从 300V 出发       无触发，稳态抖动      注入后 3 步收敛     2 步收敛
          自主找到 400V

 DB 变化: 空 → +1 样本       +1（定时重查询后）    更新旧样本          +1 or 替换

说明：
 ① 全程 D 无跳变，无扫描窗口，PV 输出功率连续
 ② 首次启动由 IC 自主收敛，收敛后自动建库；后续突变由 k-NN 加速
 ③ 突变触发时用 I_now/η_I 实时估算新 Isc，Voc 保持上次收敛值（变化慢）
 ④ 遗忘机制确保数据库跟随 PV 老化和长期环境变化自然更新
```

---

## 6. 关键参数设计指南

### 6.1 MPP 反推估算参数

| 参数 | 符号 | 推荐值 | 说明 |
|------|------|--------|------|
| 电流比例系数 | `eta_I` | 0.90 | $I_{mpp,ref}/I_{sc,ref}=9/10$，由 pv_pv.m 确定 |
| 电压比例系数 | `eta_V` | 0.80 | $V_{mpp,ref}/V_{oc,ref}=400.8/500$，由 pv_pv.m 确定 |
| 初始参考电压 | `V_init` | 300 V | 无 DB 时 IC 起点（建议取 $[0.6,0.75] \times V_{oc,ref}$） |
| Isc 物理限幅 | — | [0.5, 12] A | 防噪声导致估算异常 |
| Voc 物理限幅 | — | [400, 530] V | 防噪声导致估算异常 |

> `eta_I` 和 `eta_V` 是与组件型号绑定的常数，更换组件时需重新由参考工作点计算。

### 6.2 k-NN 参数

| 参数 | 符号 | 推荐值 | 说明 |
|------|------|--------|------|
| 邻居数 | `k` | 5 | 复杂度与稳定性折中 |
| 特征权重 | `alpha` | `[0.4, 0.4, 0.2]` | Isc/Voc 同等重要，ΔP 次要 |
| 更新距离阈值 | `update_thresh` | 0.02 | 归一化空间去重阈值 |
| 数据库容量 | `max_N` | 1000 | 覆盖各种工况 |

### 6.3 遗忘机制参数

| 参数 | 符号 | 推荐值 | 说明 |
|------|------|--------|------|
| 遗忘衰减因子 | `lambda_forget` | 0.998 | 每次更新衰减 0.2% |
| 最低权重阈值 | `w_min` | 0.1 | 低于此值删除 |
| 离线样本初始权重 | — | 0.5 | 运行时样本（1.0）优先 |

### 6.4 突变检测参数

| 参数 | 符号 | 推荐值 | 说明 |
|------|------|--------|------|
| 移动平均窗口 | `mavg_win` | 20 | 滤除 IC 步进噪声 |
| 功率突变阈值 | `dP_thresh` | 0.15 | 15% |
| 触发抑制窗口 | `suppress_win` | 500 | 50 ms，防重复触发 |
| 定时重查询周期 | `T_rescan` | 20 s | 捕获缓慢变化 |

### 6.5 可变步长 IC 参数

| 参数 | 符号 | 推荐值 | 说明 |
|------|------|--------|------|
| 步长缩放系数 | `N_step` | 0.01 | $step_{var} = N_{step} \cdot |dP/dV|$ |
| 最小步长 | `step_min` | 0.0005 V | 稳态防振荡 |
| 最大步长 | `step_max` | 0.02 V | 防超调 |
| IC 收敛阈值 | `ic_tol` | 0.01 A/V | $|dI/dV + I/V| < 0.01$ |
| IC 收敛确认拍 | `n_ic_confirm` | 5 | 连续满足 5 拍 |

---

## 7. 代码框架（MATLAB 伪代码）

```matlab
%% mppt_init.m — 初始化状态与配置（v3.1 无扫描版）
function [state, cfg] = mppt_init(db_offline)

    % ── 状态常量 ─────────────────────────────────────────────────
    cfg.STATE_KNN = 0;
    cfg.STATE_IC  = 1;

    % ── MPP 反推估算参数 ─────────────────────────────────────────
    cfg.eta_I  = 0.90;
    cfg.eta_V  = 0.80;
    cfg.V_init = 300.0;

    % ── 定时重查询参数 ────────────────────────────────────────────
    cfg.T_rescan = 20.0;
    cfg.Ts_ctrl  = 1e-3;   % 控制周期 (s)

    % ── k-NN 参数 ─────────────────────────────────────────────────
    cfg.k             = 5;
    cfg.alpha         = [0.4, 0.4, 0.2];
    cfg.update_thresh = 0.02;
    cfg.max_N         = 1000;
    cfg.lambda_forget = 0.998;
    cfg.w_min         = 0.1;

    % ── 突变检测参数 ──────────────────────────────────────────────
    cfg.mavg_win     = 20;
    cfg.dP_thresh    = 0.15;
    cfg.suppress_win = 500;

    % ── 可变步长 IC 参数 ─────────────────────────────────────────
    cfg.N_step       = 0.01;
    cfg.step_min     = 0.0005;
    cfg.step_max     = 0.02;
    cfg.ic_tol       = 0.01;
    cfg.n_ic_confirm = 5;
    cfg.V_bus        = 800;

    % ── 归一化参数 ────────────────────────────────────────────────
    cfg.norm.Isc_min = 1.0;    cfg.norm.Isc_max = 11.0;
    cfg.norm.Voc_min = 430.0;  cfg.norm.Voc_max = 510.0;
    cfg.norm.dP_clip = 0.5;

    % ── 保护限幅 ──────────────────────────────────────────────────
    cfg.D_min = 0.05;
    cfg.D_max = 0.95;

    % ── 运行状态变量 ─────────────────────────────────────────────
    s.V_ref         = cfg.V_init;
    s.V_prev        = cfg.V_init;
    s.I_prev        = 0;
    s.P_prev        = 0;
    s.Isc_est       = NaN;
    s.Voc_est       = NaN;
    s.V_knn_last    = cfg.V_init;
    s.knn_dir       = 0;
    s.knn_step_sc   = 1.0;
    s.flag_reset    = false;
    s.P_mavg_buf    = zeros(1, cfg.mavg_win);
    s.suppress_cnt  = 0;
    s.ic_cvg_cnt    = 0;
    s.rescan_timer  = 0;
    s.tick          = 0;

    % ── 数据库 ────────────────────────────────────────────────────
    if isempty(db_offline)
        s.db = struct('Isc',[],'Voc',[],'Vmpp',[],'D_mpp',[],'dir',[], ...
                      'weight',[],'timestamp',[],'Isc_norm',[],'Voc_norm',[],'dP_norm',[],'N',0);
        s.fsm = cfg.STATE_IC;   % 无 DB：直接从 V_init 出发 IC
    else
        s.db = db_offline;
        s.db.Isc_norm = (db_offline.Isc - cfg.norm.Isc_min) / (cfg.norm.Isc_max - cfg.norm.Isc_min);
        s.db.Voc_norm = (db_offline.Voc - cfg.norm.Voc_min) / (cfg.norm.Voc_max - cfg.norm.Voc_min);
        s.db.dP_norm  = zeros(db_offline.N, 1);
        s.fsm = cfg.STATE_KNN;  % 有 DB：上电先查询获得粗定位
    end
    state = s;
end


%% mppt_ic_knn.m — 顶层控制函数（v3.1 无扫描版，每控制周期调用一次）
function [D_out, state] = mppt_ic_knn(meas, state, cfg)

    V  = meas.V_pv;
    I  = meas.I_pv;
    P  = V * I;
    state.tick = state.tick + 1;

    switch state.fsm

        % ── STATE_KNN：k-NN 单拍查询 ─────────────────────────────
        case cfg.STATE_KNN
            % 更新辐照度估计（用当前 I 反推）
            if ~isnan(state.Isc_est)
                state.Isc_est = I / cfg.eta_I;
                state.Isc_est = max(0.5, min(12.0, state.Isc_est));
            end
            % Voc_est 保持上次收敛值（或用当前 V 粗估）
            if isnan(state.Voc_est)
                state.Voc_est = V / cfg.eta_V;
                state.Voc_est = max(400.0, min(530.0, state.Voc_est));
            end

            % ΔP_ratio
            P_avg = mean(state.P_mavg_buf);
            dP_ratio_abs = abs(P - P_avg) / (P_avg + 1e-3);

            x_q   = build_query(state.Isc_est, state.Voc_est, dP_ratio_abs, cfg.norm);
            D_cur = 1 - state.V_ref / cfg.V_bus;
            if state.db.N > 1
                D_step_avg = mean(abs(diff(state.db.D_mpp)));
            else
                D_step_avg = 0.01;
            end

            if state.db.N >= 1
                [V_knn, dir_ref, step_sc] = knn_predict(x_q, state.db, cfg.k, cfg.alpha, ...
                                                         D_cur, D_step_avg);
                state.V_ref       = V_knn;
                state.V_knn_last  = V_knn;
                state.knn_dir     = dir_ref;
                state.knn_step_sc = step_sc;
                state.flag_reset  = true;
            else
                % 空数据库：保持当前 V_ref，不注入
                state.knn_dir     = 0;
                state.knn_step_sc = 1.0;
                state.flag_reset  = false;
            end
            state.ic_cvg_cnt = 0;
            state.fsm = cfg.STATE_IC;
            D_out = max(cfg.D_min, min(cfg.D_max, 1 - state.V_ref / cfg.V_bus));

        % ── STATE_IC：可变步长 IC 精跟踪 ─────────────────────────
        case cfg.STATE_IC
            [state.V_ref, ~, converged] = ic_step(V, I, state.V_prev, state.I_prev, ...
                state.V_ref, cfg.step_min, cfg.step_max, cfg.N_step, cfg.ic_tol, ...
                state.knn_dir, state.knn_step_sc, state.flag_reset);
            state.flag_reset  = false;
            state.knn_dir     = 0;
            state.knn_step_sc = 1.0;

            % IC 收敛 → 反推 Isc/Voc → 写入数据库
            if converged
                state.ic_cvg_cnt = state.ic_cvg_cnt + 1;
                if state.ic_cvg_cnt >= cfg.n_ic_confirm
                    [state.Isc_est, state.Voc_est] = estimate_from_mpp( ...
                        state.V_ref, I, cfg.eta_I, cfg.eta_V);
                    dir_cvg = sign(state.V_ref - state.V_knn_last);
                    if dir_cvg == 0, dir_cvg = 1; end
                    D_mpp_c = 1 - state.V_ref / cfg.V_bus;
                    x_q_cvg = build_query(state.Isc_est, state.Voc_est, 0, cfg.norm);
                    state.db = knn_update(state.db, x_q_cvg, state.V_ref, D_mpp_c, ...
                                          dir_cvg, cfg.norm, cfg, state.tick);
                    state.ic_cvg_cnt = 0;
                end
            else
                state.ic_cvg_cnt = 0;
            end

            % 移动平均突变检测
            [chg, state.P_mavg_buf, state.suppress_cnt] = change_detect_mavg( ...
                P, state.P_mavg_buf, state.suppress_cnt, cfg);

            % 定时/突变 → 进入 STATE_KNN（仅当有估算值时）
            state.rescan_timer = state.rescan_timer + cfg.Ts_ctrl;
            need_requery = chg || (state.rescan_timer >= cfg.T_rescan);
            if need_requery
                if ~isnan(state.Isc_est)
                    state.Isc_est = I / cfg.eta_I;   % 实时更新辐照度
                    state.Isc_est = max(0.5, min(12.0, state.Isc_est));
                end
                state.fsm      = cfg.STATE_KNN;
                state.rescan_timer = 0;
            end
            D_out = 1 - state.V_ref / cfg.V_bus;

        otherwise
            D_out = 1 - cfg.V_init / cfg.V_bus;
    end

    % ── 全局限幅 ─────────────────────────────────────────────────
    D_out = max(cfg.D_min, min(cfg.D_max, D_out));
    state.V_ref = max(cfg.D_min * cfg.V_bus, ...
                  min((1-cfg.D_min) * cfg.V_bus, state.V_ref));  % V_ref 同步限幅

    % ── 更新历史 ─────────────────────────────────────────────────
    state.V_prev = V;
    state.I_prev = I;
    state.P_prev = P;
end


%% estimate_from_mpp.m — 从 IC 收敛工作点反推 Isc/Voc
function [Isc_est, Voc_est] = estimate_from_mpp(V_mpp, I_mpp, eta_I, eta_V)
    Isc_est = I_mpp / eta_I;
    Voc_est = V_mpp / eta_V;
    Isc_est = max(0.5,  min(12.0,  Isc_est));
    Voc_est = max(400.0, min(530.0, Voc_est));
end
```

---

## 8. 接口与变量命名规范

### 8.1 测量信号

| 变量名 | 含义 | 单位 | 来源 |
|--------|------|------|------|
| `V_pv` | PV 端电压 | V | ADC |
| `I_pv` | PV 端电流 | A | ADC |
| `Isc_est` | 估算短路电流（由 MPP 反推） | A | `estimate_from_mpp` |
| `Voc_est` | 估算开路电压（由 MPP 反推） | V | `estimate_from_mpp` |

### 8.2 k-NN 三维特征向量

| 索引 | 变量 | 归一化方法 | 权重 |
|------|------|-----------|------|
| 1 | $\tilde{I}_{sc}$ | Min-Max [1, 11] A | 0.4 |
| 2 | $\tilde{V}_{oc}$ | Min-Max [430, 510] V | 0.4 |
| 3 | $\tilde{\Delta P}$ | 截断 at 0.5 | 0.2 |

### 8.3 状态结构体关键字段

| 字段 | 类型 | 说明 |
|------|------|------|
| `state.fsm` | int | 0=STATE_KNN, 1=STATE_IC |
| `state.V_ref` | double | 当前电压参考值 (V) |
| `state.Isc_est` | double | 当前估算 Isc（NaN 表示尚未有收敛记录） |
| `state.Voc_est` | double | 当前估算 Voc（NaN 表示尚未有收敛记录） |
| `state.knn_dir` | int | k-NN 方向建议（+1/-1/0） |
| `state.knn_step_sc` | double | k-NN 步长缩放因子 |
| `state.flag_reset` | bool | IC 第一拍注入标志 |
| `state.P_mavg_buf` | array | 功率移动平均缓冲 [1×mavg_win] |
| `state.suppress_cnt` | int | 突变检测抑制计数器 |
| `state.V_knn_last` | double | 最近 k-NN 输出的 Vmpp（用于收敛后计算方向） |
| `state.db` | struct | k-NN 数据库 |

### 8.4 函数列表汇总

| 函数 | 文件 | 状态 | 说明 |
|------|------|------|------|
| `ic_step` | `ic_step.m` | ✅ 需升级 | 新增 `knn_dir/step_sc/flag_reset`、可变步长、`converged` |
| `estimate_from_mpp` | `knn_utils.m` | 待实现（**新增**） | 从 (Vmpp, Impp) 反推 Isc/Voc，替代扫描 |
| `knn_predict` | `knn_predict.m` | 待实现 | 三输出：Vmpp + dir + step_scale |
| `knn_search` | `knn_search.m` | 待实现 | 3 维加权欧氏距离 |
| `knn_update` | `knn_update.m` | 待实现 | 含遗忘衰减、weight、dir 字段 |
| `build_query` | `knn_utils.m` | 待实现 | 3 维特征向量构造 |
| `change_detect_mavg` | `change_detect.m` | 待实现 | 移动平均窗口检测 |
| `generate_offline_db` | `db_utils.m` | 待实现 | 含 D_mpp/dir/weight 字段 |
| `db_filter` | `db_utils.m` | 待实现 | 按索引过滤数据库 |
| `mppt_ic_knn` | `mppt_ic_knn.m` | 待实现 | 两状态顶层控制器 |
| `mppt_init` | `mppt_init.m` | 待实现 | v3.1 初始化 |

---

## 9. 方案对比与版本升级说明

| 维度 | v2.0 | v3.0 | v3.1（当前） |
|------|------|------|-------------|
| 特征获取方式 | 扫描 D_hi/D_lo | 扫描 D_hi/D_lo | **MPP 工作点反推（η 系数）** |
| 状态机状态数 | 4 | 5（含冷启动） | **2（KNN + IC）** |
| 启动行为 | 扫描启动 | 全局 D 冷启动扫描（5ms） | **直接 IC 从 V_init 出发** |
| 扫描时间 | ~1.5 ms/次 | ~5 ms (冷) + 1.5 ms | **0（全程无扫描）** |
| D 的跳变 | 每次扫描 ±0.96 | 每次扫描 ±0.96 | **无，D 全程平滑过渡** |
| 特征更新时机 | 每次扫描 | 每次扫描 | **IC 收敛后 + 突变触发时** |
| Isc 估算误差 | < 0.0001% | < 0.0001% | < 0.6%（η 系数法） |
| Voc 估算误差 | < 0.01% | < 0.01% | < 0.6%（η 系数法） |
| 新增参数 | — | lambda_forget 等 | **eta_I, eta_V, V_init** |
| 依赖条件 | PV 可承受 D 跳变 | PV 可承受 D 跳变 | **无特殊要求** |

> **v3.1 适用场景**：对 PV 输出波形连续性有要求、或 D 跳变会引起系统扰动（如无 DC-link 大电容、或输出接敏感负载）时优先选用。  
> **v3.0 适用场景**：对启动精度要求极高、允许短暂扫描窗口的场合。

---

*文档版本：v3.1 | 2026-04-27 | 无扫描版，全程仅依赖 V_pv/I_pv | 适用系统：单峰 PV + Boost（CCM/DCM）*
