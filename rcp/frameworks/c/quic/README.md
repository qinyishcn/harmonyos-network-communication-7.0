# RCP QUIC 源码导读

协议数据结构、包头、多流调度、拥塞窗口和发包节奏见 [RCP QUIC 协议与实现详解](PROTOCOL.zh-CN.md)。

[拥塞窗口与 Pacing 计算报告](CWND-PACING.zh-CN.md)给出了 ACK 到发包的全景图，以及 BBR、CUBIC 和公用 pacer 的逐步算例。

本文对应 `communication_network_communication` 仓库的 `7.0-release` 分支，上游提交为 `aa5d7567ea4c38221a6c9bf4ba7b823f3d77d811`。仓库包含 Remote Communication Kit 的 RCP 和 URPC。本目录实现 RCP 的原生 QUIC 客户端接口及其 EAT 传输层。组件总览见[仓库原有 README](../../../../README.md)。[上游 QUIC 目录](https://gitcode.com/harmonyos-sdk-for-openharmony/communication_network_communication/tree/7.0-release/rcp/frameworks/c/quic)

## 接口与调用路径

应用从 [`rcp_quic.h`](../../../interfaces/kits/c/rcp_quic.h) 使用 `HMS_Rcp_Quic*` 接口。头文件规定了参数、回调和错误码，用法可以按以下顺序阅读。

1. 用 `HMS_Rcp_QuicCreateSession` 创建会话，用 `HMS_Rcp_QuicConnCreate` 创建连接并传入 ALPN。调用 `HMS_Rcp_QuicConnSetOpt` 可设置连接回调、DNS、TLS 证书选项、超时和部分传输参数。[连接实现](quic_eat_conn.cpp) · [选项实现](quic_eat_setopt.cpp)
2. `HMS_Rcp_QuicConnConnect` 检查网络权限，解析目标地址，创建 EAT 客户端实例并将它交给 worker。函数返回成功表示连接已启动，握手结果由连接回调报告。[连接实现](quic_eat_conn.cpp) · [worker](eat/src/core/worker.c)
3. `HMS_Rcp_QuicConnStreamOpen` 打开单向或双向流，`HMS_Rcp_QuicConnStreamSend` 通过 EAT 发送缓冲区向量并支持设置 FIN。`HMS_Rcp_QuicConnStreamWantRead` 通知 EAT 应用可继续接收数据，数据由回调交付。可以查询连接和流信息，按需重置或关闭流，最后销毁连接和会话。[流接口实现](quic_eat_stream.cpp) · [信息查询实现](quic_eat_getinfo.cpp)

以上路径提供 QUIC 流接口。ALPN 用于协商应用层协议。要追踪具体应用层报文，还需要找到调用这些接口的代码。

## 传输层从哪里读

| 关注点 | 源码入口 |
| --- | --- |
| EAT 配置与事件驱动 | [`eat.h`](eat/include/eat.h)、[`api.c`](eat/src/core/api.c)、[`worker.c`](eat/src/core/worker.c) |
| 连接状态与数据收发 | [`connection.c`](eat/src/core/connection.c)、[`sender.c`](eat/src/core/sender.c)、[`receiver.c`](eat/src/core/receiver.c) |
| 包号空间、ACK 与丢包检测 | [`packet_received_manager.c`](eat/src/core/generic/packet_received_manager.c)、[`packet_sent_manager.c`](eat/src/core/generic/packet_sent_manager.c)、[`loss_detector.c`](eat/src/core/congestion_control/loss_detector.c) |
| 拥塞控制与发送节奏 | [`congestion_sender.c`](eat/src/core/congestion_control/congestion_sender.c)、[`bbr_sender.c`](eat/src/core/congestion_control/bbr_sender/bbr_sender.c)、[`cubic_sender.c`](eat/src/core/congestion_control/cubic_sender/cubic_sender.c)、[`packet_pacing.c`](eat/src/core/packet_pacing.c) |
| 流状态、发送缓冲与接收重组 | [`stream.c`](eat/src/core/stream/stream.c)、[`stream_send_buffer.c`](eat/src/core/stream/stream_send_buffer.c)、[`stream_receive_buffer.c`](eat/src/core/stream/stream_receive_buffer.c) |
| TLS、证书和底层 I/O | [`crypto.c`](eat/src/core/generic/crypto.c)、[`quic_certificate.cpp`](quic_certificate.cpp)、[`io_ops.c`](eat/src/io_framework/io_ops.c)、[`huio_datapath_epoll.c`](eat/src/io_framework/huio/datapath/epoll/huio_datapath_epoll.c) |

EAT 同时编译 CUBIC 和 BBR。通用 EAT 配置默认是 CUBIC，RCP 的 `QuicConnectionContext` 在初始化时覆盖为 BBR，因此 `HMS_Rcp_Quic*` 连接实际使用 BBR。对外的 `HMS_Rcp_QuicConnSetOpt` 提供 DNS、TLS 和部分传输参数等选项。[EAT 默认值](eat/src/core/defines.h) · [RCP 连接初始化](quic_eat_setopt.h#L97) · [EAT 算法分派](eat/src/core/congestion_control/congestion_sender.c) · [RCP 选项实现](quic_eat_setopt.cpp)

## 构建与验证

[`BUILD.gn`](BUILD.gn) 定义 `rcp_quic` 共享库目标。在非模拟器配置中，目标从源码编译 RCP QUIC 封装、EAT 和 huio 的 epoll 数据路径，并依赖 BoringSSL、NetManager、HiLog 等组件。[导出脚本](rcp_quic.map)将公开符号匹配范围限定为 `HMS_Rcp_*`。[组件构建配置](../../../../bundle.json)

该目标依赖上级系统源码树里的 GN 和组件依赖。本文基于该提交的源码与构建配置核对，尚未进行设备构建或端到端互通测试。
