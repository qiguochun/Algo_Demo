# PV-Boost 电路 DCM 工作模式下 PV 电压分析

## 1. 问题背景

PV（光伏）通过 Boost（升压）电路连接到直流母线，如下图拓扑：

```
   L           D
+--UUUU--+---->|----+--- V_bus (固定)
|         |         |
V_PV     [S]       C_out
|         |         |
+---------+---------+--- GND
```

开关 S 以占空比 D、频率 f 工作，母线电压 V_bus 由电网或储能侧维持恒定。

**控制问题的核心：**
- CCM（连续导通模式）：电感电流为完整锯齿波，有简单解析公式
- DCM（断续导通模式）：电流被 0 截断，CCM 公式失效，需要重新推导

---

## 2. CCM 工作模式（电流足够大）

### 2.1 电感电流波形

```
i_L
 ^
 |  /\    /\    /\
 | /  \  /  \  /  \
 |/    \/    \/    \
 +--D--|-(1-D)--+--------> t
        完整锯齿波，不触碰 0
```

### 2.2 稳态伏秒平衡

在 CCM 稳态下，电感在一个完整周期内的伏秒积分为零：

$$V_{PV} \cdot D \cdot T = (V_{bus} - V_{PV}) \cdot (1-D) \cdot T$$

化简得：

$$\boxed{V_{PV} = (1 - D) \cdot V_{bus}}$$

此公式仅由占空比 D 和母线电压 V_bus 决定，**与电流大小无关**。

---

## 3. CCM / DCM 临界条件

CCM 的判断依据是电感电流最小值是否触及零。

### 3.1 电流纹波

$$\Delta I_L = \frac{V_{PV} \cdot D}{L \cdot f} = \frac{(1-D) \cdot V_{bus} \cdot D}{L \cdot f}$$

### 3.2 临界平均电流

在 CCM/DCM 边界时，电感电流最小值恰好为 0，平均电流等于纹波的一半：

$$\boxed{I_{crit} = \frac{\Delta I_L}{2} = \frac{D \cdot (1-D) \cdot V_{bus}}{2 L f}}$$

| 条件 | 工作模式 |
|------|----------|
| $I_{PV} > I_{crit}$ | CCM，$V_{PV} = (1-D) \cdot V_{bus}$ |
| $I_{PV} = I_{crit}$ | 临界状态（BCM） |
| $I_{PV} < I_{crit}$ | **DCM，CCM 公式失效** |

---

## 4. DCM 工作模式详细分析（电流很小，波形被 0 截断）

### 4.1 三段式波形

```
i_L
 ^   I_peak
 |    /\
 |   /  \
 |  /    \
 | /      \______ 0 (被截断，停在 0)
 |/         |   |
 +---D--+D2-+D3-+----> t (单位：T)
                 T
```

- **阶段 1（0 ~ D·T）**：开关 S 闭合，V_PV 施加于电感，电流从 0 线性上升
- **阶段 2（D·T ~ (D+D₂)·T）**：开关断开，二极管导通，电感放能，电流从 I_peak 线性下降至 0
- **阶段 3（(D+D₂)·T ~ T）**：电流已降至 0，二极管自然关断，电感电流保持为 0（死区时间）

其中：$D + D_2 + D_3 = 1$，在 DCM 中 $D_3 > 0$

### 4.2 各阶段方程

**阶段 1：**

$$i_L(t) = \frac{V_{PV}}{L} \cdot t \quad (0 \leq t \leq DT)$$

$$I_{peak} = \frac{V_{PV} \cdot D}{L \cdot f}$$

**阶段 2：**

$$i_L(t) = I_{peak} - \frac{V_{bus} - V_{PV}}{L} \cdot (t - DT)$$

电流到达 0 的时刻决定了 $D_2$：

$$D_2 \cdot T = \frac{I_{peak} \cdot L}{V_{bus} - V_{PV}} = \frac{V_{PV} \cdot D}{f \cdot (V_{bus} - V_{PV})}$$

$$\boxed{D_2 = \frac{V_{PV} \cdot D}{V_{bus} - V_{PV}}}$$

### 4.3 DCM 伏秒平衡

DCM 下电感伏秒平衡**只覆盖实际导通的两段**：

$$V_{PV} \cdot D \cdot T = (V_{bus} - V_{PV}) \cdot D_2 \cdot T$$

将 $D_2$ 代入可验证该式成立（同义）。这表明 **DCM 的 $D_2$ 是由 $V_{PV}$、$V_{bus}$、$D$ 共同决定的，而非可独立设定的变量**。

---

## 5. DCM 下的 PV 电压计算

### 5.1 平均输入电流公式

电感电流即 PV 侧输入电流（Boost 特性），取一个完整周期的平均值：

$$I_{PV} = \frac{1}{T} \cdot \frac{1}{2} I_{peak} \cdot (D + D_2) \cdot T = \frac{I_{peak}}{2}(D + D_2)$$

将 $D_2$ 代入：

$$D + D_2 = D + \frac{V_{PV} \cdot D}{V_{bus} - V_{PV}} = \frac{D \cdot V_{bus}}{V_{bus} - V_{PV}}$$

代入 $I_{peak}$：

$$I_{PV} = \frac{V_{PV} \cdot D}{2 L f} \cdot \frac{D \cdot V_{bus}}{V_{bus} - V_{PV}}$$

$$\boxed{I_{PV} = \frac{V_{PV} \cdot D^2 \cdot V_{bus}}{2 L f \cdot (V_{bus} - V_{PV})}}$$

### 5.2 由已知量反解 V_PV

若已知 $I_{PV}$（可由传感器测量）、$V_{bus}$、$D$、$L$、$f$，可直接求解 $V_{PV}$：

整理上式：

$$V_{PV} \cdot D^2 \cdot V_{bus} = 2Lf \cdot I_{PV} \cdot (V_{bus} - V_{PV})$$

$$V_{PV} \cdot D^2 \cdot V_{bus} = 2Lf \cdot I_{PV} \cdot V_{bus} - 2Lf \cdot I_{PV} \cdot V_{PV}$$

$$V_{PV} \cdot \left(D^2 \cdot V_{bus} + 2Lf \cdot I_{PV}\right) = 2Lf \cdot I_{PV} \cdot V_{bus}$$

$$\boxed{V_{PV} = \frac{2Lf \cdot I_{PV} \cdot V_{bus}}{D^2 \cdot V_{bus} + 2Lf \cdot I_{PV}}}$$

也可写成更直观的形式，定义无量纲参数 $\kappa$：

$$\kappa = \frac{D^2 \cdot V_{bus}}{2Lf \cdot I_{PV}}$$

$$\boxed{V_{PV} = \frac{V_{bus}}{1 + \kappa}}$$

### 5.3 标准 DCM Boost 升压比公式

等效地，令 $M = V_{bus}/V_{PV}$，对纯阻性输出负载 $R_{eq} = V_{PV}/I_{PV}$，可得：

$$M^2 - M - \frac{D^2}{K} = 0, \quad K = \frac{2Lf}{R_{eq}}$$

$$\boxed{M = \frac{V_{bus}}{V_{PV}} = \frac{1 + \sqrt{1 + 4D^2/K}}{2}}$$

对应 PV 侧电压：

$$V_{PV} = \frac{2 V_{bus}}{1 + \sqrt{1 + 4D^2 \cdot R_{eq} \cdot f / (2L)}}$$

---

## 6. CCM 与 DCM 公式对比

| 参数 | CCM | DCM |
|------|-----|-----|
| **成立条件** | $I_{PV} \geq I_{crit}$ | $I_{PV} < I_{crit}$ |
| **V_PV 决定因素** | 仅 D 和 V_bus | D、V_bus、I_PV、L、f 共同决定 |
| **V_PV 公式** | $(1-D) \cdot V_{bus}$ | $\dfrac{2Lf \cdot I_{PV} \cdot V_{bus}}{D^2 \cdot V_{bus} + 2Lf \cdot I_{PV}}$ |
| **D₂** | $1 - D$（二极管全程导通） | $< 1-D$（二极管提前截止） |
| **死区时间 D₃** | 0 | $> 0$ |
| **升压比 M** | $1/(1-D)$（仅与 D 相关） | $> 1/(1-D)$（偏高） |

