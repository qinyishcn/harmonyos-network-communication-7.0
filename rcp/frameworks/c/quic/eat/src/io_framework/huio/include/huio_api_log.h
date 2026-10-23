/*
 * Copyright (c) 2026 Huawei Device Co., Ltd.
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 *     http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 */

#ifndef HUIO_API_LOG
#define HUIO_API_LOG

#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

enum uniform_api_log_level {
    UNIFORM_API_LOG_LVL_DEBUG = 0,
    UNIFORM_API_LOG_LVL_INFO,
    UNIFORM_API_LOG_LVL_WARNING,
    UNIFORM_API_LOG_LVL_ERROR,
    UNIFORM_API_LOG_LVL_FATAL
};

/*******************************************************************************
  函 数 名		:  uniform_io_log_get_api_level
  功能描述		:  获取日志等级
  输入参数		:  None
  输出参数		:  unsigned int
  返 回 值		:  返回日志等级
*******************************************************************************/
unsigned int uniform_io_log_get_api_level(void);

/*******************************************************************************
  函 数 名		:  uniform_io_log_set_api_level
  功能描述		:  设置日志等级
  输入参数		:  日志等级
  输出参数		:  None
  返 回 值		:  None
*******************************************************************************/
void uniform_io_log_set_api_level(unsigned int level);

/*******************************************************************************
  函 数 名		:  uniform_io_log_set_output_func
  功能描述		:  设置外部日志函数
  输入参数		:  外部日志函数
  输出参数		:  None
  返 回 值		:  None
*******************************************************************************/
void uniform_io_log_set_output_func(void (*output_func)(unsigned int level, const char *logStr));

/*******************************************************************************
  函 数 名		:  uniform_io_log_output_func_is_null
  功能描述		:  判断是否存在外部日志函数
  输入参数		:  None
  输出参数		:  bool
  返 回 值		:  true 不存在外部日志函数 false 存在外部日志函数
*******************************************************************************/
bool uniform_io_log_output_func_is_null(void);

/*******************************************************************************
  函 数 名		:  uniform_io_log_set_switch
  功能描述		:  启用日志打印
  输入参数		:  ture 启用日志打印 false 不启用日志打印
  输出参数		:  None
  返 回 值		:  None
*******************************************************************************/
void uniform_io_log_set_switch(bool flag);

#ifdef __cplusplus
}
#endif

#endif