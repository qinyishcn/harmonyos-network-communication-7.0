# remote_communication

RCP QUIC 的 ACK 到发包全景图、源码公式和算例见[拥塞窗口与 Pacing 计算报告](rcp/frameworks/c/quic/CWND-PACING.zh-CN.md)。

#### 简介

Remote Communication Kit提供远场通信能力，当前包括RCP场景化HTTP协议栈和URPC远程过程调用库。它为应用提供了封装好的 NAPI 接口，让应用能够便捷、快速地向服务器发起基于 HTTP 协议的数据请求。

Remote Communication Kit包含RCP和URPC两大核心功能。

* **RCP**：专注于标准HTTP协议的数据请求。提供 GET、POST 等标准HTTP方法，支持自定义DNS、拦截器、证书校验等高级特性 。适用于绝大多数需要与标准HTTP服务器（如RESTful API）进行通信的场景，例如App登录、获取运动数据、上传下载文件等 。

* **URPC**：让用户像调用本地函数一样调用远程服务 。支持在弱网环境下稳定传输，可利用Wi-Fi和蜂窝网络多路并发传输，并提供请求的取消、优先级设置等功能 。适用于需要与后端服务进行更紧密、更高效通信的场景，尤其适合对弱网抗性、传输速度有高要求的内部服务调用。

#### 系统架构

![1001](img/1001.png)

#### 目录

```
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
    ├── flowbuf
    │   ├── export/cpp
    │   ├── include
    │   └── src
    ├── rpc_core
    │   ├── include
    │   └── src
    ├── rpc_cpp
    │   ├── include
    │   ├── interface
    │   └── src
    ├── frameworks
    │   └── js
    │       └── napi
    │           └── urpc
    │               ├── include
    │               └── src
    │                   └── ts
    └── test
        ├── idl
        ├── include
        ├── messages
        └── src
```

### 产品配置
以 UIS7885 为例，编辑文件：vendor/revoview/wukong100/config.json

#### 添加配置示例：
```
"subsystem": "communication",
  "components": [
    {
      "component": "remote_communication",
      "features": []
    }
  ]
```

#### 参数说明：
- subsystem：子系统名称，必须与子系统配置一致
- component：部件名称，必须与 bundle.json 中的 name 一致
- features：部件特性配置（可选）

### 部件配置
  编辑文件：/foundation/communication/remote_communication/bundle.json

    ```
    {
      "name": "@ohos/remote_communication",
      "version": "3.1.0",
      "description": "Extension service of network connectivity",
      "publishAs": "code-segment",
      "homePage": "",
      "repository": "",
      "language": "",
      "scripts": {},
      "envs": [],
      "dirs": [],
      "author": {},
      "contributors": [],
      "segment": {
        "destPath": "//foundation/communication/remote_communication/"
      },
      "include": [
        "third_party/json/include"
      ],
      "component": {
        "name": "remote_communication",
        "subsystem": "communication",
        "syscap": [
          "SystemCapability.Collaboration.RemoteCommunication",
          "SystemCapability.Security.Huks.Core",
          "SystemCapability.Security.Huks.Extension"
        ],
        "adapted_system_type": [
          "standard"
        ],
        "rom": "10MB",
        "ram": "15MB",
        "deps": {
          "components": [
            "ipc",
            "safwk",
            "hilog",
            "samgr",
            "access_token",
            "c_utils",
            "ability_base",
            "common_event_service",
            "ability_runtime",
            "config_policy",
            "cJSON",
            "init",
            "napi",
            "eventhandler",
            "ffrt",
            "netmanager_base",
            "battery_manager",
            "wifi",
            "core_service",
            "cellular_data",
            "hisysevent",
            "hitrace",
            "hiprofiler",
            "time_service",
            "hiappevent",
            "bounds_checking_function",
            "curl",
            "libuv",
            "openssl",
            "bundle_framework",
            "json",
            "cares",
            "huks",
            "ets_frontend"
          ],
          "third_party": [
            "libbpf",
            "zlib"
          ]
        },
        "build": {
          "group_type": {
            "base_group": [],
            "fwk_group": [],
            "service_group": []
          },
          "sub_component": [
            "//foundation/communication/remote_communication/rcp:rcp",
            "//foundation/communication/remote_communication/rcp/frameworks/c/rcp:rcp_c",
            "//foundation/communication/remote_communication/rcp:prefer_cellular_regex_list",
            "//foundation/communication/remote_communication/urpc:urpc",
            "//foundation/communication/remote_communication/urpc:urpc_native",
            "//foundation/communication/remote_communication/urpc:flowbuffer_native",
            "//foundation/communication/remote_communication/urpc:urpc_test_server",
            "//foundation/communication/remote_communication/urpc:urpc_test_client"
          ],
          "inner_kits": [
            {
              "type": "so",
              "name": "//foundation/communication/remote_communication/rcp:collaboration_rcp_native",
              "header": {
                "header_files": [
                  "rcp/session.h",
                  "rcp/request.h"
                ],
                "header_base": "//foundation/communication/remote_communication/rcp/interfaces/innerkits/include"
              }
            },
            {
              "type": "so",
              "name": "//foundation/communication/remote_communication/urpc:flowbuffer_native",
              "header": {
                "header_files": [
                  "flowbuffer.h"
                ],
                "header_base": "//foundation/communication/remote_communication/urpc/flowbuf/export/cpp"
              }
            },
            {
              "type": "so",
              "name": "//foundation/communication/remote_communication/urpc:urpc_native",
              "header": {
                "header_files": [
                  "urpc.h"
                ],
                "header_base": "//foundation/communication/remote_communication/urpc/rpc_cpp/interface"
              }
            }
          ]
        }
      }
    }
    ```
  - 关键字段说明：
  - name	部件名称，需与产品配置一致
  - version 版本号  
  - description 描述信息