### 6.1 关键结论

**对于相同占空比 D**：

$$V_{PV,DCM} < V_{PV,CCM} = (1-D) \cdot V_{bus}$$

**物理解释：**
- DCM 时，每个周期内电感传输的能量减少（有死区），等效输入阻抗增大
- 要维持相同 V_bus，必须从 PV 侧"拉取"相对更大的电压降
- 等效升压比 M 增大，PV 电压被压低

**边界验证（$I_{PV} = I_{crit}$ 时）：**

$$V_{PV,DCM}\big|_{I_{crit}} = \frac{2Lf \cdot \frac{D(1-D)V_{bus}}{2Lf} \cdot V_{bus}}{D^2 V_{bus} + 2Lf \cdot \frac{D(1-D)V_{bus}}{2Lf}} = \frac{D(1-D)V_{bus}^2}{D^2 V_{bus} + D(1-D)V_{bus}} = (1-D) \cdot V_{bus} \checkmark$$

---

## 7. 完整工作区间图示

```
V_PV
  ^
  |
(1-D)Vbus ----*-----------------------  CCM（水平线）
              |  \
              |    \
              |      \
              |        \
              |          \   DCM 曲线（随 I_PV 降低而下降）
              |            \
              +------+-------+---------> I_PV
              0    I_crit
              (DCM)   (CCM)
```

- 在 $I_{PV} > I_{crit}$ 区域：V_PV 恒为 $(1-D)\cdot V_{bus}$（与电流无关）
- 在 $I_{PV} < I_{crit}$ 区域：V_PV 随电流减小而降低，最终趋向 0

---

## 8. 由 V_PV 反算占空比 D

在 MPPT 控制中，已知目标 PV 电压（如 $V_{MPP}$）和当前电流，需要反算应设置的占空比 D。

### 8.1 CCM 下反算 D

由 $V_{PV} = (1-D) \cdot V_{bus}$ 直接得：

$$\boxed{D_{CCM} = 1 - \frac{V_{PV}}{V_{bus}}}$$

适用条件：$I_{PV} \geq I_{crit}$

### 8.2 DCM 下反算 D

由 DCM 平均电流公式：

$$I_{PV} = \frac{V_{PV} \cdot D^2 \cdot V_{bus}}{2Lf \cdot (V_{bus} - V_{PV})}$$

对 $D^2$ 求解：

$$D^2 = \frac{2Lf \cdot I_{PV} \cdot (V_{bus} - V_{PV})}{V_{PV} \cdot V_{bus}}$$

$$\boxed{D_{DCM} = \sqrt{\frac{2Lf \cdot I_{PV} \cdot (V_{bus} - V_{PV})}{V_{PV} \cdot V_{bus}}}}$$

适用条件：$I_{PV} < I_{crit}$，且 $V_{PV} < V_{bus}$

### 8.3 统一判断流程

```
输入：V_PV（目标）、I_PV（当前）、V_bus、L、f
          |
          v
   计算 D_CCM = 1 - V_PV / V_bus
          |
          v
   计算 I_crit = D_CCM * (1 - D_CCM) * V_bus / (2Lf)
          |
   +------+------+
   |             |
I_PV >= I_crit  I_PV < I_crit
   |             |
D = D_CCM      D = sqrt( 2Lf * I_PV * (V_bus - V_PV) / (V_PV * V_bus) )
  （CCM）        （DCM）
```

### 8.4 两种模式下 D 的数值对比

**已知：** $V_{PV} = 200\,\text{V}$，$V_{bus} = 400\,\text{V}$，$L = 1\,\text{mH}$，$f = 20\,\text{kHz}$

CCM 反算：

$$D_{CCM} = 1 - \frac{200}{400} = 0.5$$

DCM 临界电流（D=0.5）：

$$I_{crit} = \frac{0.5 \times 0.5 \times 400}{2 \times 0.001 \times 20000} = 2.5\,\text{A}$$

当实际电流 $I_{PV} = 0.5\,\text{A}$（DCM 工况），要使 PV 仍工作在 $V_{PV} = 200\,\text{V}$，所需占空比：

$$D_{DCM} = \sqrt{\frac{2 \times 0.001 \times 20000 \times 0.5 \times (400 - 200)}{200 \times 400}} = \sqrt{\frac{40 \times 0.5 \times 200}{80000}} = \sqrt{\frac{4000}{80000}} = \sqrt{0.05} \approx 0.224$$

> **结论：** 相同目标电压 $V_{PV} = 200\,\text{V}$，CCM 需要 $D = 0.5$，而在 DCM 轻载下只需 $D \approx 0.224$。若 MPPT 仍使用 CCM 公式设置 $D = 0.5$，实际 PV 电压将被强制拉低，偏离目标工作点。

---

## 9. 对 MPPT 控制的影响

### 9.1 CCM 下 MPPT

控制器设置占空比 $D = 1 - V_{MPP}/V_{bus}$，即可使 PV 工作在最大功率点。

### 9.2 DCM 下 MPPT 失准

若 MPPT 控制器**仍按 CCM 公式估算 V_PV**：

$$\hat{V}_{PV} = (1-D) \cdot V_{bus} \quad \text{（错误！）}$$

实际 V_PV 偏低，导致：
1. **功率点估算偏高**，MPPT 追踪失准
2. **电流过大估算误差**，电流控制环可能振荡

### 9.3 DCM 下正确的 V_PV 估算

方法一（直接测量）：在 PV 侧安装电压传感器，直接测量 V_PV。

方法二（观测器估算）：已知 I_PV、V_bus、D、L、f，用 DCM 公式计算：

$$V_{PV} = \frac{2Lf \cdot I_{PV} \cdot V_{bus}}{D^2 \cdot V_{bus} + 2Lf \cdot I_{PV}}$$

方法三（模式判断）：
1. 计算 $I_{crit} = D(1-D)V_{bus}/(2Lf)$
2. 若 $I_{PV} > I_{crit}$：使用 CCM 公式
3. 若 $I_{PV} \leq I_{crit}$：使用 DCM 公式

---

## 10. 数值算例

**已知参数：**
- $V_{bus} = 400\,\text{V}$
- $D = 0.5$，$f = 20\,\text{kHz}$，$L = 1\,\text{mH}$

**临界电流：**

$$I_{crit} = \frac{0.5 \times 0.5 \times 400}{2 \times 0.001 \times 20000} = \frac{100}{40} = 2.5\,\text{A}$$

**CCM 预测（若按 CCM 公式）：**

$$V_{PV,CCM} = (1-0.5) \times 400 = 200\,\text{V}$$

**DCM 实际计算（$I_{PV} = 0.5\,\text{A}$）：**

$$\kappa = \frac{0.5^2 \times 400}{2 \times 0.001 \times 20000 \times 0.5} = \frac{100}{20} = 5$$

$$V_{PV,DCM} = \frac{400}{1 + 5} = 66.7\,\text{V}$$

**结论：** 相同占空比 D=0.5 下，DCM 时的实际 PV 电压仅为 66.7 V，而 CCM 公式错误地预测为 200 V，误差达 **3 倍**。

---

## 11. CCM/DCM 融合状态观测器设计

### 11.1 问题建模

**目标：** 在不依赖硬切换逻辑的前提下，实时估计转换器当前对 CCM 模型的拟合程度 $A$ 和对 DCM 模型的拟合程度 $B$，并以加权融合方式估算 PV 电压：

$$\boxed{\hat{V}_{PV} = A \cdot V_{CCM} + B \cdot V_{DCM}}$$

约束条件：
$$A + B = 1, \quad A, B \in [0, 1]$$

其中两个基础模型预测为：
$$V_{CCM} = (1-D) \cdot V_{bus}$$
$$V_{DCM} = \frac{2Lf \cdot I_{PV} \cdot V_{bus}}{D^2 \cdot V_{bus} + 2Lf \cdot I_{PV}}$$

---

