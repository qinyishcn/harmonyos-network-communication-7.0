# RCP QUIC 拥塞窗口与 Pacing 计算报告

适用版本为 `7.0-release` 的上游提交 `aa5d7567ea4c38221a6c9bf4ba7b823f3d77d811`。原生 `HMS_Rcp_Quic*` 连接初始化时把 EAT 的默认 CUBIC 覆盖为 **BBR**。本报告给出按 ACK 更新拥塞窗口、按包推进 pacing 时间轴的公式和算例。术语及包结构见[协议与实现详解](PROTOCOL.zh-CN.md)。[RCP 连接初始化](quic_eat_setopt.h#L97) · [通用 EAT 默认配置](eat/src/core/api.c#L95)

## 全景图

图从上到下读。ACK 为控制器提供新的带宽、RTT、确认和丢包信息。控制器输出**有效窗口**与**目标速率**。窗口控制还能放多少在途数据，速率、突发额度和定时器共同决定下一包最早何时能放行。图中的 `F` 是在途字节，`L` 是加密后的 QUIC 包长，`T` 是理想发包时刻，`G` 是定时粒度。取整、特殊分支和变量来源见图后公式。

```mermaid
%%{init: {"flowchart": {"wrappingWidth": 260, "nodeSpacing": 28, "rankSpacing": 32}}}%%
flowchart TD
    ACK["ACK 与丢包反馈<br/>取新确认量 A、丢失量 D<br/>更新在途 F 和 RTT"]
    BB["BBR 满带宽时（RCP 默认算法）<br/>BDP ≈ minRTT × (B ÷ 8) ÷ 10⁶<br/>W目标 ≈ max(46720, gc × BDP) + 补偿<br/>W = min(W目标, W旧 + A)<br/>Rcc = 带宽估计 B × pacingGain"]
    CB["CUBIC（通用 EAT 可选）<br/>慢启动按 ACK 字节增窗<br/>拥塞避免按时间立方曲线增窗<br/>丢包保留 70%，ECN 保留 90%<br/>Rcc ≈ 增益 × 8W × 10⁶ ÷ SRTTµs"]
    STATE["发包使用的状态<br/>W有效 = W、min(W, W恢复) 或 5840<br/>R = max(Rcc, Power Start 速率)"]
    WIN{"当前 F ≥ W有效？"}
    WAIT["等 ACK 或到时再检查<br/>检查时刻 = now + max(minRTT连接 ÷ 2, G)"]
    TIME{"还有 token、F = 0<br/>或 T ≤ now + G？"}
    ALARM["等 pacing alarm<br/>到期时刻 = T，再检查窗口"]
    SEND["流控与 I/O 放行后发送<br/>记软件发送时刻 s<br/>有可重传帧时 F 加 L"]
    PACE["有可重传帧时更新 pacing<br/>有 burst：扣一枚，T 清零<br/>其余：扣一枚小批 token<br/>Δ = floor(8 × L × 10⁶ ÷ R)<br/>T = 旧 T + Δ，或重新用 s + Δ"]
    ACK --> BB --> STATE
    ACK --> CB --> STATE
    STATE --> WIN
    WIN -->|是| WAIT
    WIN -->|否| TIME
    TIME -->|否| ALARM
    TIME -->|是| SEND --> PACE
    PACE -. 检查下一包 .-> WIN
    SEND -. 对端返回 ACK .-> ACK

    classDef input fill:#eaf2ff,stroke:#3262a1,color:#14253d
    classDef algorithm fill:#edf8f3,stroke:#34775a,color:#162f25
    classDef decision fill:#fff5dd,stroke:#966626,color:#3d2b10
    classDef output fill:#f2edff,stroke:#6d559a,color:#2d2140
    class ACK,STATE input
    class BB,CB algorithm
    class WIN,TIME decision
    class SEND,PACE,WAIT,ALARM output
```

## 计量单位与变量

| 符号 | 含义与源码口径 |
| --- | --- |
| `L` | `encryptedLen`，字节。包括 QUIC 头、加密载荷和认证标签 |
| `F` | `inFlightBytes`，字节。EAT 对含可重传帧的包按整包记账，ACK 或丢包扣除旧包 |
| `A`、`D` | 本次拥塞事件的新确认与新丢失字节。BBR 从累计量取差 |
| `W`、`W_target`、`W_eff` | 内部窗口、目标窗口和发包实际用的窗口，均为字节 |
| `B`、`R_cc`、`R` | BBR 带宽估计、算法给出的 pacing 速率、公用 pacer 使用的速率，均为 bit/s |
| `r`、`minRTT_conn`、`SRTT` | BBR 使用的最小 RTT、连接 RTT 跟踪器的最小 RTT、连接平滑 RTT，均用 µs |
| `T`、`G`、`P` | 理想发包时刻、定时粒度和 `pacingLimited`。默认 `G = 1,000 µs` |

`floor` 向下取整。整数式保留源码运算次序。BBR 的增益用 C 的 `float`，乘法结果转为 `uint64_t`。以下算例按整数字节与微秒展示。普通组包比较的是 **发包前 `F < W_eff`**，因此一整个包可能跨过窗口边界，随后再挡住普通发包。[发送记账](eat/src/core/generic/packet_sent_manager.c#L267) · [普通组包检查](eat/src/core/sender.c#L158) · [有效窗口检查](eat/src/core/congestion_control/bbr_sender/bbr_sender.c#L634)

## BBR 窗口逐 ACK 计算

### 获取带宽和最小 RTT

对一枚有效已确认包，采样器使用该包发送时保存的累计值和时间戳。例如 `lastAckBytesSent`、`lastAckSentTime` 与 `lastAckAckTime` 来自发包时存下的上一个 ACK 基准点：

```text
B_send = Rate(该包发送时累计发送量 − lastAckBytesSent,
              该包发送时间 − lastAckSentTime)
B_ack  = Rate(当前累计确认量 − 该包发送时累计确认量,
              当前 ACK 时间 − lastAckAckTime)
B_pkt  = min(B_send, B_ack)
RTT_pkt = 当前 ACK 时间 − 该包发送时间

Rate(X, t_us) = floor(8,000,000 × X / t_us) bit/s
```

`Rate` 的源码对零字节或零时间返回 0，并把正值但小于 1 bit/s 的商抬到 1。若发送时间与发送基准重合，发送斜率视为无穷，采样使用 ACK 斜率。ACK 时间差非正时丢弃该样本。一个 ACK 批次取样本的最大带宽与最小 RTT，带宽送入长度参数为 10 个包号轮次的最大值滤波器。app-limited 批次仅在高过现有最大带宽时送入。BBR 优先使用自己的最小 RTT，缺失时回退到连接 `minRTT_conn`，再缺失时用 `100,000 µs`。[带宽换算](eat/src/core/congestion_control/congestion_common.h#L37) · [逐包与批次采样](eat/src/core/congestion_control/bbr_sender/bandwidth_sampler.c#L58) · [模型更新](eat/src/core/congestion_control/bbr_sender/bbr_sender.c#L519) · [RTT 回退](eat/src/core/congestion_control/bbr_sender/bbr_sender.c#L70)

### 从目标窗口到有效窗口

```text
W0          = 32 × 1,460 = 46,720 B
Wmin        =  4 × 1,460 =  5,840 B
BDP         = floor(r × floor(B / 8) / 1,000,000)
W_scaled    = floor(窗口增益 gc × BDP)
若 W_scaled = 0，改用 floor(gc × W0)
W_base      = max(W0, W_scaled)
W_target    = W_base + ACK 聚合补偿   （已达满带宽）
W_target    = W_base                  （默认启动阶段）
```

| 模式 | 窗口增益 `gc` | 速率增益 `gp` 与切换条件 |
| --- | ---: | --- |
| STARTUP | 2.885 | 2.885。非 app-limited 的轮次看带宽是否较基准增加 25%，连续 3 轮未达则退出，另有丢包退出分支 |
| DRAIN | 2.885 | `1 / 2.885 ≈ 0.3466`。在途降至 `GetTargetCwnd(1)` 后进 PROBE_BW，阈值受初窗下限约束 |
| PROBE_BW | 2.0 | `1.25, 0.75, 1, 1, 1, 1, 1, 1`。通常按最小 RTT 推进，探测增益可因在途不足而延后，排空可提前 |
| PROBE_RTT | 内部 `W` 暂停更新，有效窗口 5,840 B | 1.0。有效样本触发 10 s 的最小 RTT 过期检查。低在途时启动 200 ms 计时，并至少经过一轮后退出 |

[目标窗口](eat/src/core/congestion_control/bbr_sender/bbr_sender.c#L83) · [模式切换](eat/src/core/congestion_control/bbr_sender/bbr_sender.c#L216) · [PROBE_RTT](eat/src/core/congestion_control/bbr_sender/bbr_sender.c#L345)

每次 ACK 处理完，先更新模型和模式，再计算内部窗口和恢复窗口：

```text
若 PROBE_RTT：
    W_new = W_old，没有进一步的常规窗口更新
若已达满带宽：
    W_new = min(W_target, W_old + A)
否则若 W_old < W_target 或累计确认字节 < W0：
    W_new = W_old + A
否则：
    W_new = W_old

常规窗口更新结束时，W_new 限制在 [Wmin, maxCwnd]
```

满带宽后，ACK 聚合补偿为最近滤波的最大 excess。按源码逐次复算，设 `E` 为聚合期累计字节，`a` 为 sampler 本批新确认字节：

```text
expected = B × (ackTime_us − 聚合起始时刻_us)    （源码原式）
若 E ≤ expected：E = a，聚合起点 = ackTime_us，本批 excess = 0
否则：E = E + a，本批 excess = E − expected，并更新最大值滤波器
```

这版代码直接用了 bit/s 与 µs 的乘积，没有把该乘积换算为字节。复现实现时保留原式。启动期 ACK 聚合加成开关默认关闭。[聚合原式](eat/src/core/congestion_control/bbr_sender/bbr_sender.c#L196) · [窗口更新](eat/src/core/congestion_control/bbr_sender/bbr_sender.c#L442)

恢复在满带宽后生效。设 `F` 为本次 ACK 和丢包都处理后的在途量：

```text
首次建立恢复窗口：W_r = max(Wmin, F + A)
后续：
    U = W_r_old − D，若 W_r_old < D，U = 1,460
    如果处于 GROWTH，U = U + A
    W_r = max(Wmin, F + A, U)

发包的有效窗口按优先级取：
    PROBE_RTT  → W_eff = 5,840
    恢复期     → W_eff = min(W_new, W_r)
    其他       → W_eff = W_new
```

因此用于计算还能发多少的窗口是 `W_eff`。BBR 日志里直接保存的 `cwnd` 字段是内部 `W`，恢复和探测时要结合模式及 `recoveryWindow`。[恢复状态](eat/src/core/congestion_control/bbr_sender/bbr_sender.c#L136) · [恢复窗口](eat/src/core/congestion_control/bbr_sender/bbr_sender.c#L478) · [窗口统计](eat/src/core/network_quality_report.c#L184)

## 从 pacing 速率到发包时刻

### 算法给出的速率

| 条件 | BBR 给公用 pacer 的 `R_cc` |
| --- | --- |
| 达到满带宽 | `floor(B × gp)`，随模式和 PROBE_BW 增益切换 |
| 缓存仍为 0，直接读 getter | `floor(2.885 × Rate(46,720, r))`，无 RTT 样本时约 10.78 Mb/s |
| 未满带宽，首次有带宽估计且缓存为 0 | 更新函数先写 `Rate(46,720, 100,000) = 3,737,600 bit/s` |
| 未满带宽，之后的默认路径 | `max(旧缓存速率, floor(B × gp))`，overshooting 分支默认关闭 |

算间隔时 `R = max(R_cc, powerStartRate)`，RCP 的 `powerStartRate` 默认是 0。BBR 的 `pacingRate` 统计字段由算法变量直接赋值，按 bit/s 代入公式。[速率更新](eat/src/core/congestion_control/bbr_sender/bbr_sender.c#L397) · [速率 getter](eat/src/core/congestion_control/bbr_sender/bbr_sender.c#L603) · [统计赋值](eat/src/core/network_quality_report.c#L209)

### 发出一包后更新状态

这个更新入口用于启用拥塞控制的 Application Data 空间，先通知控制器采样。只有包带可重传帧时，继续执行下面的 token 与时间轴更新：

1. **初始或空闲突发。** 初始 `burst = 10`。若发前在途为 0 且 recovery 查询为 false，补到 `min(10, floor(W_eff / 1460))`。有 burst 时当前包扣一个，重置 `T = 0、P = false` 后返回。CUBIC 的 recovery 回调为空，包装函数此时返回 true，因此沿用初始 burst，空闲重补只适用于满足查询条件的控制器。
2. **计算理想间隔。** 若 `R > 0`，`Δ = floor(L × 8,000,000 / R)`，单位 µs。速率为 0 时返回。当前实现没有把除法余数累计到后续包。
3. **小批额度。** 若 `P = false` 或小批 token 用尽，重设 `q = max(1, min(2, floor(0.25 × W_eff / 1460)))`。带宽估计低于 `1,200,000 bit/s` 时强制 `q = 1`。当前包扣一枚。
4. **更新时间轴。** 原先 `P = true` 时，`T_new = T_old + Δ`。否则 `T_new = 本包软件发送时刻 + Δ`。最后 `P_new = (F_发包前 + L < W_eff)`。

[发包后调用](eat/src/core/generic/packet_sent_manager.c#L297) · [完整 pacer](eat/src/core/packet_pacing.c#L36) · [CUBIC recovery 回调](eat/src/core/congestion_control/cubic_sender/cubic_sender.c#L270) · [回调包装](eat/src/core/congestion_control/congestion_sender.h#L172)

### 判断下一包

```text
若 F >= W_eff：
    next = now + max(floor(minRTT_conn / 2), G)
否则若 burst > 0，或 q > 0，或 F == 0：
    next = now
否则若 T > now + G：
    next = T
否则：
    next = now
```

这里的 `now` 取本轮起点、最近收包和发包时刻的最大值。握手完成后，若 `next > now` 就挂 pacing alarm。到期后 worker 清掉告警，再进入普通 flush。ACK 可提前清除告警并释放窗口。PTO、Power Start、部分控制帧和已组包的 I/O 重试各有专门路径。实际发送还受流控、线程调度和 I/O 影响。[下一包时间](eat/src/core/packet_pacing.c#L96) · [定时入口](eat/src/core/connection.c#L981) · [ACK 清告警](eat/src/core/connection.c#L2459) · [发送器检查](eat/src/core/sender.c#L158)

## 可逐步复算的例子

### BBR 满带宽时，一次 ACK 到四个包

设已处于 PROBE_BW，`B = 4.8 Mb/s`、`r = 60 ms`、`gp = 1`，ACK 聚合补偿取 0。

| 步骤 | 代入 | 结果 |
| --- | --- | ---: |
| BDP | `60,000 × 600,000 / 1,000,000` | 36,000 B |
| 目标窗口 | `max(46,720, 2 × 36,000)` | 72,000 B |
| 一次 ACK 更新 | 旧窗 66,000 B，新确认 12,000 B，`min(72,000, 66,000 + 12,000)` | 72,000 B |
| 普通窗口余量 | ACK 后在途 48,000 B，`72,000 − 48,000` | 24,000 B |
| 发一枚 1,200 B 包的时间增量 | `floor(1,200 × 8,000,000 / 4,800,000)` | 2,000 µs |
| 小批 token | `max(1, min(2, floor(0.25 × 72,000 / 1460)))` | 2 枚 |

设初始 burst 已用完、时间轴在包 1 处重新起算，之后几包之间没有新 ACK、窗口一直有余量，I/O 立即接收。

| 包 | 发包时刻 | 发完后的理想时刻 `T` | 小批剩余额度 | 下一包的最早时刻 |
| --- | ---: | ---: | ---: | ---: |
| 1 | 0 ms | 2 ms | 1 | 0 ms |
| 2 | 约 0 ms | 4 ms | 0 | 4 ms |
| 3 | 4 ms | 6 ms | 1 | 4 ms |
| 4 | 约 4 ms | 8 ms | 0 | 8 ms |

两包一组，每组间隔约 4 ms，对应 `2 × 1,200 × 8 ÷ 0.004 = 4.8 Mb/s`。若同一 ACK 伴随 6,000 B 丢失，ACK 与丢包处理后的在途降为 42,000 B，且首次进入恢复，则 `W_r = max(5,840, 42,000 + 12,000) = 54,000 B`，有效窗口是 `min(72,000, 54,000) = 54,000 B`。

### 同一 BDP 下，PROBE_BW 三档速率

| `gp` | 目标速率 | 1,200 B 加密包的 `Δ` |
| ---: | ---: | ---: |
| 1.25 | 6 Mb/s | 1,600 µs |
| 0.75 | 3.6 Mb/s | 2,666 µs |
| 1.0 | 4.8 Mb/s | 2,000 µs |

## CUBIC 实现对照

设 `S = max(1460, 配置传入的 MTU)`。初始 `W = 10S`，初始慢启动阈值 `ssthresh = 200S`，历史最大在途量初值为 `10S`。慢启动按合格的新确认字节增窗，跨过阈值时先把窗口限制在阈值，再把剩余确认字节交给拥塞避免。新丢包拥塞事件用 `max(5,840, floor(0.7W))`，新 ECN 拥塞事件用 `max(5,840, floor(0.9W))`，随后令 `ssthresh = W`，保留减窗前的 `Wmax` 并重置 epoch。恢复起点前或当时发送的包从本次增长的确认量中扣除。[初值与恢复](eat/src/core/congestion_control/cubic_sender/cubic_sender.c#L46) · [ECN](eat/src/core/congestion_control/cubic_sender/cubic_sender.c#L252)

拥塞避免的 `A` 用本次能用于增长的确认字节。以下 `icbrt` 调用源码的整数立方根，`<<` 与 `>>` 为位移：

```text
新 epoch：
    W >= Wmax 时，K_us = 0，origin = W
    其余情况：
        K_us = (icbrt(floor(0.75 × floor(Wmax / S)) << 9) × 1,000,000) >> 3
        origin = Wmax

t_us    = now + minRTT_conn − epochStart
d_ms    = min(2,500,000, floor(abs(t_us − K_us) / 1000))
delta_B = (((d_ms × d_ms) >> 10) × d_ms × floor(4S / 10)) >> 20
W_curve = t_us < K_us 时取 origin − delta_B，否则取 origin + delta_B
target  = max(W, min(W_curve, W + floor(A / 2)))
W_new   = min(W + floor((target − W) × S / W), 2 × 历史最大在途字节)
```

例如 `W = origin = 20,000 B`，`S = 1,460 B`，`t − K = 2,048 ms`，`A = 8,000 B`。算出 `delta_B = 4,672 B`、`W_curve = 24,672 B`、`target = 24,000 B`，当历史在途上限未触发时实际增 `floor(4,000 × 1,460 / 20,000) = 292 B`。[定点公式](eat/src/core/congestion_control/cubic_sender/cubic_sender.c#L67)

CUBIC 的基准速率 `R0 = Rate(W, SRTT_us)`，缺少平滑 RTT 时取 333 ms。慢启动用 `2R0`，已建立拥塞避免 epoch 用 `R0 + floor(R0 / 4)`，其余用 `R0`。再把 `R_cc` 代入同一个 pacer。[CUBIC 速率](eat/src/core/congestion_control/cubic_sender/cubic_sender.c#L214) · [初始 RTT 常量](eat/src/core/congestion_control/rtt.h#L27)

## 复算所需记录

- **每次 ACK。** 算法与模式、`B`、最小 RTT、两种增益、`A`、累计 ACK 字节、`D`、ACK/丢包处理后的 `F`、旧 `W`、旧恢复窗口和 ACK 聚合滤波值。CUBIC 还需要 `ssthresh`、epoch、`Wmax`、历史最大在途量。
- **每次发包。** 记录 `encryptedLen`、软件发送时刻、发送前后在途量、`W_eff`、速率、burst token、小批 token、`T`、`P` 与 alarm 的设置或清除。
- **与线上时间对照。** 对齐同一个连接的包号、ACK 和抓包时间，单独统计批量大小及间隔。本报告的算例来自源码和算术复算，设备抓包与互通行为尚未验证。[统计入口](eat/src/core/network_quality_report.c#L155) · [软件发送时刻](eat/src/core/sender.c#L699)

协议一般背景见 [RFC 9002 的 QUIC pacing](https://www.rfc-editor.org/rfc/rfc9002.html#section-7.7)。本文的数值来自本仓库实现。