### RCP模块配置
- 编辑文件：foundation/communication/remote_communication/rcp/BUILD.gn
```
import("//build/ohos.gni")
import("//foundation/communication/remote_communication/remote_communication.gni")
import("//build/config/components/ets_frontend/es2abc_config.gni")
import("//build/config/components/ace_engine/ace_gen_obj.gni")


action("build_ts_js") {
  script = "//foundation/communication/remote_communication/rcp/build_ts_js.py"

  outFile_Path = target_out_dir + "/" + current_cpu
  args = [
    "--dst-file",
    rebase_path(target_out_dir + "/collaboration_rcp.js"),
    "--module-path",
    rebase_path("/foundation/communication/remote_communication/rcp"),
    "--out-file",
    rebase_path(outFile_Path + "/collaboration_rcp.js"),
    "--out-filePath",
    rebase_path(outFile_Path),
    "--relative-path",
    rebase_path("//", root_build_dir),
  ]
  outputs = [ target_out_dir + "/collaboration_rcp.js" ]
}

es2abc_gen_abc("gen_collaboration_rcp_abc") {
  extra_visibility = [ ":*" ]
  src_js = rebase_path(target_out_dir + "/collaboration_rcp.js")
  dst_file = rebase_path(target_out_dir + "/collaboration_rcp.abc")
  in_puts = [ target_out_dir + "/collaboration_rcp.js" ]
  out_puts = [ target_out_dir + "/collaboration_rcp.abc" ]
  extra_args = [ "--module" ]
  extra_dependencies = [":build_ts_js"]
}

abc_output_path = get_label_info(":collaboration_rcp_abc", "target_out_dir")

gen_obj("collaboration_rcp_js") {
  input = "$target_out_dir/collaboration_rcp.js"
  if (use_mac || use_mingw_win || use_ios || use_linux) {
    xml_obj_path = abc_output_path + "/collaboration_rcp_js.c"
  } else {
    xml_obj_path = abc_output_path + "/collaboration_rcp_js.o"
  }
  output = xml_obj_path
  snapshot_dep = [":build_ts_js"]
}

gen_obj("collaboration_rcp_abc") {
  input = "$target_out_dir/collaboration_rcp.abc"
  if (use_mac || use_mingw_win || use_ios || use_linux) {
    xml_obj_path = abc_output_path + "/collaboration_rcp_abc.c"
  } else {
    xml_obj_path = abc_output_path + "/collaboration_rcp_abc.o"
  }
  output = xml_obj_path
  snapshot_dep = [ ":gen_collaboration_rcp_abc" ]
}

collaboration_rcp_native_sources = [
  "frameworks/native/rcp/src/request.cpp",
  "frameworks/native/rcp/src/response.cpp",
  "frameworks/native/rcp/src/configuration.cpp",
  "frameworks/native/rcp/src/session.cpp",
  "frameworks/native/rcp/src/ssl_utils.cpp",
  "frameworks/native/rcp/src/http_session.cpp",
  "frameworks/native/rcp/src/request_content.cpp",
  "frameworks/native/rcp/src/cache/persistent/cache.cpp",
  "frameworks/native/rcp/src/cache/persistent/file_system.cpp",
  "frameworks/native/rcp/src/cache/persistent/folder_storage_serialization.cpp",
  "frameworks/native/rcp/src/cache/persistent/folder_storage.cpp",
  "frameworks/native/rcp/src/cache/persistent/hybrid_cache.cpp",
  "frameworks/native/rcp/src/cache/persistent/lru_memory_cache.cpp",
  "frameworks/native/rcp/src/cache/persistent/read_write_binary_file.cpp",
  "frameworks/native/rcp/src/cache/persistent/write_through_storage.cpp",
  "frameworks/native/rcp/src/cache/response/response_cache.cpp",
  "frameworks/native/rcp/src/cache/response/response_serialization.cpp",
  "frameworks/native/rcp/src/cache/async_response_cache.cpp",
  "frameworks/native/rcp/src/curl/curl_request_content.cpp",
  "frameworks/native/rcp/src/curl/curl_dns_rule.cpp",
  "frameworks/native/rcp/src/curl/curl_headers.cpp",
  "frameworks/native/rcp/src/curl/curl_error_convertor.cpp",
  "frameworks/native/rcp/src/curl/curl_response_parser.cpp",
  "frameworks/native/rcp/src/curl/curl_request_parser.cpp",
  "frameworks/native/rcp/src/curl/curl_request_proxy.cpp",
  "frameworks/native/rcp/src/curl/curl_configuration.cpp",
  "frameworks/native/rcp/src/curl/epoll_multi_driver.cpp",
  "frameworks/native/rcp/src/curl/epoll_request_handler.cpp",
  "frameworks/native/rcp/src/http_options.cpp",
  "frameworks/native/rcp/src/curl/curl_easy_helper.cpp",
  "frameworks/native/rcp/src/curl/from_callback_request_body_provider.cpp",
  "frameworks/native/rcp/src/curl/to_callback_response_body_recorder.cpp",
  "frameworks/native/rcp/src/curl/to_simple_callback_response_body_recorder.cpp",
  "frameworks/native/rcp/src/curl/to_memory_response_body_recorder.cpp",
  "frameworks/native/rcp/src/curl/transfer_pause_state.cpp",
  "frameworks/native/rcp/src/curl/progress_reporter.cpp",
  "frameworks/native/rcp/src/curl/response_headers_handler.cpp",
  "frameworks/native/rcp/src/data_recorder.cpp",
  "frameworks/native/rcp/src/data_requester.cpp",
  "utils/src/network_profiler_utils.cpp",
  "utils/src/rcp_native_common_utils.cpp",
  "utils/src/tlv_utils.cpp",
  "utils/src/request_tracer.cpp",
  "utils/src/rcp_error_utils.cpp",
]

collaboration_rcp_native_external_deps = [
  "c_utils:utils",
  "hilog:libhilog",
  "hiprofiler:libnetwork_profiler",
  "hitrace:hitrace_meter",
  "netmanager_base:net_conn_manager_if",
  "netmanager_base:net_security_config_if",
  "netmanager_base:netsys_client",
  "curl:curl_shared_http3",
  "bounds_checking_function:libsec_shared",
  "init:libbegetutil",
  "json:nlohmann_json_static"
]
collaboration_rcp_native_include_dirs = [
  "frameworks/native/rcp/include",
  "frameworks/native/synchronization/include",
  "interfaces/innerkits/include",
  "utils/include",
]

ohos_shared_library("rcp_dfx") {
  sources = [
    "utils/src/rcp_dfx.cpp",
  ]
  branch_protector_ret = "pac_ret"
  include_dirs = [
    "utils/include",
  ]
  external_deps =[
    "hilog:libhilog",
    "hisysevent:libhisysevent",
    "hitrace:libhitracechain",
    "netmanager_base:net_conn_manager_if",
  ]
  subsystem_name = "communication"
  part_name = "remote_communication"
}

ohos_shared_library("rcp_network_listener") {
  sources = [
    "frameworks/native/rcp/src/cellular_connection_callback.cpp",
    "frameworks/native/rcp/src/default_network_listener.cpp",
    "frameworks/native/rcp/src/system_proxy.cpp",
    "frameworks/native/rcp/src/vpn_network_listener.cpp",
  ]
  branch_protector_ret = "pac_ret"
  include_dirs = collaboration_rcp_native_include_dirs
  deps = [ ":rcp_dfx" ]
  external_deps = [
    "c_utils:utils",
    "hilog:libhilog",
    "ipc:ipc_single",
    "netmanager_base:net_conn_manager_if",
    "safwk:system_ability_fwk",
    "common_event_service:cesfwk_innerkits",
    "curl:curl_shared_http3"
  ]
  defines = [ "USE_NETMANAGER_PROXY" ]
  subsystem_name = "communication"
  part_name = "remote_communication"
}
config("collaboration_rcp_native_public_config") {
  visibility = [ ":*" ]
  include_dirs = [
    "interfaces/innerkits/include",
    "utils/include",
  ]
}
ohos_shared_library("collaboration_rcp_native") {
  public_configs = [":collaboration_rcp_native_public_config"]
  branch_protector_ret = "pac_ret"
  sources = collaboration_rcp_native_sources
  include_dirs = collaboration_rcp_native_include_dirs
  deps = [
    ":rcp_dfx",
    ":rcp_network_listener",
    ":rcp_external_deps",
  ]
  external_deps = collaboration_rcp_native_external_deps
  external_deps += [ "cares:c_ares" ]
  if (network_communication_http_boringssl) {
    external_deps += [
      "netmanager_enhanced:ssl_boringssl",
    ]
    version_script = "rcp_native.map"
  } else {
    external_deps += [
      "openssl:libcrypto_shared",
      "openssl:libssl_shared",
    ]
  }
  defines = [
    "USE_ARES",
    "USE_NETMANAGER_PROXY",
  ]
  if (is_ohos && is_standard_system && !is_arkui_x && product_name != "ohos-sdk") {
    defines += [ "ENABLE_FFRT_IF_NOT_SDK" ]
    external_deps += [ "ffrt:libffrt" ]
  }
  if (defined(is_emulator) && is_emulator) {
    defines += [ "EMULATOR" ]
  }
  subsystem_name = "communication"
  part_name = "remote_communication"
  remove_configs = [ "//build/config/compiler:no_rtti" ]
  cflags = [ 
    "-frtti",
    "-fstack-protector-all"
  ]
}

collaboration_rcp_napi_sources = [
  "frameworks/js/napi/rcp/src/napi_callback_parser.cpp",
  "frameworks/js/napi/rcp/src/napi_parser.cpp",
  "frameworks/js/napi/rcp/src/napi_manager.cpp",
  "frameworks/js/napi/rcp/src/collaboration_rcp.cpp",
  "frameworks/js/napi/rcp/src/fetch_context.cpp",
  "frameworks/js/napi/rcp/src/sendable_parser.cpp",
  "frameworks/js/napi/rcp/src/session_context.cpp",
  "frameworks/js/napi/rcp/src/napi_data_recorder.cpp",
  "frameworks/js/napi/rcp/src/napi_data_requester.cpp",
  "frameworks/js/napi/rcp/src/napi_response_cache.cpp",
  "frameworks/js/napi/rcp/src/napi_cache_call_context.cpp",
  "frameworks/js/napi/rcp/src/napi_cache_entities_parser.cpp",
  "frameworks/js/napi/rcp/src/napi_cache_callback_context.cpp",
  "utils/src/napi_utils.cpp"
]
collaboration_rcp_napi_deps = [
  ":collaboration_rcp_native",
  ":gen_obj_src_collaboration_rcp_abc",
  ":gen_obj_src_collaboration_rcp_js",
]
collaboration_rcp_napi_external_deps = [
  "hilog:libhilog",
  "napi:ace_napi",
  "netmanager_base:net_conn_manager_if",
  "bounds_checking_function:libsec_shared",
  "json:nlohmann_json_static",
]
collaboration_rcp_napi_include_dirs = [
  "frameworks/js/napi/rcp/include",
  "utils/include",
] + collaboration_rcp_native_include_dirs
ohos_source_set("collaboration_rcp_static") {
  sources = collaboration_rcp_napi_sources
  include_dirs = collaboration_rcp_napi_include_dirs
  deps = collaboration_rcp_napi_deps
  external_deps = collaboration_rcp_napi_external_deps
  if (is_ohos && is_standard_system && !is_arkui_x && product_name != "ohos-sdk") {
    defines = [ "ENABLE_FFRT_IF_NOT_SDK" ]
    external_deps += [ "ffrt:libffrt" ]
  }
  subsystem_name = "communication"
  part_name = "remote_communication"
  remove_configs = [ "//build/config/compiler:no_rtti" ]
  cflags = [ 
    "-frtti",
    "-fstack-protector-all"
  ]
}

ohos_shared_library("rcp") {
  defines = [ "USE_ARES" ]
  branch_protector_ret = "pac_ret"
  deps = [ ":collaboration_rcp_static" ]
  external_deps = [ "hilog:libhilog" ]
  subsystem_name = "communication"
  part_name = "remote_communication"
  relative_install_dir = "module/hms/collaboration"
}

ohos_shared_library("rcp_external_deps") {
  sources = [
    "utils/src/rcp_external_deps.cpp",
  ]
  branch_protector_ret = "pac_ret"
  include_dirs = [
    "utils/include",
  ]
  external_deps = [
    "hilog:libhilog",
    "bundle_framework:appexecfwk_base",
    "bundle_framework:appexecfwk_core",
    "safwk:system_ability_fwk",
    "samgr:samgr_proxy",
    "c_utils:utils",
    "ipc:ipc_single",
  ]
  subsystem_name = "communication"
  part_name = "remote_communication"
}

ohos_prebuilt_etc("prefer_cellular_regex_list") {
  source = "./prefer_cellular_regex_list.txt"
  install_enable = true
  part_name = "remote_communication"
  subsystem_name = "communication"
}
```