### 11.2 A、B 的物理含义

| 符号 | 含义 | 极端值 |
|------|------|--------|
| $A$ | CCM 拟合程度（越大越"连续"） | $A=1$：纯 CCM（完整锯齿波） |
| $B=1-A$ | DCM 拟合程度（越大越"断续"） | $B=1$：极深 DCM（电流极短脉冲） |

从波形角度理解：
- $A$ 可理解为一个开关周期内**二极管导通时间占"理论最大导通时间 $(1-D)T$"的比例**
- $B$ 是对应的死区比例（电感电流为 0 的时间占 $(1-D)T$ 的比例）

$$A = \frac{D_2}{1-D}, \quad B = \frac{D_3}{1-D} = 1 - A$$

---

### 11.3 方法一：电流比率观测器（无 V_PV 传感器）

**核心思路：** 利用当前电流 $I_{PV}$ 与 CCM/DCM 临界电流 $I_{crit}$ 的比值作为状态指示器。

**步骤 1**：计算临界电流

$$I_{crit} = \frac{D(1-D) \cdot V_{bus}}{2Lf}$$

**步骤 2**：计算归一化电流比

$$\rho = \frac{I_{PV}}{I_{crit}} = \frac{2Lf \cdot I_{PV}}{D(1-D) \cdot V_{bus}}$$

**步骤 3**：计算 CCM 拟合系数（饱和线性函数）

$$\boxed{A = \text{sat}(\rho) = \min(\rho,\; 1), \quad B = 1 - A}$$

**物理解释：**
- $\rho \geq 1$：电流超过临界值 → $A=1$，纯 CCM 模型
- $\rho = 0.5$：电流为临界值一半 → $A=0.5$，两模型各占一半
- $\rho \to 0$：电流趋于零 → $A=0$，纯 DCM 模型

**说明：** 在临界点 $\rho=1$ 两个模型计算结果相同（$V_{CCM}=V_{DCM}$），故 $A$ 在此处的具体取值不影响估算精度。

---

### 11.4 方法二：电压残差观测器（有 V_PV 传感器）

**核心思路：** 将实测的 $V_{PV,meas}$ 分别与两个模型的预测值对比，残差越小则拟合程度越高。

**定义残差：**

$$e_{CCM} = |V_{PV,meas} - V_{CCM}|$$
$$e_{DCM} = |V_{PV,meas} - V_{DCM}|$$

**倒数加权：**

$$A = \frac{1/e_{CCM}}{1/e_{CCM} + 1/e_{DCM}} = \frac{e_{DCM}}{e_{CCM} + e_{DCM}}$$

（DCM 误差越大，说明 DCM 模型越不贴合，CCM 权重越高）

**线性插值等价形式**（当 $V_{CCM} \neq V_{DCM}$ 时，数学上等价）：

$$\boxed{A = \text{clip}\!\left(\frac{V_{PV,meas} - V_{DCM}}{V_{CCM} - V_{DCM}},\; 0,\; 1\right)}$$

**几何含义：** $A$ 是实测点在 $[V_{DCM},\, V_{CCM}]$ 区间上的归一化位置。

---

### 11.5 方法三：自适应融合观测器（详细设计）

#### 11.5.1 设计目标与核心思想

方法一（电流比率）依赖电感 $L$ 的精度；方法二（电压残差）依赖 $V_{PV}$ 传感器。**自适应融合观测器的目标是：在两路信息均有噪声、精度不同的条件下，自动分配最优权重，并在参数发生漂移时实时修正，无需人工重新标定。**

核心思想来自最优估计理论（Kalman 滤波）：

> **谁的噪声方差更小，谁的权重就更大；当某一通道异常时，系统自动降低该通道权重。**

---

#### 11.5.2 两路测量通道建模

将两个渠道都视为对真实状态 $A_{true}$ 的带噪测量：

**通道 1——电流比率（无需 $V_{PV}$ 传感器）：**

$$z_1(k) = \text{sat}\!\left(\frac{I_{PV}(k)}{I_{crit}(k)}\right) = A_{true}(k) + v_1(k)$$

- 噪声来源：电流传感器噪声、电感 $L$ 不确定性
- 噪声方差：$R_1$（$L$ 偏差越大，$R_1$ 越大）

**通道 2——电压残差（需要 $V_{PV}$ 传感器）：**

$$z_2(k) = \text{clip}\!\left(\frac{V_{PV,meas}(k) - V_{DCM}(k)}{V_{CCM}(k) - V_{DCM}(k)},\;0,\;1\right) = A_{true}(k) + v_2(k)$$

- 噪声来源：$V_{PV}$ 传感器噪声
- 噪声方差：$R_2$（$V_{PV}$ 传感器精度越高，$R_2$ 越小）

**状态过程模型（随机游走）：**

$$A_{true}(k) = A_{true}(k-1) + w(k), \quad w(k) \sim \mathcal{N}(0, Q)$$

$Q$ 表示 $A$ 值的变化速率，辐照度突变时 $Q$ 取大，稳态运行时取小。

---

#### 11.5.3 最优融合权重（最小方差估计）

**结论：** 对两路独立测量 $z_1$、$z_2$，最优加权估计为：

$$\boxed{w_1 = \frac{R_2}{R_1 + R_2}, \quad w_2 = \frac{R_1}{R_1 + R_2}}$$

$$\hat{A}_{fused} = w_1 \cdot z_1 + w_2 \cdot z_2$$

融合后方差：$R_{fused} = \dfrac{R_1 R_2}{R_1 + R_2} < \min(R_1, R_2)$（融合后精度优于任何单一通道）

**特殊情况：**
- 无 $V_{PV}$ 传感器：$w_2 = 0$，$w_1 = 1$，退化为方法一
- $V_{PV}$ 传感器噪声极小（$R_2 \to 0$）：$w_2 \to 1$，退化为方法二
- 两路等精度（$R_1 = R_2$）：$w_1 = w_2 = 0.5$，等权平均

---

#### 11.5.4 卡尔曼滤波完整实现

将 $A$ 作为卡尔曼滤波器的状态量，离散时间实现如下：

**初始化：**
$$\hat{A}(0) = 0.5, \quad P(0) = 0.25 \quad \text{（最大不确定性）}$$

**每个控制周期执行：**

**① 预测步（时间更新）：**

$$\hat{A}^-(k) = \hat{A}(k-1)$$
$$P^-(k) = P(k-1) + Q$$

**② 量测更新——通道 1（总是执行）：**

$$K_1(k) = \frac{P^-(k)}{P^-(k) + R_1}$$
$$\hat{A}^{(1)}(k) = \hat{A}^-(k) + K_1(k) \cdot \bigl[z_1(k) - \hat{A}^-(k)\bigr]$$
$$P^{(1)}(k) = \bigl[1 - K_1(k)\bigr] \cdot P^-(k)$$

**③ 量测更新——通道 2（有 $V_{PV}$ 传感器时执行）：**

$$K_2(k) = \frac{P^{(1)}(k)}{P^{(1)}(k) + R_2}$$
$$\hat{A}^{(2)}(k) = \hat{A}^{(1)}(k) + K_2(k) \cdot \bigl[z_2(k) - \hat{A}^{(1)}(k)\bigr]$$
$$P(k) = \bigl[1 - K_2(k)\bigr] \cdot P^{(1)}(k)$$

**④ 约束投影：**

$$\hat{A}(k) = \text{clip}\!\bigl(\hat{A}^{(2)}(k),\; 0,\; 1\bigr)$$

稳态时 $P(k)$ 趋于稳定值 $P_{ss} = Q \cdot R_{fused}/(Q + R_{fused})$，卡尔曼增益趋于常数。

---

#### 11.5.5 【重要】噪声方差估计的陷阱与正确方法

##### ▶ 错误根源：用信号方差代替测量噪声方差

**错误做法（导致 $\hat{A} \to 0.5$ 的根因）：**

```
R1_hat = EMA( (z1 - z1_bar)² )   ← 错误！
```

`z1_bar` 是 $z_1$ 的时间均值，`(z1 - z1_bar)²` 衡量的是 $z_1$ **总体波动幅度**，而非传感器噪声。

