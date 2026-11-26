# RCP QUIC 协议与实现详解

范围为上游 `7.0-release` 的提交 `aa5d7567ea4c38221a6c9bf4ba7b823f3d77d811`。本文沿 `HMS_Rcp_Quic*` 原生客户端调用路径阅读。协议定义来自 RFC，参数、分支和算例来自这一版源码。算例用于解释代码，尚未做设备构建、抓包或互通验证。[快速导读](README.md)

**RCP QUIC 默认使用 BBR。** 通用 `EAT_ConfigGetDefault()` 填入 CUBIC，RCP 的 `QuicConnectionContext` 随后将 `protocol` 设为 QUIC、`ccAlgorithm` 设为 BBR。连接初始化复制配置，发送管理器据此创建控制器。选项接口暴露 DNS、TLS、回调、超时和部分传输参数，算法选择发生在内部。需要分析原生 RCP 的吞吐或发包间隔时，应从 BBR 路径入手。[RCP 初始化](quic_eat_setopt.h#L97) · [EAT 默认配置](eat/src/core/api.c#L95) · [连接配置](eat/src/core/connection.c#L712) · [算法分派](eat/src/core/congestion_control/congestion_sender.c#L29) · [RCP 连接选项](quic_eat_setopt.cpp#L22)

- [连接、包和流的数据结构](#连接包和流的数据结构)
- [包头、帧和加密](#包头帧和加密)
- [多流调度和流控](#多流调度和流控)
- [ACK、RTT 和丢包判定](#ackrtt-和丢包判定)
- [拥塞窗口怎样限制发包](#拥塞窗口怎样限制发包)
- [BBR 的窗口与速率](#bbr-的窗口与速率)
- [CUBIC 的窗口与速率](#cubic-的窗口与速率)
- [Pacing 怎样决定发包时刻](#pacing-怎样决定发包时刻)
- [如何对照日志或抓包](#如何对照日志或抓包)

## 连接、包和流的数据结构

QUIC 在 UDP 之上建立加密连接。连接承载多个流，每条流按字节偏移重组。包号用于传输层 ACK 和丢包检测，流偏移用于确认、重传和重组应用数据。EAT worker 驱动连接处理收包、到期定时器和待发送数据。[RFC 9000 §2–4](https://www.rfc-editor.org/rfc/rfc9000.html#section-2) · [连接驱动顺序](eat/src/core/generic/generic_proto.c#L379)

| 对象 | 持有的状态及作用 |
| --- | --- |
| `QuicConnectionContext` | 应用回调、ALPN 和 EAT 配置，连接时创建客户端 EAT 实例、解析地址并登记到 worker。[RCP 连接](quic_eat_conn.cpp#L368) |
| `EAT_Connection` | 连接 ID、TLS/密钥相位、收发器、定时器、双向及单向流 ID 管理器和活跃流链表。[定义](eat/src/core/connection.h#L158) |
| `EAT_Sender` 与 `EAT_PacketPacker` | 发送标志、各空间下一个包号、发送流控、I/O 等待队列，以及本次组包的明文、长度和加密级别。[发送器](eat/src/core/sender.h#L61) · [组包器](eat/src/core/generic/packet_packer.h#L29) |
| `EAT_SerializedPacket` | 完整包号、发送时间、加密级别、加密长度、在途标记、可重传帧列表，以及 BBR 逐包采样状态 `packetOutState`。[定义](eat/src/core/packet.h#L207) |
| `EAT_PacketSentManager` | 各包号空间的未确认队列、最大已确认包号、丢包检测器。连接共用一套 `inFlightBytes`、RTT、拥塞控制器和 pacing 状态。[定义](eat/src/core/generic/packet_sent_manager.h#L37) |
| `EAT_Receiver` 与 `EAT_AckTracker` | 待处理接收包、最近包头，以及各包号空间的 ACK 范围和相关状态。[接收器](eat/src/core/receiver.h#L30) · [ACK 跟踪](eat/src/core/generic/packet_received_manager.h#L35) |
| `EAT_Stream` | 流 ID、读写状态、FIN、发送额度与缓冲。发送端保存确认及待重传区间，接收端用 `writeOffset` 标记连续数据末尾、`readOffset` 标记应用读取位置。[流](eat/src/core/stream/stream.h#L53) · [发送缓冲](eat/src/core/stream/stream_send_buffer.h#L38) · [接收缓冲](eat/src/core/stream/stream_receive_buffer.h#L43) |

发送链路可以按 `HMS_Rcp_QuicConnStreamSend → EAT_SendQuicStreamData → stream 缓冲 → EAT_SenderFlush → EAT_PacketPackerFlush → EAT_BindingSend` 阅读。I/O 接受后，发送器记录软件时间戳并交给 `EAT_PacketSentManagerOnPacketSent` 维护在途和 pacing 状态。接收链路从 `EAT_ReceiverProcessPacket` 解析包头、恢复包号、解密，再把帧分派给连接处理器。[RCP 流接口](quic_eat_stream.cpp#L69) · [发送完成](eat/src/core/sender.c#L699) · [组包交付](eat/src/core/sender.c#L838) · [收包](eat/src/core/receiver.c#L348) · [帧分派](eat/src/core/connection.c#L2717)

## 包头、帧和加密

以下是 RCP 路径使用的 IETF QUIC v1 线格式。EAT 也有一个由 `headerVersion == EAT_HEAD_VERSION_V1` 选择的 TP 包头分支。RCP 从清零的 EAT 配置出发，沿用值为 0 的 `EAT_HEAD_VERSION_IETF_V1`。这里讨论的版本号是 `0x00000001`。[版本枚举](eat/include/eat.h#L452) · [版本值](eat/src/core/defines.c#L105) · [包头分支](eat/src/core/generic/packet_packer.c#L287)

| 类型 | UDP 载荷中的字段顺序 |
| --- | --- |
| Initial | 首字节、Version、DCID 长度与 DCID、SCID 长度与 SCID、Token Length、Token、Length、PN、受保护载荷 |
| 0-RTT / Handshake | 首字节、Version、DCID 长度与 DCID、SCID 长度与 SCID、Length、PN、受保护载荷 |
| 1-RTT | 首字节、DCID、PN、受保护载荷。DCID 长度由连接上下文确定 |
| Retry | 长头公共字段、Retry Token、16 字节完整性标签 |
| Version Negotiation | 长头公共字段，其中 Version 为 0，随后是 32 位版本号列表 |

常规长头首字节从高到低为 `1 | Fixed | Type(2) | Reserved(2) | PN Len(2)`，v1 的 Type 从 `00` 到 `11` 依次对应 Initial、0-RTT、Handshake、Retry。Retry 有自己的低位用法。短头首字节为 `0 | Fixed | Spin | Reserved(2) | Key Phase | PN Len(2)`，本实现发送短头时把 Spin 写成 0。常规长头 `Length` 是 PN 与受保护载荷的总长度，EAT 发送时用 2 字节 varint 回填。标准包号编码允许 1–4 字节，这一版组包器固定写 4 字节，接收器按首字节恢复长度，再结合接收状态恢复完整包号。[RFC 9000 §17](https://www.rfc-editor.org/rfc/rfc9000.html#section-17) · [包头结构](eat/src/core/packet.h#L47) · [发送编码](eat/src/core/generic/packet_packer.c#L70) · [PN 常量](eat/src/core/generic/packet_packer.h#L28) · [接收解码](eat/src/core/receiver.c#L260)

- **加密与包号空间。** Initial、Handshake、Application Data 分别维护包号，0-RTT 与 1-RTT 共用 Application Data 空间。TLS 握手消息放在 CRYPTO 帧。发送端先做 AEAD，再用密文采样掩盖首字节低 4 位（长头）或低 5 位（短头）及包号。接收端先去头保护、恢复 PN，再做载荷解密。[RFC 9001 §4–5](https://www.rfc-editor.org/rfc/rfc9001.html#section-4) · [加密级别映射](eat/src/core/packet.h#L183) · [应用头保护](eat/src/core/generic/packet_packer.c#L342) · [收包](eat/src/core/receiver.c#L260)
- **常用帧。** `STREAM` 按需携带 Stream ID、Offset、Length，再接流数据，类型低位标记 OFF、LEN、FIN。ACK 用最大已确认 PN、ACK Delay 和 Range/GAP 表示收到的多个包号区间，带 ECN 的变体再带计数。其他常见帧包括 CRYPTO、PING、MAX_DATA、MAX_STREAM_DATA、RESET_STREAM 和 STOP_SENDING。[RFC 9000 §19](https://www.rfc-editor.org/rfc/rfc9000.html#section-19) · [EAT 帧结构](eat/src/core/generic/frame.h) · [ACK 跟踪](eat/src/core/generic/packet_received_manager.c)

## 多流调度和流控

流 ID 最低两位组合区分客户端/服务端发起、双向/单向。客户端双向流号从 0 起、客户端单向从 2 起，服务端对应从 1 和 3 起，同类每次加 4。接收端对每条流按 Offset 重组。一条流出现缺口时，另一条连续的流仍能自行交付，但发送侧各流共用连接 cwnd、pacing 和连接流控额度。[RFC 9000 §2.1](https://www.rfc-editor.org/rfc/rfc9000.html#section-2.1) · [流 ID 管理](eat/src/core/stream/stream_id_manager.c) · [接收缓冲](eat/src/core/stream/stream_receive_buffer.c)

1. **选流。** `EAT_SenderWriteStreamFrames` 用本轮开始时的 `activeStreamList.size` 限定遍历次数，跳过无发送标志的流，对处理过的流移到表尾。每条流先组 RESET_STREAM、STOP_SENDING、MAX_STREAM_DATA 等流控制帧，再取业务数据。[轮转实现](eat/src/core/sender.c#L420) · [流控制帧](eat/src/core/sender.c#L309)
2. **选字节。** 当前流内先取 `offsetsPendingRetransmit` 中的区间，再读新数据。新数据受流级 `MAX_STREAM_DATA` 与连接级 `MAX_DATA` 的双重约束，连接额度只按首次消耗的新偏移推进。重传已有偏移和空 FIN 可以进入发送路径，即使新数据的流控额度已用完。可开流数量另由 `MAX_STREAMS` 限制。[缓冲选区](eat/src/core/stream/stream_send_buffer.c#L111) · [双层流控](eat/src/core/stream/stream.c#L206) · [连接额度记账](eat/src/core/sender.c#L397) · [流数管理](eat/src/core/stream/stream_id_manager.c)
3. **组包并前进。** 当前流的发送循环可连续生成多个包，直到数据不足、额度用尽、窗口或 pacing 门限触发、I/O 阻塞或达到本轮包数上限。一个 STREAM 数据帧作为此路径所组包的最后一帧，可省掉 LEN，提交数据或 FIN 后立即 flush。一个 flush 内会尝试访问其他流，但列表轮转没有每流固定字节量或每流一包的配额。[STREAM 组包](eat/src/core/sender.c#L356) · [发包门限](eat/src/core/sender.c#L158) · [流 API 选项](quic_eat_setopt.cpp#L282)

例如，四条流各排入一个 10 KiB 应用块时，活动列表靠前的一条可以先用掉本轮多个发包机会。另一条流首包的等待时间取决于第一条能连续发多少、ACK 释放多少窗口，以及工作线程何时再进入发送循环。一个应用块需要的包数也取决于包长、STREAM 帧开销和是否重传。评估完成时限时，应按各流实际收到的连续偏移和应用边界统计完整块。[流发送循环](eat/src/core/sender.c#L356) · [接收偏移](eat/src/core/stream/stream_receive_buffer.h#L43)

## ACK、RTT 和丢包判定

1. 发送管理器按包号空间把引发 ACK 的包放进未确认队列。收到 ACK 后，按 ACK 范围取出新确认的包，逐帧通知连接，并从在途计数扣除相应包长。处理 ACK 时会用被确认包的发送时间估 RTT。首次样本设置 minRTT/SRTT，之后仅在扣除受限 ACK Delay 后仍不低于 minRTT 时才扣除，SRTT 与偏差分别按 `7/8 + 1/8`、`3/4 + 1/4` 平滑。EAT 默认初始 SRTT 为 333 ms。[ACK 处理](eat/src/core/generic/packet_sent_manager.c#L385) · [RTT 更新](eat/src/core/congestion_control/rtt.c#L22) · [初始 RTT](eat/src/core/congestion_control/rtt.h#L27)
2. 丢包检测从同一空间的待确认包判断。包阈值初始为 3，时间阈值初始为 `base + (base >> 2)`，其中 `base = max(2 × granularityTimeUs, previousSRtt, latestRtt)`。因此初始时间倍数是 1.25，伪丢包处理可调整阈值。检测到丢包后会释放旧包的在途额度，标记待重传帧或流区间，重组发送时使用当时的新包号。[丢包检测](eat/src/core/congestion_control/loss_detector.c#L23) · [阈值](eat/src/core/congestion_control/loss_detector.h#L28) · [重传标记](eat/src/core/generic/packet_sent_manager.c#L57) · [新包号](eat/src/core/generic/packet_packer.c#L287)
3. PTO 基本周期为 `(SRTT + max(4 × RTTvar, 2 × 定时粒度) + maxAckDelay) × 2^ptoCount`，按空间选择最早时刻。握手未完成时，对有在途包的 Initial/Handshake 路径，代码还用配置的握手 PTO 上限限制等待时间，默认 200 ms。PTO 先尝试安排已有帧作探测，额度不足时再尝试 PING。PTO 与基于 ACK 的包阈值丢包判定分别运行。[PTO 计算](eat/src/core/generic/packet_sent_manager.c#L111) · [探测发包](eat/src/core/connection.c#L1359) · [RFC 9002 §6](https://www.rfc-editor.org/rfc/rfc9002.html#section-6)

## 拥塞窗口怎样限制发包

**`cwnd` 是连接可维持的在途字节窗口，pacing 为新的发包机会安排时间。** 发送前的 CUBIC/BBR 检查是 `inFlightBytes < effectiveCwnd`，用的是组下一个包前的在途数。因此当窗口剩 500 B 时，仍可能发一个 1,200 B 的包，下次组包才被拦。新数据还要满足流控。即使 cwnd 有空间，pacing alarm、每轮上限和 I/O 也可能暂时拦住发送。[组包检查](eat/src/core/sender.c#L158) · [CUBIC 发送门限](eat/src/core/congestion_control/cubic_sender/cubic_sender.c#L246) · [BBR 有效窗口](eat/src/core/congestion_control/bbr_sender/bbr_sender.c#L634)

- EAT 对含可重传帧的包按 `encryptedLen` 整包增加在途数，长度含 QUIC 头、加密载荷及标签，UDP/IP 头在这个口径之外。包被确认或按丢包路径处理时，从在途数扣掉旧包长度。重传新包再单独记账。[发包记账](eat/src/core/generic/packet_sent_manager.c#L267) · [ACK 扣减](eat/src/core/generic/packet_sent_manager.c#L415) · [丢包扣减](eat/src/core/generic/packet_sent_manager.c#L57)
- `isAckEliciting` 与 `hasReTransmittableFrames` 是独立标记。纯 ACK 无需消耗该实现的 `cwnd` 或 pacing 时间预算，只有 DATAGRAM 的包可触发 ACK，但不会按可重传包计入在途和 pacer。混装了可重传帧时，按整包处理。这里是 EAT 的源码口径，DATAGRAM 的标准拥塞控制要求可查 RFC 9221。[帧分类](eat/src/core/generic/frame.h#L429) · [包分类](eat/src/core/packet.c#L75) · [RFC 9221 §5.4](https://www.rfc-editor.org/rfc/rfc9221.html#section-5.4)
- 处理一帧 ACK 时，发送管理器记录 ACK 前的 `priorInFlight`、扣除 ACK 后但尚未计算本轮新丢包的 `afterAckedInFlight`，以及最终的 `bytesInFlight`。算法在末尾接到这些值和本次 ACK/丢包列表。RTT、ACK 样本、丢包和 ECN 通过控制器更新窗口或速率，这里的“轮”要区分一次 ACK、BBR 的包号轮次与一次 sender flush。[ACK 前快照](eat/src/core/generic/packet_sent_manager.c#L385) · [ACK 结束快照](eat/src/core/generic/packet_sent_manager.c#L588)

## BBR 的窗口与速率

RCP 这条路径执行 EAT 的 BBR 实现。下文按源码的四个模式描述，算法名称在仓库中标为 BBR。单位统一用字节、微秒和 bit/s。[BBR 状态与主更新](eat/src/core/congestion_control/bbr_sender/bbr_sender.c#L512)

### 带宽与 BDP

发送时把累计发送、确认、丢失字节数，前一个确认点的时间、当时在途字节及 app-limited 状态保存到包描述符。收到 ACK 时分别算发送速率和交付速率，每包样本取两者较小值。一个 ACK 批次里取带宽最大值和 RTT 最小值。带宽模型用 10 个包号轮次的最大值滤波，app-limited 批次只有超过已有最大值才抬高估计。轮次由最大已确认包号跨过记录的轮末包号触发。BBR 自己的 minRTT 用这条 sampler 路径刷新，过期时间 10 s，缺少观测时读通用 RTT 的 minRTT，再回退到 100 ms。[逐包采样](eat/src/core/congestion_control/bbr_sender/bandwidth_sampler.c#L58) · [批次汇总](eat/src/core/congestion_control/bbr_sender/bandwidth_sampler.c#L191) · [模型更新](eat/src/core/congestion_control/bbr_sender/bbr_sender.c#L519) · [minRTT](eat/src/core/congestion_control/bbr_sender/bbr_sender.c#L70)

```text
BtlBw           = 窗口内最大带宽样本，bit/s
RTprop          = BBR 估计的 minRTT，µs
BDP             = floor(RTprop × floor(BtlBw / 8) / 1,000,000)，B
基础目标窗口     = max(initCwnd, floor(gain × BDP))
乘积为 0 时      = max(initCwnd, floor(gain × initCwnd))
initCwnd        = 32 × 1,460 = 46,720 B
minCwnd         =  4 × 1,460 =  5,840 B
```

`initCwnd` 同时是基础目标的下限，`minCwnd` 是实际窗口明确使用的下限，PROBE_RTT 等路径可以把有效窗口压到 `minCwnd`。常规 BBR 的 `maxCwnd` 初始为 `UINT64_MAX`。[BDP 计算](eat/src/core/congestion_control/bbr_sender/bbr_sender.c#L83) · [初始化](eat/src/core/congestion_control/bbr_sender/bbr_sender.c#L688)

### 四个模式如何影响 cwnd 和 pacing

| 模式 | cwnd 目标与有效窗口 | pacing 与退出条件 |
| --- | --- | --- |
| STARTUP | 初始 46,720 B，窗口增益约 2.885。窗口低于目标或累计确认量仍低于初窗时，每次按新确认字节增加 | 增益约 2.885，非 app-limited 轮次以 25% 带宽增长为判据，连续 3 轮未达标可进入 DRAIN，源码另有基于丢包的退出分支 |
| DRAIN | 窗口增益保留约 2.885，排队主要通过降低 pacing 排出 | 增益 `1 / 2.885`。在途降到 `GetTargetCwnd(1)` 后进入 PROBE_BW。该阈值也受 46,720 B 的目标下限约束 |
| PROBE_BW | 窗口增益 2.0，基础目标约为 `2 × BDP`，再考虑 ACK 聚合与恢复窗口 | 增益循环 `1.25, 0.75, 1, 1, 1, 1, 1, 1`。按 minRTT 检查切换，升速阶段可能等待在途量达到目标，降速阶段可在排空后提前换挡 |
| PROBE_RTT | 有效窗口临时改成 5,840 B，常规 `cwnd` 的更新跳过 | 增益设 1。有效 RTT 样本触发 minRTT 过期检查，在途降到 `minCwnd + 1,452 B` 以下后开始计 200 ms，且还需经过一轮，随后回到 STARTUP 或 PROBE_BW |

[模式判断及转换](eat/src/core/congestion_control/bbr_sender/bbr_sender.c#L216) · [PROBE_RTT 实现](eat/src/core/congestion_control/bbr_sender/bbr_sender.c#L345) · [有效窗口选择](eat/src/core/congestion_control/bbr_sender/bbr_sender.c#L634)

ACK 末尾先更新模型和模式，再更新速率、`cwnd` 和恢复窗口。达到满带宽以后，`target = 基础目标 + ACK 聚合滤波最大值`，若有新确认量 `A`，`cwnd = min(target, cwnd + A)`，最后裁剪到 `[minCwnd, maxCwnd]`。这条式子允许目标下降时直接收紧窗口，也限制上涨速度最多为这次确认量。STARTUP 的 ACK 聚合增量开关默认关闭。代码里的聚合期以 `expectedBytesAcked = BtlBw × elapsedUs` 做比较，而带宽采样是 bit/s，未见该乘积转换到字节，解释该补偿的量值时需要对照运行数据。[ACK 聚合计算](eat/src/core/congestion_control/bbr_sender/bbr_sender.c#L196) · [cwnd 更新](eat/src/core/congestion_control/bbr_sender/bbr_sender.c#L442) · [默认开关](eat/src/core/congestion_control/bbr_sender/bbr_sender.c#L708)

**丢包恢复。** 达到满带宽后，带丢失的 ACK 事件可进入 CONSERVATION，恢复窗口 `W_r` 初始为 `max(minCwnd, 事件后的在途量 + 新确认字节)`。后续从 `W_r` 扣除新增丢失字节，转进 GROWTH 后再加新确认字节。每次至少保留 `max(minCwnd, 事件后的在途量 + 新确认字节)`。恢复期间对发送器暴露 `min(cwnd, W_r)`，确认进度越过记录的恢复末尾且此事件无丢失时退出。PROBE_RTT 的小窗口优先于恢复窗口。BBR 回调表的独立 ECN 回调为空，路径主要靠带宽采样和丢失状态更新。[恢复状态](eat/src/core/congestion_control/bbr_sender/bbr_sender.c#L136) · [恢复窗口](eat/src/core/congestion_control/bbr_sender/bbr_sender.c#L478) · [回调表](eat/src/core/congestion_control/bbr_sender/bbr_sender.c#L672)

STARTUP 的丢包退出分支检查计数至少为 8，且当前统计的丢失字节超过采样时在途量的 20%。逐包样本给 `lastSendStatebytesInFlight` 赋值，ACK 批次聚合却未把它写入汇总样本。该分支的用意能从公式读出，实际触发条件需要另行确认。[丢包退出判断](eat/src/core/congestion_control/bbr_sender/bbr_sender.c#L259) · [逐包赋值与批次汇总](eat/src/core/congestion_control/bbr_sender/bandwidth_sampler.c#L162)

**pacing rate 出参。** 满带宽后取 `BtlBw × pacingGain`。仍在 STARTUP 且首次有有效带宽时，缓存速率先设为 `initCwnd / 100 ms` 并换算为 bit/s，随后通常取旧速率与目标的较大值。缓存仍为 0 时，getter 返回 `2.885 × initCwnd / minRTT` 换算的速率，无 RTT 样本时约 10.78 Mb/s。该出参后续还要经过共用 pacer，窗口、burst 与定时器规则会影响实际包间隔。[速率更新](eat/src/core/congestion_control/bbr_sender/bbr_sender.c#L397) · [初始速率回退](eat/src/core/congestion_control/bbr_sender/bbr_sender.c#L603)

**算例。** 若 PROBE_BW 的带宽估计为 20 Mb/s，minRTT 为 40 ms，BDP 为 100,000 B，基础目标窗口为 200,000 B。忽略 ACK 聚合和恢复限制，增益 1.25、0.75、1.0 对应 25、15、20 Mb/s。1,200 B 加密包分别给 pacer 产生 384、640、480 µs 的理想时间增量。因为默认定时粒度为 1 ms，这些增量会参与下文的累计与批量逻辑。

沿用这个目标，若当前 `cwnd` 为 190,000 B，一次 ACK 新确认 6,000 B，则内部窗口变为 196,000 B。若同次 ACK 还让连接首次进入恢复、处理结束后的在途量为 174,000 B，恢复窗口初始化为 180,000 B。发送器看到的有效窗口为 180,000 B，按发前在途量算还有约 6,000 B 的窗口余量。

## CUBIC 的窗口与速率

以下适用于选用了 CUBIC 的 EAT 连接。CUBIC 用 ACK 和拥塞事件更新字节窗口，用 `cwnd / SRTT` 推导发送速率。参数和定点运算按这个仓库记录。[实现](eat/src/core/congestion_control/cubic_sender/cubic_sender.c) · [RFC 9438 §4](https://www.rfc-editor.org/rfc/rfc9438.html#section-4)

| 状态或量 | 计算 |
| --- | --- |
| 初始化 | `segment = max(1,460 B, 配置传入的 mtu)`，`cwnd = 10 × segment`，`ssthresh = 200 × segment`。当 segment 为 1,460 B 时分别为 14,600 B 与 292,000 B |
| 慢启动 | 对本次有资格的新确认字节，加到 `cwnd`。若跨过 `ssthresh`，慢启动先停在阈值，剩余确认量转交拥塞避免 |
| 丢包 / ECN | 新拥塞事件清空 epoch，记录恢复开始和减窗前窗口。丢包保留约 70%，CE 反馈保留约 90%，然后以 5,840 B 为下限，并将 `ssthresh` 置为减窗后的 `cwnd` |
| 恢复期 | 用包的发送时间与 `timeOfRecoveryStart` 比较。恢复起点之前或当时发送的包不会重复触发这一段的减窗，其 ACK 字节也从该次增长计算中扣掉 |

[常量](eat/src/core/congestion_control/cubic_sender/cubic_sender.h#L25) · [初值](eat/src/core/congestion_control/cubic_sender/cubic_sender.c#L46) · [慢启动和恢复](eat/src/core/congestion_control/cubic_sender/cubic_sender.c#L111) · [ECN](eat/src/core/congestion_control/cubic_sender/cubic_sender.c#L252)

**拥塞避免逐次怎么算。** 进入 epoch 时，若当前窗已达上一次记录的 `Wmax`，`K = 0` 且以当前窗为原点，否则以 `Wmax` 为原点，经定点立方根算 K。下面的 `A` 是本次交给拥塞避免的确认字节，除法和位移按实现截断。[定点运算](eat/src/core/congestion_control/cubic_sender/cubic_sender.c#L67)

```text
K_us（低于 Wmax 时） = (icbrt(floor(0.75 × floor(Wmax / segment)) << 9) × 1,000,000) >> 3
t_us                 = now_us + minRTT_us − epochStart_us
d_ms                 = min(2,500,000, floor(abs(t_us − K_us) / 1,000))
delta_B              = (((d_ms × d_ms) >> 10) × d_ms × floor(4 × segment / 10)) >> 20
W_cubic              = originWindow − delta_B  （t_us < K_us）
                       originWindow + delta_B  （否则）
W_target             = max(cwnd, min(W_cubic, cwnd + floor(A / 2)))
cwnd                 = min(cwnd + floor((W_target − cwnd) × segment / cwnd),
                           2 × maxInFlightBytes)
```

`maxInFlightBytes` 初值等于初窗，有确认事件时取历史值和本次 `priorInFlight` 的较大值。直观上，时间早于 K 走立方曲线的左侧，越过原点后探测更大的窗口，实际每次 ACK 只按目标差值折算增加，还要满足在途历史上界。源码里 fast convergence 的开关为 1，但当前拥塞事件函数先把 `windowMax` 赋值为 `ccWindow`，随即检查 `windowMax > ccWindow`，因此按这个顺序走不到该二次缩放分支。[窗口增长与 fast convergence](eat/src/core/congestion_control/cubic_sender/cubic_sender.c#L67)

例如，`segment = 1,460 B`，当前窗和原点都取 20,000 B，`t − K = 2,048 ms`，本次确认 8,000 B。整数公式给出 `delta_B = 4,672 B`，曲线目标为 24,672 B。单次 ACK 的目标受 `A/2` 限制后变成 24,000 B，本次实际只增加 `floor(4,000 × 1,460 / 20,000) = 292 B`。该例假定历史在途上界未生效。

**CUBIC 的速率。** 基准 `R = floor(8 × cwnd × 1,000,000 / SRTT_us)` bit/s。慢启动取 `2R`，拥塞避免 epoch 已建立时取 `R + (R >> 2)`，两者之间的过渡阶段取 `R`。例如固定 `cwnd = 14,600 B`、`SRTT = 40 ms` 对比增益，基准 2.92 Mb/s，慢启动 5.84 Mb/s，已建立 epoch 时 3.65 Mb/s。对 1,200 B 包，相应的理想间隔约为 3,287、1,643、2,630 µs。窗口和 RTT 在真实连接中会一起变化。[CUBIC 速率实现](eat/src/core/congestion_control/cubic_sender/cubic_sender.c#L214) · [速率单位](eat/src/core/congestion_control/congestion_common.h#L37)

## Pacing 怎样决定发包时刻

BBR/CUBIC 提供目标速率，公用的 `EAT_PacketPacing` 将其变成一个理想的下次发包时刻。它保存 `burstTokens`、`lumpyTokens`、`idealNextPacketSendTime` 和 `pacingLimited`。本实现用软件时钟和 worker 的 alarm 调度。[状态定义](eat/src/core/packet_pacing.h#L27) · [pacing 实现](eat/src/core/packet_pacing.c)

### 每发一包，怎样更新时间轴

1. **入口。** `EAT_PacketSentManagerOnPacketSent` 在拥塞控制开启且包属于 Application Data 空间时调用 pacer，传入的是发本包前的在途字节数。pacer 先调用控制器的 `onPacketSent`，供 BBR 采样，如果包没有可重传帧，在这一步后返回。[发送管理器记账与调用](eat/src/core/generic/packet_sent_manager.c#L267) · [pacer 入口](eat/src/core/packet_pacing.c#L36)
2. **初次突发。** 初始有 10 个 `burstTokens`。若发包前在途为 0，且控制器的 recovery 查询返回 false，补到 `min(10, floor(cwnd / 1,460))`。消耗 burst token 时把理想发包时刻和延迟余量清零，并设置 `pacingLimited = false`。BBR 提供 recovery 查询，CUBIC 的该回调为空，公用 wrapper 此时返回 true，所以 CUBIC 不走这条空闲补 token 路径，仍有初始化的 10 个 token。[burst 与补充条件](eat/src/core/packet_pacing.c#L24) · [公共 wrapper](eat/src/core/congestion_control/congestion_sender.h#L172) · [CUBIC 回调表](eat/src/core/congestion_control/cubic_sender/cubic_sender.c#L270)
3. **把字节变成时间增量。** burst token 用完后，以 `R = max(ccPacingRate, powerStartRate)` 算 `delay_us = floor(encryptedLen × 8 × 1,000,000 / R)`。速率为 0 时直接返回。间隔按包的实际加密长度折算。`delayRemain` 虽有字段，当前代码没有把每次除法的余数加回时间轴。[时间增量](eat/src/core/packet_pacing.c#L67)
4. **允许小批发包。** 上次处于非 pacing-limited 状态，或小批 token 已耗尽时，重设 `lumpyTokens = max(1, min(2, floor(0.25 × cwnd / 1,460)))`。带宽估计低于 1.2 Mb/s 时强制为 1。每个受这段逻辑管理的包消耗一个 token。token 是包数，定时轴仍用各包实际加密长度累计。[lumpy 计算](eat/src/core/packet_pacing.c#L74) · [阈值常量](eat/src/core/congestion_control/congestion_common.h#L26)
5. **累计或重锚。** 若原来 `pacingLimited = true`，令 `idealNextPacketSendTime += delay_us`，否则从本包实际发送时间起算，`idealNextPacketSendTime = sentTime + delay_us`。最后用 `CanSend(发前在途 + 本包长度)` 重新设置 `pacingLimited`。跨过 cwnd 时它转为 false，之后恢复发送会重新锚定。持续可发时，累加使用历史理想时刻，保留先前定时偏差，而不是每包都从实际时刻重置。[时间轴更新](eat/src/core/packet_pacing.c#L84)

### 下一包何时能发

```text
当 inFlight >= effectiveCwnd：
    next = now + max(floor(minRTT / 2), granularityUs)
否则，遇到以下任意条件：
    burstTokens > 0，lumpyTokens > 0，inFlight == 0，或 idealNext <= now
    next = now
否则，若 idealNext > now + granularityUs：
    next = idealNext
其余情况：
    next = now
```

先判断 cwnd，因此有 burst/lumpy token 也需要窗口放行。上式的 minRTT 来自发送管理器的通用 RTT 状态，粒度默认 1,000 µs。在窗口紧满时，`minRTT/2` 是再次检查的定时参考，处理 ACK 可以提前释放窗口并清掉 pacing alarm。[时间判定](eat/src/core/packet_pacing.c#L96) · [默认粒度](eat/src/core/defines.h#L130) · [ACK 后清 alarm](eat/src/core/connection.c#L2459)

### 从理想时刻到工作线程和 UDP

- **设置和到期。** `EAT_ConnSetPacingAlarm` 在握手完成、连接打开和启用拥塞控制时运行，取本轮起点与最近收、发时间的最大值作为 `now`。如返回立即发送就清 alarm，否则设定到期。worker 的处理循环先处理收包、再清除到期告警、再 flush，pacing 告警本身的回调为空，清除它就解除普通组包的门禁。普通 flush 的包上限默认为 64，I/O 阻塞也会中断组包。[设定告警](eat/src/core/connection.c#L981) · [连接定时器](eat/src/core/connection.c#L1300) · [worker 驱动](eat/src/core/generic/generic_proto.c#L379) · [发送上限](eat/src/core/defines.h#L104)
- **旁路和边界。** 窗口阻塞时，控制帧路径保留 ACK、CONNECTION_CLOSE 及版本协商的绕过标志，版本协商还有自己的组包检查。普通组包函数将 pending PTO 和内部 Power Start 放在拥塞与 pacing 检查之前。Power Start 需同时配置字节量和速率，RCP 默认配置为 0，本提交可见减少剩余量的内联函数，但在源码树中未找到调用，所以不按设定字节量给出运行期退出断言。[组包门禁](eat/src/core/sender.c#L171) · [控制帧旁路配置](eat/src/core/sender.h#L56) · [Power Start 初始化](eat/src/core/generic/packet_sent_manager.c#L213) · [剩余额度](eat/src/core/generic/packet_sent_manager.h#L135)
- **I/O 重试。** 如果绑定层第一次没有接受一个已经组好的包，发送器把它放入 `pendingPacketList`。下一次 flush 先尝试这批已组包的缓冲，成功后更新发送记账。该循环直接重试绑定层，普通新包的 cwnd/pacing 检查发生在之后的组包路径。[失败入队](eat/src/core/sender.c#L838) · [待发送队列重试](eat/src/core/sender.c#L730)
- **实际发包间隔。** 记录的 `sentTime` 来自绑定层接受 UDP 缓冲后的 EAT 软件时钟，绑定层有 flush，huio 还支持 UDP GSO。ACK 到达、pacer 允许提前一个定时粒度、同一轮的小批量发送及内核排队，都可改变抓包所见间隔。对于高带宽场景，需要同时看多包平均速率和突发大小。[发送时戳与 flush](eat/src/core/sender.c#L699) · [GSO 路径](eat/src/io_framework/huio/datapath/epoll/huio_datapath_epoll.c#L721)

**小批量算例。** 假设稳定阶段加密包长 1,200 B，速率为 4.8 Mb/s，窗口和 I/O 均有余量，已用完初始 burst，`lumpyTokens` 每批可取 2。第一包在 `t=0` 发出后，理想时刻是 `t=2 ms`，但还有一个小批 token，第二包可以紧跟着发。若第二包也近似在 `t=0` 被 I/O 接受，理想时刻继续累计到 `t=4 ms`，此时两枚 token 用完且理想时间领先超过 1 ms，下一次一般等到 alarm 到期或先有 ACK 解除门禁。单独看第一、第二包的间隔会低估该实现的理想平均间隔。[小批与定时逻辑](eat/src/core/packet_pacing.c#L74)

## 如何对照日志或抓包

| 想解释的现象 | 应同时记录 |
| --- | --- |
| cwnd 变化与减窗 | 算法、模式、常规和有效 cwnd、恢复窗口、ACK 前后在途量、新确认量、丢失量。BBR 统计中的 `cwnd` 是内部成员，PROBE_RTT/Recovery 的实际放行窗看 getter。[统计采集](eat/src/core/network_quality_report.c#L184) · [有效窗](eat/src/core/congestion_control/bbr_sender/bbr_sender.c#L634) |
| 发送节奏与突发 | `encryptedLen`、目标速率、token、理想时间、alarm、软件与抓包时间。EAT `pacingRate` 在算法中是 bit/s，`eat.h` 的同名统计字段注释写作 bytes/s，但统计实现直接复制 BBR 变量。[单位来源](eat/src/core/congestion_control/congestion_common.h#L37) · [字段注释](eat/include/eat.h#L197) · [统计赋值](eat/src/core/network_quality_report.c#L209) |
| 多流完成时延 | Stream ID、FIN、接收端每流连续偏移和应用块边界、活跃列表顺序、流控以及重传事件。把各流的首包与最后所需连续字节收到的时间分别记下来。[发送轮转](eat/src/core/sender.c#L420) · [接收缓冲](eat/src/core/stream/stream_receive_buffer.h#L43) |