### URPC模块配置
- 编辑文件：foundation/communication/remote_communication/urpc/BUILD.gn
- 主要编译目标说明：
  - `urpc_core`：RPC 核心库，负责底层传输、压缩、线程池等
  - `flowbuffer_native`：FlowBuffer 序列化运行时库
  - `urpc_native`：URPC C++ 主库，对外暴露 `urpc.h` 接口
  - `urpc`：NAPI/ArkTS 绑定库，供应用层调用
  - `urpc_test_server` / `urpc_test_client`：测试用 RPC 服务端/客户端
```
import("//build/ohos.gni")
import("//build/config/components/ace_engine/ace_gen_obj.gni")
import("//build/config/components/ets_frontend/es2abc_config.gni")
import("//foundation/communication/remote_communication/remote_communication.gni")

# ============================================
# urpc_core - Core RPC library
# ============================================
ohos_shared_library("urpc_core") {
    sanitize = {
      cfi = true
      cfi_cross_dso = true
      debug = false
    }
    branch_protector_ret = "pac_ret"

    cflags = [
      "-Wall",
      "-DSSL_AND_CRYPTO_INCLUDED",
      "-DNSTACKX_WITH_HMOS_LINUX",
      "-DNSTACKX_DEVICE_L2",
      "-DENABLE_USER_LOG",
      "-DNO_WITH_LZ4",
      "-DBUILD_WITH_UNITRANS",
      "-DOHOS_DEBUG",
      "-D_FORTIFY_SOURCE=2",
      "-O2",
      "-fstack-protector-all"
    ]
    cflags_cc = cflags
    include_dirs = [
      "$URPC_DIR/rpc_core/include",
      "$URPC_DIR/rpc_core/include/threadpool",
      "$URPC_DIR/rpc_core/include/urma"
    ]
    sources = [
      "$URPC_DIR/rpc_core/src/dcp_rpc_compress.c",
      "$URPC_DIR/rpc_core/src/dcp_rpc_data.c",
      "$URPC_DIR/rpc_core/src/dcp_rpc_data_inner.c",
      "$URPC_DIR/rpc_core/src/dcp_rpc_list.c",
      "$URPC_DIR/rpc_core/src/dcp_rpc_time.c",
      "$URPC_DIR/rpc_core/src/dcp_rpc_verification.c",
      "$URPC_DIR/rpc_core/src/threadpool/dcp_rpc_threadpool.c",
      "$URPC_DIR/rpc_core/src/urma/urpc_tcp_adapter.c",
      "$URPC_DIR/rpc_core/src/nstackx_log.c",
      "$URPC_DIR/rpc_core/src/nstackx_timer.c",
      "$URPC_DIR/rpc_core/src/nstackx_util.c",
      "$URPC_DIR/rpc_core/src/sys_log.c",
      "$URPC_DIR/rpc_core/src/sys_util.c"
    ]

    external_deps = [
      "bounds_checking_function:libsec_shared",
      "openssl:libcrypto_shared",
      "openssl:libssl_shared"
    ]

    subsystem_name = "communication"
    part_name = "remote_communication"
}

# ============================================
# flowbuffer - Flow buffer library
# ============================================
ohos_shared_library("flowbuffer_native") {
    sanitize = {
      cfi = true
      cfi_cross_dso = true
      debug = false
    }
    branch_protector_ret = "pac_ret"

    cflags = [
      "-Wall",
      "-D_FORTIFY_SOURCE=2",
      "-O2",
      "-fstack-protector-all"
    ]
    cflags_cc = cflags
    include_dirs = [
      "$URPC_DIR/flowbuf/export/cpp"
    ]
    sources = [
      "$URPC_DIR/flowbuf/export/cpp/flowbuffer.cpp"
    ]

    external_deps = [
      "bounds_checking_function:libsec_shared"
    ]

    part_name = "remote_communication"
    subsystem_name = "communication"
}

# ============================================
# urpc_cpp - Main URPC C++ library
# ============================================
ohos_shared_library("urpc_native") {
    sanitize = {
      cfi = true
      cfi_cross_dso = true
      debug = false
    }
    branch_protector_ret = "pac_ret"

    cflags = [
      "-Wall",
      "-DSSL_AND_CRYPTO_INCLUDED",
      "-DNSTACKX_WITH_HMOS_LINUX",
      "-DNSTACKX_DEVICE_L2",
      "-DENABLE_USER_LOG",
      "-std=c++11",
      "-frtti",
      "-DBUILD_WITH_UNITRANS",
      "-DOHOS_DEBUG",
      "-D_FORTIFY_SOURCE=2",
      "-O2",
      "-fstack-protector-all"
    ]
    use_rtti = true
    cflags_cc = cflags
    include_dirs = [
      "$URPC_DIR/rpc_cpp/include",
      "$URPC_DIR/rpc_cpp/interface",
      "$URPC_DIR/rpc_core/include",
    ]
    sources = [
      "$URPC_DIR/rpc_cpp/src/async_client_tag.cpp",
      "$URPC_DIR/rpc_cpp/src/id_map.cpp",
      "$URPC_DIR/rpc_cpp/src/Instance.cpp",
      "$URPC_DIR/rpc_cpp/src/option.cpp",
      "$URPC_DIR/rpc_cpp/src/raw.cpp",
      "$URPC_DIR/rpc_cpp/src/raw_command.cpp",
      "$URPC_DIR/rpc_cpp/src/service.cpp",
      "$URPC_DIR/rpc_cpp/src/Session.cpp",
      "$URPC_DIR/rpc_cpp/src/stream.cpp",
      "$URPC_DIR/rpc_cpp/src/Stub.cpp",
      "$URPC_DIR/rpc_cpp/src/transform.cpp",
      "$URPC_DIR/rpc_cpp/src/urpc_tool_func.cpp",
    ]

    deps = [
      ":urpc_core",
    ]

    external_deps = [
      "hilog:libhilog",
      "bounds_checking_function:libsec_shared",
      "netmanager_base:net_conn_manager_if"
    ]

    subsystem_name = "communication"
    part_name = "remote_communication"
}

# ============================================
# urpc NAPI - JavaScript binding
# ============================================
action("urpc_build_ts_js") {
  script = "//foundation/communication/remote_communication/rcp/build_ts_js.py"

  outFile_Path = target_out_dir + "/" + current_cpu
  args = [
    "--dst-file",
    rebase_path(target_out_dir + "/collaboration_urpc.js"),
    "--module-path",
    rebase_path("/foundation/communication/remote_communication/urpc"),
    "--out-file",
    rebase_path(outFile_Path + "/collaboration_urpc.js"),
    "--out-filePath",
    rebase_path(outFile_Path),
    "--relative-path",
    rebase_path("//", root_build_dir),
  ]
  outputs = [ target_out_dir + "/collaboration_urpc.js" ]
}

es2abc_gen_abc("gen_collaboration_urpc_abc") {
  extra_visibility = [ ":*" ]
  src_js = rebase_path(target_out_dir + "/collaboration_urpc.js")
  dst_file = rebase_path(target_out_dir + "/collaboration_urpc.abc")
  in_puts = [ target_out_dir + "/collaboration_urpc.js" ]
  out_puts = [ target_out_dir + "/collaboration_urpc.abc" ]
  extra_args = [
    "--module",
    "--source-file=collaboration_urpc.js",
    "--module-record-field-name=collaboration_urpc.js"
  ]
  extra_dependencies = [":urpc_build_ts_js"]
}

abc_output_path = get_label_info(":collaboration_urpc_abc", "target_out_dir")

gen_obj("collaboration_urpc_js") {
  input = "$target_out_dir/collaboration_urpc.js"
  if (use_mac || use_mingw_win || use_ios || use_linux) {
    xml_obj_path = abc_output_path + "/collaboration_urpc.c"
  } else {
    xml_obj_path = abc_output_path + "/collaboration_urpc.o"
  }
  output = xml_obj_path
  snapshot_dep = [":urpc_build_ts_js"]
}

gen_obj("collaboration_urpc_abc") {
  input = "$target_out_dir/collaboration_urpc.abc"
  if (use_mac || use_mingw_win || use_ios || use_linux) {
    xml_obj_path = abc_output_path + "/collaboration_urpc_abc.c"
  } else {
    xml_obj_path = abc_output_path + "/collaboration_urpc_abc.o"
  }
  output = xml_obj_path
  snapshot_dep = [ ":gen_collaboration_urpc_abc" ]
}

urpc_napi_sources = [
  "frameworks/js/napi/urpc/src/collaboration_urpc.cpp",
  "frameworks/js/napi/urpc/src/napi_parser.cpp",
  "frameworks/js/napi/urpc/src/napi_flowbuf.cpp",
  "frameworks/js/napi/urpc/src/napi_manager.cpp",
  "frameworks/js/napi/urpc/src/napi_utils.cpp"
]
urpc_napi_deps = [
  ":urpc_native",
  ":gen_obj_src_collaboration_urpc_abc",
  ":gen_obj_src_collaboration_urpc_js"
]

urpc_napi_external_deps = [
  "hilog:libhilog",
  "napi:ace_napi",
  "bounds_checking_function:libsec_shared"
]
urpc_napi_include_dirs = [
  "frameworks/js/napi/urpc/include",
  "$URPC_DIR/rpc_cpp/interface",
  "$URPC_DIR/rpc_core/include",
]
ohos_source_set("urpc_static") {
  cflags = [
    "-Wall",
    "-DSSL_AND_CRYPTO_INCLUDED",
    "-DNSTACKX_WITH_HMOS_LINUX",
    "-DNSTACKX_DEVICE_L2",
    "-DENABLE_USER_LOG",
    "-std=c++11",
    "-frtti",
    "-DBUILD_WITH_UNITRANS",
    "-DOHOS_DEBUG",
    "-D_FORTIFY_SOURCE=2",
    "-O2",
    "-fstack-protector-all"
  ]
  use_rtti = true
  cflags_cc = cflags
  branch_protector_ret = "pac_ret"
  sources = urpc_napi_sources
  include_dirs = urpc_napi_include_dirs
  deps = urpc_napi_deps
  external_deps = urpc_napi_external_deps
  subsystem_name = "communication"
  part_name = "remote_communication"
}

ohos_shared_library("urpc") {
  deps = [ ":urpc_static" ]
  external_deps = [ "hilog:libhilog" ]
  subsystem_name = "communication"
  part_name = "remote_communication"
  relative_install_dir = "module/hms/collaboration"
  branch_protector_ret = "pac_ret"
}

# ============================================
# urpc test server - supports Kit* test cases
# ============================================
ohos_executable("urpc_test_server") {
  branch_protector_ret = "pac_ret"
  install_enable = true

  sources = [
    "$URPC_DIR/test/src/urpc_test_server_main.cpp",
    "$URPC_DIR/test/src/broker_service.cpp",
    "$URPC_DIR/test/src/flowbuf_codec.cpp",
    "$URPC_DIR/test/src/test_diag.cpp",
  ]

  include_dirs = [
    "$URPC_DIR/test/include",
    "$URPC_DIR/rpc_cpp/include",
    "$URPC_DIR/rpc_cpp/interface",
    "$URPC_DIR/rpc_core/include",
  ]

  cflags = [
    "-Wall",
    "-DSSL_AND_CRYPTO_INCLUDED",
    "-DNSTACKX_WITH_HMOS_LINUX",
    "-DNSTACKX_DEVICE_L2",
    "-DENABLE_USER_LOG",
    "-std=c++11",
    "-frtti",
    "-DBUILD_WITH_UNITRANS",
    "-DOHOS_DEBUG",
    "-D_FORTIFY_SOURCE=2",
    "-O2",
    "-fstack-protector-all"
  ]
  cflags_cc = cflags
  use_rtti = true

  deps = [
    ":urpc_native",
    ":urpc_core",
  ]

  external_deps = [
    "hilog:libhilog",
    "bounds_checking_function:libsec_shared",
    "openssl:libcrypto_shared",
    "openssl:libssl_shared",
    "netmanager_base:net_conn_manager_if",
  ]

  subsystem_name = "communication"
  part_name = "remote_communication"
}

# ============================================
# urpc test client - pairs with urpc_test_server for TLS/RPC validation
# ============================================
ohos_executable("urpc_test_client") {
  branch_protector_ret = "pac_ret"
  install_enable = true

  sources = [
    "$URPC_DIR/test/src/urpc_test_client_main.cpp",
    "$URPC_DIR/test/src/flowbuf_codec.cpp",
    "$URPC_DIR/test/src/test_diag.cpp",
  ]

  include_dirs = [
    "$URPC_DIR/test/include",
    "$URPC_DIR/rpc_cpp/include",
    "$URPC_DIR/rpc_cpp/interface",
    "$URPC_DIR/rpc_core/include",
  ]

  cflags = [
    "-Wall",
    "-DSSL_AND_CRYPTO_INCLUDED",
    "-DNSTACKX_WITH_HMOS_LINUX",
    "-DNSTACKX_DEVICE_L2",
    "-DENABLE_USER_LOG",
    "-std=c++11",
    "-frtti",
    "-DBUILD_WITH_UNITRANS",
    "-DOHOS_DEBUG",
    "-D_FORTIFY_SOURCE=2",
    "-O2",
    "-fstack-protector-all"
  ]
  cflags_cc = cflags
  use_rtti = true

  deps = [
    ":urpc_native",
    ":urpc_core",
  ]

  external_deps = [
    "hilog:libhilog",
    "bounds_checking_function:libsec_shared",
    "openssl:libcrypto_shared",
    "openssl:libssl_shared",
    "netmanager_base:net_conn_manager_if",
  ]

  subsystem_name = "communication"
  part_name = "remote_communication"
}
```

### 编译说明

1. 将当前仓库所有内容，放置在OH项目结构下的 `foundation/communication/remote_communication` 路径下
2. 产品层需要增加新的子系统  
   比如 UIS7885 `vendor/revoview/wukong100/config.json` 中需要在 communication 子系统中，添加 `remote_communication`
3. 编译工具需要添加能力, `developtools/syscap_codec/include/codec_config/syscap_define.h` 中，按照格式添加能力(需要定义枚举) `SystemCapability.Collaboration.RemoteCommunication`

#### 相关仓
- **远场通信服务**（相关仓）