**收敛到 0.5 的完整推导：**

辐照度随时间变化时，$z_1 = \text{sat}(\rho)$ 在 $[0,1]$ 范围游走，其均值约为 0.5，方差约为 0.1～0.25：

$$\hat{R}_1 \approx \text{Var}(z_1) \approx 0.1 \quad \text{（远大于真实传感器噪声 } \sim 10^{-4}\text{）}$$

代入稳态卡尔曼增益（$Q = 10^{-4}$，$\hat{R}_1 = 0.1$）：

$$P_{ss} = \frac{Q \cdot \hat{R}_1}{Q + \hat{R}_1} \approx Q = 10^{-4}, \quad K_{1,ss} = \frac{P_{ss}}{P_{ss} + \hat{R}_1} \approx \frac{10^{-4}}{0.1} \approx 0.001$$

**卡尔曼增益趋近于零**，滤波器几乎不再更新，$\hat{A}$ 被冻结在初值 0.5 处。

---

##### ▶ 方案 A：使用固定 $R$（推荐，简单可靠）

$R_1$ 和 $R_2$ 反映的是**传感器硬件噪声**，而非信号变化量，应根据器件规格选取：

$$R_1 = \left(\frac{\sigma_{I_{PV}}}{I_{crit,nom}}\right)^2, \quad R_2 = \left(\frac{\sigma_{V_{PV}}}{V_{CCM,nom} - V_{DCM,nom}}\right)^2$$

| 传感器规格 | 典型 $R$ 值 |
|-----------|-----------|
| 电流传感器精度 ±1%，$I_{crit}=2.5\,\text{A}$ | $R_1 = (0.025/2.5)^2 = 10^{-4}$ |
| 电压传感器精度 ±0.5%，$\Delta V = 80\,\text{V}$ | $R_2 = (0.4/80)^2 = 2.5 \times 10^{-5}$ |

**优点：** 无收敛问题，计算量最小，参数物理含义明确。

---

##### ▶ 方案 B：Sage-Husa 在线估计（正确的自适应方法）

若确需在线估计 $R$，**必须用卡尔曼创新量**（预测残差），而不是信号均值偏差：

$$\varepsilon_1(k) = z_1(k) - \hat{A}^-(k) \quad \text{（对模型预测的残差，而非对均值的偏差）}$$

创新量理论方差为 $S_1(k) = P^-(k) + R_1$，因此：

$$\hat{R}_1(k) = (1-\mu)\,\hat{R}_1(k-1) + \mu\,\bigl[\varepsilon_1^2(k) - P^-(k)\bigr]$$

$$\hat{R}_1(k) = \max\!\bigl(\hat{R}_1(k),\; R_{1,min}\bigr)$$

**与错误方法的关键区别：**

| 方法 | 参考基准 | 测量的是什么 | 结果 |
|------|---------|------------|------|
| 错误（用 $z_{1,bar}$） | 信号历史均值 | 信号总变化量（含真实工况变化） | $\hat{R}$ 虚大 → 增益归零 |
| 正确（Sage-Husa） | 模型预测值 | 模型无法解释的残差（真实噪声） | $\hat{R}$ 准确 → 增益稳定 |

当 $A_{true}$ 真正变化时，残差变大，但 $P^-(k)$ 也同步增大（过程噪声 $Q$ 在预测步中积累），两者相消，$\hat{R}_1$ 不会虚高。

---

#### 11.5.6 创新量监测与异常检测

**创新量（Innovation）定义：**

$$\varepsilon_1(k) = z_1(k) - \hat{A}^-(k) \quad \text{（通道 1 残差）}$$
$$\varepsilon_2(k) = z_2(k) - \hat{A}^{(1)}(k) \quad \text{（通道 2 残差，若可用）}$$

**正常情况：** $\varepsilon_1$ 和 $\varepsilon_2$ 均在 $\pm 3\sqrt{R_i}$ 范围内随机波动。

**异常诊断：**

| 异常现象 | 可能原因 | 处置措施 |
|----------|----------|---------|
| $|\varepsilon_1|$ 持续偏大（$> 3\sqrt{R_1}$ 超过 10 个周期） | 电感 $L$ 偏差大 | 触发第 12 节的电感在线估计，增大 $Q$ |
| $|\varepsilon_2|$ 持续偏大 | $V_{PV}$ 传感器故障或增益漂移 | 降低 $w_2$，增大 $R_2$ |
| $\varepsilon_1$ 和 $\varepsilon_2$ 同向持续偏大 | 工作状态突变（如云遮） | 临时增大 $Q$，加快收敛 |

**创新量方差的期望值：** 若模型正确，$E[\varepsilon_i^2] \approx P^-(k) + R_i$，可与计算值比对来判断一致性。

---

#### 11.5.7 动态 Q 调节（追踪突变工况）

辐照度突变（如云遮）时，$A$ 会在几十毫秒内快速变化，固定 $Q$ 的滤波器响应会偏慢。采用**残差驱动的自适应 Q**：

$$Q_{adapt}(k) = Q_{base} + \lambda \cdot \varepsilon_1^2(k)$$

其中 $\lambda$ 为自适应增益（典型值 0.01～0.1）。当创新量突然变大时，$Q$ 自动增大，卡尔曼增益 $K$ 随之增大，滤波器跟踪速度加快。

---

#### 11.5.8 修正后的完整算法伪代码

```python
# ═══════════════════════════════════════════════════════════
#  方案 A：固定 R（推荐）
#  R 由硬件规格决定，不随信号变化，无收敛到 0.5 的问题
# ═══════════════════════════════════════════════════════════
# 硬件参数（根据实际器件规格填写）
sigma_I  = 0.025        # 电流传感器噪声标准差 (A)
sigma_V  = 0.4          # 电压传感器噪声标准差 (V)
I_crit_nom  = 2.5       # 额定临界电流 (A)，用于归一化
dV_nom      = 80.0      # 额定 (V_CCM - V_DCM) 区间 (V)

R1 = (sigma_I  / I_crit_nom) ** 2   # = 1e-4
R2 = (sigma_V  / dV_nom)     ** 2   # = 2.5e-5
Q_base   = 1e-5     # 稳态过程噪声（比 R 小一个量级，确保有效增益）
lambda_q = 0.05     # 突变响应系数

# 初始化
A_hat = 0.5
P     = 0.25        # 初始协方差（最大不确定性）

def observer_update_fixedR(D, I_PV, V_bus, V_PV_meas=None):
    global A_hat, P

    # ── 模型预测 ──────────────────────────────────────
    k_p    = 2 * L * f * I_PV
    V_CCM  = (1 - D) * V_bus
    V_DCM  = k_p * V_bus / (D**2 * V_bus + k_p) if (D**2 * V_bus + k_p) > 0 else V_CCM
    I_crit = D * (1 - D) * V_bus / (2 * L * f)

    # ── 通道 1 观测 ───────────────────────────────────
    z1 = min(max(I_PV / I_crit, 0), 1) if I_crit > 0 else 1.0

    # ── 预测步（创新量用于 Q 自适应）────────────────────
    eps1   = z1 - A_hat                        # 创新量（对预测值）
    Q      = Q_base + lambda_q * eps1**2       # 突变时自动加大 Q
    P_pred = P + Q

    # ── 量测更新：通道 1 ─────────────────────────────
    K1     = P_pred / (P_pred + R1)
    A_hat1 = A_hat + K1 * eps1
    P1     = (1 - K1) * P_pred

    # ── 量测更新：通道 2（有 V_PV 传感器时）──────────
    if V_PV_meas is not None and abs(V_CCM - V_DCM) > 1.0:
        z2     = min(max((V_PV_meas - V_DCM) / (V_CCM - V_DCM), 0), 1)
        K2     = P1 / (P1 + R2)
        A_hat2 = A_hat1 + K2 * (z2 - A_hat1)
        P      = (1 - K2) * P1
    else:
        A_hat2 = A_hat1
        P      = P1

    A_hat    = min(max(A_hat2, 0), 1)
    V_PV_hat = A_hat * V_CCM + (1 - A_hat) * V_DCM
    return A_hat, V_PV_hat, P

# ═══════════════════════════════════════════════════════════
#  方案 B：Sage-Husa 自适应 R（用创新量估计，非信号均值）
# ═══════════════════════════════════════════════════════════
R1_sh = 1e-4;  R2_sh = 2.5e-5   # 初始值（同硬件规格）
R1_min = 1e-5; R2_min = 5e-6    # 下限（防止过度自信）
mu_sh  = 0.02                    # Sage-Husa 遗忘因子

def observer_update_sageHusa(D, I_PV, V_bus, V_PV_meas=None):
    global A_hat, P, R1_sh, R2_sh

    k_p    = 2 * L * f * I_PV
    V_CCM  = (1 - D) * V_bus
    V_DCM  = k_p * V_bus / (D**2 * V_bus + k_p)
    I_crit = D * (1 - D) * V_bus / (2 * L * f)
    z1     = min(max(I_PV / I_crit, 0), 1) if I_crit > 0 else 1.0

    eps1   = z1 - A_hat
    Q      = Q_base + lambda_q * eps1**2
    P_pred = P + Q

    # ── Sage-Husa 更新 R1（用创新量，而非均值偏差）────
    #    期望: E[eps1²] = P_pred + R1  →  R1 = E[eps1²] - P_pred
    R1_sh = (1 - mu_sh) * R1_sh + mu_sh * (eps1**2 - P_pred)
    R1_sh = max(R1_sh, R1_min)     # 防止为负或过小

    K1     = P_pred / (P_pred + R1_sh)
    A_hat1 = A_hat + K1 * eps1
    P1     = (1 - K1) * P_pred

    if V_PV_meas is not None and abs(V_CCM - V_DCM) > 1.0:
        z2     = min(max((V_PV_meas - V_DCM) / (V_CCM - V_DCM), 0), 1)
        eps2   = z2 - A_hat1
        R2_sh  = (1 - mu_sh) * R2_sh + mu_sh * (eps2**2 - P1)
        R2_sh  = max(R2_sh, R2_min)
        K2     = P1 / (P1 + R2_sh)
        A_hat2 = A_hat1 + K2 * eps2
        P      = (1 - K2) * P1
    else:
        A_hat2 = A_hat1
        P      = P1

    A_hat    = min(max(A_hat2, 0), 1)
    V_PV_hat = A_hat * V_CCM + (1 - A_hat) * V_DCM
    return A_hat, V_PV_hat, P
```

