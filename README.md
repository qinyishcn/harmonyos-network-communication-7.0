# remote_communication

#### 简介

Remote Communication Kit提供远场通信能力，当前包括RCP场景化HTTP协议栈和URPC远程过程调用库。

#### 系统架构

![1001](img/1001.png)

#### 目录

├── rcp
│   ├── frameworks
│   │   ├── c
│   │   │   └── rcp
│   │   │       ├── common
│   │   │       └── http_session
│   │   ├── js
│   │   │   └── napi
│   │   │       └── rcp
│   │   │           ├── include
│   │   │           └── src
│   │   │               └── ts
│   │   └── native
│   │       ├── rcp
│   │       │   ├── include
│   │       │   │   └── rcp
│   │       │   │       ├── cache
│   │       │   │       │   ├── persistent
│   │       │   │       │   └── response
│   │       │   │       └── curl
│   │       │   └── src
│   │       │       ├── cache
│   │       │       │   ├── persistent
│   │       │       │   └── response
│   │       │       └── curl
│   │       └── synchronization
│   │           └── include
│   ├── interfaces
│   │   ├── innerkits
│   │   │   └── include
│   │   │       └── rcp
│   │   └── kits
│   │       └── c
│   └── utils
│       ├── include
│       └── src
└── urpc
    ├── frameworks
    │   └── js
    │       └── napi
    │           └── urpc
    │               └── src
    │                   └── ts
    └── src

#### 说明

基于HTTP协议提供场景化通信能力。

#### 相关仓

third_part_curl

