# remote_communication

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
    ├── frameworks
    │   └── js
    │       └── napi
    │           └── urpc
    │               └── src
    │                   └── ts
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
          "SystemCapability.Collaboration.RemoteCommunication"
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
            "cares"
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
            "//foundation/communication/remote_communication/urpc:urpc"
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
  cflags = [ "-frtti" ]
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
  cflags = [ "-frtti" ]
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
  extra_args = [ "--module" ]
  extra_dependencies = [":build_ts_js"]
}

abc_output_path = get_label_info(":collaboration_urpc_abc", "target_out_dir")

gen_obj("collaboration_urpc_js") {
  input = "$target_out_dir/collaboration_urpc.js"
  if (use_mac || use_mingw_win || use_ios || use_linux) {
    xml_obj_path = abc_output_path + "/collaboration_urpc_js.c"
  } else {
    xml_obj_path = abc_output_path + "/collaboration_urpc_js.o"
  }
  output = xml_obj_path
  snapshot_dep = [":build_ts_js"]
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

ohos_shared_library("urpc") {
  subsystem_name = "communication"
  part_name = "remote_communication"
    
  sources = [
    "src/collaboration_urpc.cpp",
  ]

  deps = [ 
    ":gen_obj_src_collaboration_urpc_abc",
    ":gen_obj_src_collaboration_urpc_js", 
  ]
    
  external_deps = [
    "napi:ace_napi",
    "hilog:libhilog",
  ]
    
  include_dirs = []
    
  remove_configs = [ "//build/config/compiler:no_rtti" ]
  cflags = [ "-frtti" ]
    
  relative_install_dir = "module/hms/collaboration"
}
```

### 编译说明

1. 将当前仓库所有内容，放置在OH项目结构下的 `foundation/communication/remote_communication` 路径下
2. 产品层需要增加新的子系统  
   比如 UIS7885 `vendor/revoview/wukong100/config.json` 中需要在 communication 子系统中，添加 `remote_communication`
3. 编译工具需要添加能力, `developtools/syscap_codec/include/codec_config/syscap_define.h` 中，按照格式添加能力(需要定义枚举) `SystemCapability.Collaboration.RemoteCommunication`

#### 相关仓
- [**远场通信服务**](https://gitcode.com/harmonyos-sdk-for-openharmony/communication_network_communication)