---

#### 11.5.9 三种方案的稳态增益对比（消除 A_hat→0.5 问题的关键）

以 $Q=10^{-5}$，$R_1=10^{-4}$ 为例，验证稳态增益是否合理：

$$P_{ss} = \frac{Q}{2} + \sqrt{\frac{Q^2}{4} + Q R_1} = \frac{10^{-5}}{2} + \sqrt{\frac{10^{-10}}{4} + 10^{-9}} \approx 9.5 \times 10^{-5}$$

$$K_{1,ss} = \frac{P_{ss}}{P_{ss} + R_1} = \frac{9.5\times10^{-5}}{9.5\times10^{-5} + 10^{-4}} \approx 0.49$$

| 方法 | $\hat{R}_1$ 的量级 | $K_{1,ss}$ | $\hat{A}$ 行为 |
|------|--------------------|-----------|----------------|
| ❌ 错误（$z_1 - \bar{z}_1$） | $\sim 0.1$（信号方差） | $\approx 0.001$ | **冻结在 0.5** |
| ✅ 固定 $R$（方案 A） | $10^{-4}$（硬件噪声） | $\approx 0.49$ | 正常跟踪真实 $A$ |
| ✅ Sage-Husa（方案 B） | 自动收敛到 $\sim 10^{-4}$ | $\approx 0.49$ | 正常跟踪，且自适应 |

> **结论：** 错误方法使 $\hat{R}_1$ 虚高约 **1000 倍**，导致增益 **缩小 1000 倍**，$\hat{A}$ 几乎不更新。固定 $R$ 或 Sage-Husa 方法均可彻底消除此问题。

#### 11.5.10 收敛性分析

**稳态卡尔曼增益：** 令 $P(k) = P(k-1) = P_{ss}$，解方程：

$$P_{ss} = \frac{Q}{2} + \sqrt{\frac{Q^2}{4} + Q \cdot R_{fused}}$$

其中 $R_{fused} = R_1 R_2/(R_1+R_2)$（两通道等效方差）。

**稳态增益：** $K_{ss} = P_{ss}/(P_{ss} + R_{fused})$

**时间常数（收敛速度）：** 从错误初值恢复到稳态需要约 $\tau = 1/(K_{ss} \cdot f_s)$ 秒（$f_s$ 为控制频率）。

**数值示例：** $Q=10^{-4}$，$R_1=0.04$，$R_2=0.01$，$R_{fused}=0.008$

$$P_{ss} \approx 0.027, \quad K_{ss} \approx 0.77, \quad \tau \approx \frac{1}{0.77 \times 10000} \approx 0.13\,\text{ms}$$

表明在典型 10kHz 控制频率下，**约 1.3 个控制周期内完成收敛**，响应速度远快于工况变化。

---

#### 11.5.11 方法对比总结

| 指标 | 方法一（sat） | 方法二（clip） | 方法三A（固定 R） | 方法三B（Sage-Husa） |
|------|------------|-------------|----------------|------------------|
| 需要 $V_{PV}$ 传感器 | 否 | 是 | 可选 | 可选 |
| 收敛到 0.5 的风险 | 无 | 无 | **无** | **无（用创新量）** |
| 抗测量噪声 | 差（无滤波） | 差（无滤波） | 好（Kalman 滤波） | 好（自适应最优） |
| 参数不确定鲁棒性 | 弱 | 中 | 中（R 固定） | **强（R 自适应）** |
| 突变响应速度 | 快（单步） | 快（单步） | 可调（$Q$） | 可调（$Q$） |
| 异常检测能力 | 无 | 无 | 有（创新量） | **有（创新量+R监测）** |
| 计算量 | 极低 | 低 | 低 | 低 |
| 推荐场景 | 快速验证 | 有传感器简单控制 | **工程首选** | 传感器特性未知时 |

---

### 11.6 平滑过渡：sigmoid 软函数

为避免 $A=\text{sat}(\rho)$ 在 $\rho=1$ 处的斜率突变，可替换为 sigmoid 软函数：

$$A_{soft} = \frac{1}{1 + e^{-k(\rho - 1)}}$$

其中 $k$ 为陡度参数：
- $k$ 越大，越接近硬切换（$k \to \infty$ 等效为 sat）
- $k$ 越小，过渡越平缓

| $\rho$ | $k=5$（较硬） | $k=2$（平缓） | sat（最硬） |
|--------|--------------|--------------|------------|
| 0.2 | 0.047 | 0.165 | 0.200 |
| 0.5 | 0.119 | 0.269 | 0.500 |
| 1.0 | 0.500 | 0.500 | 1.000 |
| 1.5 | 0.881 | 0.731 | 1.000 |
| 2.0 | 0.953 | 0.835 | 1.000 |

---

### 11.7 完整观测器框图

```
 输入量: D, I_PV, V_bus, [V_PV_meas（可选）]
      |
      v
 ┌────────────────────────────────────┐
 │         模型预测层                 │
 │  V_CCM = (1-D)·V_bus              │
 │  V_DCM = 2Lf·I·V_bus             │
 │          ──────────────           │
 │          D²·V_bus + 2Lf·I        │
 └──────────────┬─────────────────── ┘
                │
      ┌─────────┴──────────┐
      │                    │
      v                    v
 ┌─────────────┐    ┌──────────────────────┐
 │  电流比率    │    │  电压残差（可选）      │
 │  先验估计    │    │  后验校正             │
 │             │    │                      │
 │ I_crit =    │    │     V_meas - V_DCM   │
 │ D(1-D)Vbus │    │ A = ───────────────  │
 │ ─────────── │    │     V_CCM - V_DCM    │
 │    2Lf      │    │    clip to [0,1]     │
 │             │    │                      │
 │ A_prior =   │    └──────────┬───────────┘
 │ sat(I/Icrit)│               │ w_V
 └──────┬──────┘               │
        │ w_ρ                  │
        └──────────┬───────────┘
                   │
                   v
           ┌───────────────┐
           │  加权融合      │
           │  A = wρ·Ap    │
           │    + wV·Av    │
           └───────┬───────┘
                   │
                   v
           ┌───────────────┐
           │  低通滤波      │
           │  Â(k) = (1-α) │
           │  ·Â(k-1)+α·A  │
           └───────┬───────┘
                   │ Â, B=1-Â
                   v
           ┌───────────────────────────────┐
           │  融合估算                      │
           │  V̂_PV = Â·V_CCM + B̂·V_DCM  │
           └───────────────────────────────┘
```

