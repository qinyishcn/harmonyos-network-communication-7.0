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

#include "huio_check_gso_support.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <arpa/inet.h>
#include <netinet/in.h>
#include <netinet/udp.h>
#include <unistd.h>
#include <sys/socket.h>
#include <sys/types.h>

#include "huio_log.h"

#define IOV_CNT 2
#define RECV_BUF 4096

static bool g_gso_support = false;

static int send_udp_segment(struct sockaddr_in *sa)
{
    int err;
    char ctrl[CMSG_SPACE(sizeof(uint16_t))] = {0};
    struct msghdr mh;
    struct cmsghdr *cm = NULL;
    char buf[CFG_MSS];
    uint16_t *valp = NULL;

    struct iovec iov[IOV_CNT] = {
        {
            .iov_base = buf,
            .iov_len = sizeof(buf),
        },
        {
            .iov_base = buf,
            .iov_len = sizeof(buf),
        }
    };
    int fd = socket(AF_INET, SOCK_DGRAM, 0);
    if (fd < 0) {
        return 0;
    }

    mh.msg_name = (struct sockaddr *)sa;
    mh.msg_namelen = (socklen_t)sizeof(struct sockaddr_in);
    mh.msg_iov = iov;
    mh.msg_iovlen = IOV_CNT;
    mh.msg_control = ctrl;
    mh.msg_controllen = sizeof(ctrl);
    mh.msg_flags = 0;

    cm = CMSG_FIRSTHDR(&mh);
    cm->cmsg_level = SOL_UDP;
    cm->cmsg_type = UDP_SEGMENT;
    cm->cmsg_len = CMSG_LEN(sizeof(uint16_t));
    valp = (uint16_t *)(void *)CMSG_DATA(cm);
    *valp = CFG_MSS;

    err = (int)sendmsg(fd, &mh, 0);
    (void)close(fd);
    return (err == (IOV_CNT * CFG_MSS)) ? 1 : 0;
}

static void recv_udp_segment(int fd)
{
    int err;
    char buf[RECV_BUF];

    err = (int)recvfrom(fd, buf, sizeof(buf), 0, NULL, NULL);
    if (err == CFG_MSS) {
        err = (int)recvfrom(fd, buf, sizeof(buf), 0, NULL, NULL);
        if (err == CFG_MSS) {
            g_gso_support = true;
            UNIFORM_IO_LOG_INFO("kernel support UDP GSO");
        } else {
            UNIFORM_IO_LOG_INFO("kernel does not support UDP GSO");
        }
    } else {
        UNIFORM_IO_LOG_INFO("kernel does not support UDP GSO");
    }
}

void check_gso_support(void)
{
    static bool chked = 0;
    int ret;
    int fd = -1;
    struct sockaddr_in sa = {0};
    socklen_t len = sizeof(sa);

    if (chked != 0) {
        return;
    }

    fd = socket(AF_INET, SOCK_DGRAM, 0);
    if (fd < 0) {
        UNIFORM_IO_LOG_ERR("check gso create socket failed");
        return;
    }

    sa.sin_family = AF_INET;
    sa.sin_port = 0;
    sa.sin_addr.s_addr = inet_addr("127.0.0.1");

    ret = bind(fd, (struct sockaddr *)&sa, len);
    if (ret != 0) {
        UNIFORM_IO_LOG_ERR("check gso bind failed");
        goto L_OUT;
    }

    ret = getsockname(fd, (struct sockaddr *)&sa, &len);
    if (ret != 0) {
        UNIFORM_IO_LOG_ERR("check gso getsockname failed");
        goto L_OUT;
    }

    if (send_udp_segment(&sa) != 1) {
        UNIFORM_IO_LOG_ERR("check gso send failed");
        goto L_OUT;
    }

    recv_udp_segment(fd);
    chked = 1;
L_OUT:
    (void)close(fd);
}

bool is_gso_support(void)
{
    return g_gso_support;
}

void turn_gso_down(void)
{
    g_gso_support = false;
}