---

### 11.8 数值验证（接续第 10 节参数）

**参数：** $V_{bus}=400\,\text{V}$，$D=0.5$，$L=1\,\text{mH}$，$f=20\,\text{kHz}$

已知：$I_{crit}=2.5\,\text{A}$，$V_{CCM}=200\,\text{V}$

| $I_{PV}$ | $\rho$ | $A$ | $B$ | $V_{DCM}$ | $\hat{V}_{PV}=A{\cdot}V_{CCM}+B{\cdot}V_{DCM}$ |
|---------|--------|-----|-----|-----------|--------------------------------------------------|
| 3.0 A | 1.20 | **1.00** | 0.00 | 171.4 V | **200.0 V**（纯 CCM） |
| 2.5 A | 1.00 | **1.00** | 0.00 | 166.7 V | **200.0 V**（临界） |
| 1.5 A | 0.60 | **0.60** | 0.40 | 130.4 V | 172.2 V |
| 1.0 A | 0.40 | **0.40** | 0.60 | 100.0 V | 140.0 V |
| 0.5 A | 0.20 | **0.20** | 0.80 | 66.7 V | 93.3 V |
| 0.1 A | 0.04 | **0.04** | 0.96 | 16.0 V | 23.4 V |

> **注：** 当 $I_{PV} \geq I_{crit}$ 时，$A=1$ 且 $\hat{V}_{PV} = V_{CCM} = 200\,\text{V}$，与 CCM 精确公式一致。
> 当 $I_{PV} < I_{crit}$ 时，融合值介于两模型之间，随电流降低平滑过渡到 DCM 模型。

---

### 11.9 单独使用 DCM 公式 vs 融合观测器的对比

| 条件 | 硬切换（传统方法） | 融合观测器 |
|------|-----------------|-----------|
| CCM/DCM 判断 | 需要显式 if-else 判断 | 自动加权，无需判断 |
| 边界处行为 | 可能出现跳变 | 平滑连续过渡 |
| 参数不确定性（L、f 误差） | 切换点偏移，误判模式 | 误差分摊到两模型，鲁棒性强 |
| 计算复杂度 | 低 | 低（仅多一次加权计算） |
| 需要 V_PV 传感器 | 否 | 否（方法一）；可选（方法三） |

---

### 11.10 由 V_PV 反算占空比 D（利用观测器结果 A、B）

#### 11.10.1 问题建模

已知目标 PV 电压 $V_{PV}^*$（来自 MPPT）、当前观测到的 $A$、$B=1-A$、$I_{PV}$，求应设置的占空比 $D$，使融合模型的输出恰好等于目标电压：

$$A \cdot (1-D) V_{bus} + B \cdot \frac{2Lf \cdot I_{PV} \cdot V_{bus}}{D^2 V_{bus} + 2Lf \cdot I_{PV}} = V_{PV}^*$$

令 $k = 2Lf \cdot I_{PV}$，这是一个关于 $D$ 的**非线性方程**，存在三种求解策略。

---

#### 11.10.2 方法一：占空比插值（最简，推荐实时控制）

**思路：** 对两种模式的逆函数（即 D 的反算公式）直接加权，与观测器的前向融合对称。

$$D_{CCM}^* = 1 - \frac{V_{PV}^*}{V_{bus}}$$

$$D_{DCM}^* = \sqrt{\frac{2Lf \cdot I_{PV} \cdot (V_{bus} - V_{PV}^*)}{V_{PV}^* \cdot V_{bus}}}$$

$$\boxed{\hat{D} = A \cdot D_{CCM}^* + B \cdot D_{DCM}^*}$$

**边界一致性验证：**

- $A=1$：$\hat{D} = D_{CCM}^*$，精确还原 CCM 公式 ✓
- $A=0$：$\hat{D} = D_{DCM}^*$，精确还原 DCM 公式 ✓
- $\rho=1$（临界点）：可证 $D_{CCM}^* = D_{DCM}^*$，故插值在边界处无跳变 ✓

**误差分析：**
该方法对融合模型 $F(D) = A \cdot V_{CCM}(D) + B \cdot V_{DCM}(D)$ 作了一阶近似，在 $A$ 接近 0 或 1 时误差可忽略，在 $A \approx 0.5$（深度过渡区）时引入少量误差，可用方法三修正。

---

#### 11.10.3 方法二：精确反算——三次方程解析解

将目标方程两边乘以 $(D^2 V_{bus} + k)$，展开整理后得到关于 $D$ 的**三次方程**：

$$\boxed{A V_{bus} \cdot D^3 + (V_{PV}^* - A V_{bus}) \cdot D^2 + Ak \cdot D - k \cdot \frac{V_{bus} - V_{PV}^*}{V_{bus}} = 0}$$

其中 $k = 2Lf \cdot I_{PV}$。

**边界验证：**

| $A$ | 三次方程退化为 | 解 |
|-----|-----------|-----|
| $A=1$ | $V_{bus}D^3+(V^*-V_{bus})D^2+kD-k(1-V^*/V_{bus})=0$ | 因式分解得 $D=1-V^*/V_{bus}$ ✓ |
| $A=0$ | $V^*D^2 - k(1-V^*/V_{bus})=0$ | $D=\sqrt{k(V_{bus}-V^*)/(V^*V_{bus})}$ ✓ |

**数值求根：** 三次方程在 $D \in (0,1)$ 范围内有且仅有一个实数根（因为 $F(D)$ 单调递减），可用 Cardano 公式或直接数值求解。

---

#### 11.10.4 方法三：牛顿-拉夫森迭代（精度与速度兼顾）

**定义残差函数：**

$$F(D) = A(1-D)V_{bus} + \frac{BkV_{bus}}{D^2 V_{bus} + k} - V_{PV}^*$$

**导数（单调递减，保证收敛）：**

$$F'(D) = -AV_{bus} - \frac{2BkV_{bus}^2 \cdot D}{(D^2 V_{bus} + k)^2}$$

注意 $F'(D) < 0$ 恒成立，即 $F(D)$ 关于 $D$ 单调递减，牛顿法**无条件收敛**。

**迭代格式：**

$$D_{n+1} = D_n - \frac{F(D_n)}{F'(D_n)}$$

**初值选取：** 以方法一的插值结果作为 $D_0$，通常仅需 **1～2 次迭代**即可达到 $10^{-6}$ 精度。

**完整算法：**
```
输入: V_pv_target, A, B, I_PV, V_bus, L, f
k = 2·L·f·I_PV

// 初始猜测（方法一插值）
D_ccm = 1 - V_pv_target / V_bus
D_dcm = sqrt(k * (V_bus - V_pv_target) / (V_pv_target * V_bus))
D = A * D_ccm + B * D_dcm

// Newton-Raphson 迭代（通常 1~2 次）
repeat:
    V_ccm_d = (1 - D) * V_bus
    V_dcm_d = k * V_bus / (D^2 * V_bus + k)
    F   = A * V_ccm_d + B * V_dcm_d - V_pv_target
    dF  = -A * V_bus - 2*B*k*V_bus^2*D / (D^2*V_bus + k)^2
    D   = clip(D - F/dF, 0, 1)
until |F| < tolerance

输出: D
```

---

#### 11.10.5 三种方法的对比

| 方法 | 计算量 | 精度 | 适用场景 |
|------|--------|------|---------|
| **插值法**（方法一） | 极低（两次算术运算） | 近似，$A$ 接近 0/1 时精确 | 实时控制主循环，对精度要求不高 |
| **三次方程**（方法二） | 中（Cardano 或数值根） | 精确 | 离线分析、参数整定 |
| **牛顿迭代**（方法三） | 低（1~2 次迭代） | 精确（可达任意精度） | 需要精确 D 的实时控制 |

---

#### 11.10.6 数值验证（续第 10 节参数）

**参数：** $V_{bus}=400\,\text{V}$，$I_{PV}=1.0\,\text{A}$，$L=1\,\text{mH}$，$f=20\,\text{kHz}$

由第 10 节知：$I_{crit}=2.5\,\text{A}$，$\rho=0.4$，故 $A=0.4$，$B=0.6$

$$k = 2 \times 0.001 \times 20000 \times 1.0 = 40$$

**目标：** $V_{PV}^* = 140\,\text{V}$（融合模型在此状态下的输出，见 11.8 节表格）

**方法一（插值法）：**

$$D_{CCM}^* = 1 - \frac{140}{400} = 0.650$$

$$D_{DCM}^* = \sqrt{\frac{40 \times (400-140)}{140 \times 400}} = \sqrt{\frac{10400}{56000}} = \sqrt{0.1857} = 0.4309$$

$$\hat{D}_{interp} = 0.4 \times 0.650 + 0.6 \times 0.4309 = 0.260 + 0.259 = \mathbf{0.519}$$

**方法三（牛顿法，从 $D_0=0.519$ 开始）：**

第 1 次迭代：
$$F(0.519) = 0.4(1-0.519)\times400 + \frac{0.6\times40\times400}{0.519^2\times400+40} - 140$$
$$= 0.4\times192.4 + \frac{9600}{107.9+40} - 140 = 76.96 + 64.93 - 140 = +1.89$$

$$F'(0.519) = -0.4\times400 - \frac{2\times0.6\times40\times400^2\times0.519}{(147.9)^2} = -160 - \frac{3988}{21874} \approx -160 - 182.3 = -342.3$$

$$D_1 = 0.519 - \frac{1.89}{-342.3} = 0.519 + 0.0055 = \mathbf{0.5245}$$

第 2 次验证（$D=0.5245$）：误差 $|F| < 0.02\,\text{V}$，收敛。

> **结论：** 插值法得 $D=0.519$，牛顿法精确值约 $D=0.5245$，误差约 1%。在实时控制中插值法已足够；对精度要求高时用牛顿法一次校正即可。

---

#### 11.10.7 在 MPPT 闭环控制中的完整流程

```
每个控制周期:

[观测步]
1. 采样: I_PV(k), V_bus(k), 当前 D(k)
2. 计算: V_CCM = (1-D)·V_bus
          k     = 2Lf·I_PV
          V_DCM = k·V_bus / (D²·V_bus + k)
          I_crit= D(1-D)·V_bus / (2Lf)
          A     = sat(I_PV / I_crit)
          B     = 1 - A
3. 输出: V̂_PV = A·V_CCM + B·V_DCM  ← 当前 PV 电压估算

[MPPT 步]
4. 由 V̂_PV 和 P̂_PV = V̂_PV·I_PV 更新最大功率点追踪
5. 得到新的目标电压 V_PV*(k+1)

[控制步]
6. D_ccm = 1 - V_PV* / V_bus
   D_dcm = sqrt(k·(V_bus - V_PV*) / (V_PV*·V_bus))
   D_new = A·D_ccm + B·D_dcm        ← 插值反算（可选牛顿校正）
   D(k+1) = clip(D_new, D_min, D_max)
```

---

## 12. 硬件参数偏差的修正方法

### 12.1 误差来源分类

实际系统中，以下三类误差会导致 CCM/DCM 判断失准和 V_PV/D 计算偏差：

| 误差来源 | 影响量 | 典型偏差幅度 |
|----------|--------|-------------|
| **电流传感器增益/偏置**（CT 比差、霍尔偏移） | $I_{PV}$，进而影响 $I_{crit}$、$A$、$B$ | ±2%～±5% |
| **母线电压测量误差**（分压比容差） | $V_{bus}$，影响 $V_{CCM}$、$V_{DCM}$ | ±0.5%～±2% |
| **电感实际值偏差**（制造误差、温度、电流饱和） | $I_{crit}$、$D_{DCM}$ | ±10%～±30% |
| **死区时间 $t_d$**（防直通保护） | 有效占空比 $D_{eff} \neq D_{cmd}$ | 0.5%～2%（相对占空比） |
| **二极管压降 $V_D$、开关导通压降** | 等效 $V_{bus}$ 减小 | 0.5 V ～ 2 V |

---

### 12.2 有效占空比修正（死区与压降补偿）

**死区造成的占空比损失：**

开关管每个周期损失导通时间 $t_d$（死区期间体二极管导通，引入负压），有效占空比为：

$$D_{eff} = D_{cmd} - t_d \cdot f$$

**考虑二极管压降 $V_D$ 和导通电阻 $R_{on}$ 的修正模型：**

CCM 稳态伏秒平衡（修正后）：

$$V_{PV} \cdot D_{eff} = (V_{bus} - V_D - I_{PV} \cdot R_{on}) \cdot (1 - D_{eff})$$

等效母线电压：

$$V_{bus,eff} = V_{bus} - V_D - I_{PV} \cdot R_{on}$$

$$\boxed{D_{eff} = D_{cmd} - t_d f, \quad V_{bus,eff} = V_{bus} - V_D - I_{PV} R_{on}}$$

后续所有公式中，用 $D_{eff}$ 替换 $D$，$V_{bus,eff}$ 替换 $V_{bus}$。

---

### 12.3 传感器增益与偏置修正（静态校准）

设传感器模型：

$$I_{PV,meas} = k_I \cdot I_{PV,true} + b_I$$
$$V_{bus,meas} = k_V \cdot V_{bus,true} + b_V$$

**利用 CCM 工况进行传感器标定：**

当 $A \approx 1$（CCM），若同时有 $V_{PV}$ 传感器，稳态时理论上满足：

$$\frac{V_{PV,meas}}{V_{bus,meas}} = 1 - D_{eff}$$

定义静态增益误差因子：

$$\boxed{\gamma_{cal} = \frac{V_{PV,meas}}{(1-D_{eff}) \cdot V_{bus,meas}}}$$

- $\gamma_{cal} = 1$：传感器无误差
- $\gamma_{cal} \neq 1$：存在综合增益偏差（电感、传感器、压降等）

将 $\gamma_{cal}$ 用于后续计算，将所有模型输出乘以修正因子：

$$\hat{V}_{PV,corrected} = \gamma_{cal}^{-1} \cdot \hat{V}_{PV,raw}$$

或等价地，对模型参数进行等效修正：

$$L_{eff} = \gamma_{cal}^2 \cdot L_{nom}$$

---

### 12.4 在线电感自适应估计

电感是影响最大且随工况变化（温度升高→电感减小，电流增大→磁芯饱和→电感进一步减小）的参数。

**DCM 工况下利用 V_PV 反算有效电感：**

由 DCM 平均电流公式反解 $L$：

$$I_{PV} = \frac{V_{PV} \cdot D_{eff}^2 \cdot V_{bus,eff}}{2 \hat{L} f (V_{bus,eff} - V_{PV})}$$

$$\boxed{\hat{L}_{est}(k) = \frac{V_{PV,meas} \cdot D_{eff}^2 \cdot V_{bus,eff}}{2f \cdot I_{PV,meas} \cdot (V_{bus,eff} - V_{PV,meas})}}$$

**条件：** 需要 $V_{PV}$ 传感器，且 $B(k) > B_{th}$（确保在 DCM 工况下更新）。

**指数加权平均（抑制噪声，追踪缓慢变化）：**

$$\hat{L}(k) = (1-\beta) \cdot \hat{L}(k-1) + \beta \cdot \hat{L}_{est}(k), \quad \beta \in (0.001,\, 0.05)$$

$\beta$ 的选择权衡：$\beta$ 小则抗噪强、追踪慢；$\beta$ 大则响应快、受噪声影响大。

**无 V_PV 传感器时的替代方案：**

利用电感电流峰值 $I_{peak}$（若有峰值电流采样）：

$$\hat{L}_{est} = \frac{V_{PV,est} \cdot D_{eff}}{I_{peak} \cdot f}$$

其中 $V_{PV,est}$ 来自上一周期的融合估算值（自举迭代）。

---

### 12.5 电流传感器误差的在线修正

**利用 CCM/DCM 边界作为校准基准：**

当系统处于 CCM/DCM 临界状态时（$A \approx 0.5$），理论上：

$$I_{PV,true} = I_{crit} = \frac{D_{eff}(1-D_{eff}) \cdot V_{bus,eff}}{2 \hat{L} f}$$

若此时同时已知 $\hat{L}$ 和测量值 $I_{PV,meas}$，可估计传感器增益误差：

$$\hat{k}_I = \frac{I_{PV,meas}}{I_{crit,calc}}$$

**更新传感器校正因子（低速更新）：**

$$\hat{k}_I(k) = (1-\eta) \cdot \hat{k}_I(k-1) + \eta \cdot \frac{I_{PV,meas}}{I_{crit,calc}(k)}, \quad \eta \ll 1$$

校正后电流：$I_{PV,corr} = I_{PV,meas} / \hat{k}_I$

---

### 12.6 带修正的融合观测器（完整方程组）

整合上述修正后，观测器方程组更新为：

**Step 1 — 预处理（每周期）：**

$$D_{eff} = D_{cmd} - t_d f$$
$$V_{bus,eff} = V_{bus,meas} / \hat{k}_V - V_D - I_{PV,corr} \cdot R_{on}$$
$$I_{PV,corr} = I_{PV,meas} / \hat{k}_I$$

**Step 2 — 模型预测：**

$$k_{param} = 2 \hat{L} f \cdot I_{PV,corr}$$
$$V_{CCM} = (1 - D_{eff}) \cdot V_{bus,eff}$$
$$V_{DCM} = \frac{k_{param} \cdot V_{bus,eff}}{D_{eff}^2 \cdot V_{bus,eff} + k_{param}}$$

**Step 3 — 状态融合：**

$$I_{crit} = \frac{D_{eff}(1-D_{eff}) \cdot V_{bus,eff}}{2 \hat{L} f}$$
$$A = \text{sat}\!\left(\frac{I_{PV,corr}}{I_{crit}}\right), \quad B = 1-A$$
$$\hat{V}_{PV} = A \cdot V_{CCM} + B \cdot V_{DCM}$$

**Step 4 — 参数自适应更新（低速，条件触发）：**

$$\text{若 } B > 0.5 \text{ 且有 } V_{PV,meas}: \quad \hat{L}(k) \leftarrow \text{EMA}\!\left(\frac{V_{PV,meas} D_{eff}^2 V_{bus,eff}}{2f I_{PV,corr}(V_{bus,eff}-V_{PV,meas})}\right)$$

$$\text{若 } |A-0.5| < 0.1 \text{（近边界）}: \quad \hat{k}_I(k) \leftarrow \text{EMA}\!\left(\frac{I_{PV,meas}}{I_{crit}}\right)$$

$$\text{若 } A > 0.9 \text{ 且有 } V_{PV,meas}: \quad \gamma_{cal}(k) \leftarrow \text{EMA}\!\left(\frac{V_{PV,meas}}{V_{CCM}}\right)$$

---

### 12.7 修正系统框图

```
        硬件输入
  D_cmd ──────────────────┐
  I_PV_meas ──┐           │
  V_bus_meas ─┤           │
  V_PV_meas ──┘(可选)     │
              │            │
              v            v
    ┌─────────────────┐  ┌────────────────┐
    │  传感器校正层    │  │  死区/压降补偿  │
    │  I_corr=I/k_I   │  │  D_eff=D-td·f  │
    │  V_corr=V/k_V   │  │  Vbus_eff=Vbus │
    │                 │  │    -VD-I·Ron   │
    └────────┬────────┘  └──────┬─────────┘
             │                  │
             └────────┬─────────┘
                      │
                      v
          ┌───────────────────────┐
          │    自适应参数层        │
          │  L̂, k̂_I, γ_cal       │
          │  (慢速 EMA 更新)       │
          └───────────┬───────────┘
                      │
                      v
          ┌───────────────────────┐
          │    融合观测器核心      │
          │  V_CCM, V_DCM 预测    │
          │  A = sat(I_corr/Icrit)│
          │  V̂_PV = A·VCCM+B·VDCM│
          └───────────┬───────────┘
                      │
              ┌───────┴────────┐
              v                v
       V̂_PV 估算           误差反馈
       → MPPT              → 参数更新
       → D 反算
```

---

### 12.8 各修正方法的优先级与条件

| 修正项 | 是否需要 V_PV 传感器 | 更新频率 | 优先级 |
|--------|-------------------|---------|--------|
| 死区补偿 $t_d$ | 否（固定参数） | 离线一次性 | ★★★★★ |
| 压降补偿 $V_D$、$R_{on}$ | 否（固定参数） | 离线一次性 | ★★★★☆ |
| 电流传感器校正 $\hat{k}_I$ | 可选（边界法） | 慢速在线 | ★★★★☆ |
| 电感在线估计 $\hat{L}$ | 是（DCM 下） | 中速在线 | ★★★☆☆ |
| 综合增益校正 $\gamma_{cal}$ | 是（CCM 下） | 慢速在线 | ★★★☆☆ |

> **建议实施顺序：**
> 1. 先完成死区和压降的**固定参数补偿**（离线测量后写入）
> 2. 系统上线后启用**电流传感器在线校正**（利用 CCM/DCM 边界）
> 3. 若 V_PV 有传感器，同时启用**电感在线估计**（DCM 工况时）
> 4. 全部参数稳定后，$\hat{L}$ 和 $\hat{k}_I$ 可冻结，转为**静态修正表**

---

## 13. 总结

**模型公式汇总：**

| 场景 | 正向（V_PV） | 反算（→ D） | 适用条件 |
|------|------------|-------------|----------|
| CCM | $(1-D_{eff}) \cdot V_{bus,eff}$ | $1 - V_{PV}/V_{bus,eff}$ | $I_{corr} \geq I_{crit}$ |
| DCM | $\dfrac{k \cdot V_{bus,eff}}{D_{eff}^2 V_{bus,eff} + k}$ | $\sqrt{\dfrac{k(V_{bus,eff}-V_{PV})}{V_{PV} \cdot V_{bus,eff}}}$ | $I_{corr} < I_{crit}$ |
| 融合观测器 | $A \cdot V_{CCM} + B \cdot V_{DCM}$ | $A \cdot D_{CCM}^* + B \cdot D_{DCM}^*$ | 全范围 |

其中 $k = 2\hat{L}f \cdot I_{corr}$

**硬件修正汇总：**

| 修正项 | 公式 | 备注 |
|--------|------|------|
| 有效占空比 | $D_{eff} = D_{cmd} - t_d f$ | 固定参数，离线标定 |
| 等效母线电压 | $V_{bus,eff} = V_{bus,meas}/\hat{k}_V - V_D - I_{corr} R_{on}$ | 固定参数，离线标定 |
| 电流校正 | $I_{corr} = I_{PV,meas}/\hat{k}_I$ | 利用 CCM/DCM 边界在线估计 $\hat{k}_I$ |
| 电感在线估计 | $\hat{L} = \dfrac{V_{PV} D_{eff}^2 V_{bus,eff}}{2f I_{corr}(V_{bus,eff}-V_{PV})}$ | DCM 工况 + $V_{PV}$ 传感器触发更新 |

> **核心差异**：CCM 下 V_PV 只由控制量决定；DCM 下还取决于电流；融合观测器全范围平滑估算；硬件修正通过死区补偿+参数自适应提升鲁棒性。
