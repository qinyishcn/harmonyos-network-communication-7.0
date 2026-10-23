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

/**
 * @addtogroup Rcp
 * @{
 *
 * @brief Provides interfaces related to the remote communication capability.
 *
 * Support QUIC Client capability temporarily.
 *
 * @since 26.0.0
 */

/**
 * @file rcp_quic.h
 * @brief Declare the QUIC API used to access remote communication. Provides basic functions, structures and const
 * definitions
 *
 * @library librcp_quic_c.so
 * @kit RemoteCommunicationKit
 * @syscap SystemCapability.Collaboration.RemoteCommunication
 * @since 26.0.0
 */

#ifndef RCP_QUIC_H
#define RCP_QUIC_H

#include <stdbool.h>
#include "stdint.h"
#include "stddef.h"

#ifdef __cplusplus
extern "C" {
#endif

#define RCP_QUIC_IP_MAX_LEN 40

/**
 * @brief QUIC Connection object.
 * @since 26.0.0
 */
typedef void Rcp_QuicConn;

/**
 * @brief QUIC Session object.
 * @since 26.0.0
 */
typedef void Rcp_QuicSession;

/**
 * @brief Linked-list string structure.
 * @since 26.0.0
 */
typedef struct Rcp_QuicSlist {
    /**
     * data
     * @since 26.0.0
     */
    char *data;
    /**
     * next
     * @since 26.0.0
     */
    struct Rcp_QuicSlist *next;
} Rcp_QuicSlist;

/**
 * @brief Enumeration type. If a hostname resolves addresses using more than one IP protocol version, this option might
 * be handy to force to use a specific IP version. See {@link RCP_QUIC_CONN_IP_RESOLVE}.
 * @since 26.0.0
 */
typedef enum RCP_QuicIpResolve {
    /**
     * default, uses addresses to all IP
     * @since 26.0.0
     */
    RCP_QUIC_IP_RESOLVE_WHATEVER = 0,
    /**
     * Uses only IPv4 addresses
     * @since 26.0.0
     */
    RCP_QUIC_IP_RESOLVE_V4,
    /**
     * Uses only IPv6 addresses
     * @since 26.0.0
     */
    RCP_QUIC_IP_RESOLVE_V6,
} RCP_QuicIpResolve;

/**
 * @brief IP address.
 * @since 26.0.0
 */
typedef struct Rcp_QuicIpAddress {
    /**
     * IP address.
     * @since 26.0.0
     */
    char ip[RCP_QUIC_IP_MAX_LEN];
} Rcp_QuicIpAddress;

/**
 * @brief A function that can directly return IP addresses based on hostname and port. Used for dynamic DNS resolution.
 * @param conn QUIC Connection object.
 * @param userObject User defined object.
 * @param host Host name.
 * @param port Port.
 * @return Rcp_QuicIpAddress* Pointer to. See {@link Rcp_QuicIpAddress}. IP addresses based on hostname and port.
 * @since 26.0.0
 */
typedef Rcp_QuicIpAddress (*Rcp_QuicDynamicDnsRuleFunction)(Rcp_QuicConn *conn, void *userObject, const char *host,
                                                            uint16_t port);
/**
 * @brief Specifies connection option types of QUIC.
 * @since 26.0.0
 */
typedef enum {
    /**
     * Specifies the IP address used in the static QUIC connection DNS rule. See {@link Rcp_QuicIpAddress}.
     * @since 26.0.0
     */
    RCP_QUIC_CONN_IP_ADDRESS = 0,
    /**
     * Specifies to what kind of IP addresses to use when establishing a connection. See {@link RCP_QuicIpResolve}.
     * @since 26.0.0
     */
    RCP_QUIC_CONN_IP_RESOLVE,
    /**
     * Specifies callback function used in QUIC connection when DNS. See {@link Rcp_QuicDynamicDnsRuleFunction}.
     * @since 26.0.0
     */
    RCP_QUIC_CONN_DNS_FUNCTION,
    /**
     * Specifies callback function when QUIC connection is successfully established.
     * See {@link Rcp_QuicConnectionOnConnected}.
     * @since 26.0.0
     */
    RCP_QUIC_CONN_ON_CONNECTED_FUNCTION,
    /**
     * Specifies callback function when QUIC connection error occurs. See {@link Rcp_QuicConnectionOnError}.
     * @since 26.0.0
     */
    RCP_QUIC_CONN_ON_ERROR_FUNCTION,
    /**
     * Specifies callback function when QUIC connection is closed. See {@link Rcp_QuicConnectionOnClosed}.
     * @since 26.0.0
     */
    RCP_QUIC_CONN_ON_CLOSED_FUNCTION,
    /**
     * Specifies callback function when QUIC connection receive a incoming stream. See {@link
     * Rcp_QuicConnectionOnStreamInbound}.
     * @since 26.0.0
     */
    RCP_QUIC_CONN_STREAM_INBOUND_FUNCTION,
    /**
     * Specifies the QUIC connection Connect timeout time in milliseconds (unsigned int).
     * @since 26.0.0
     */
    RCP_QUIC_CONN_CONNECT_TIMEOUT_MS,
    /**
     * Specifies the QUIC connection Idle timeout time in milliseconds (unsigned int).
     * @since 26.0.0
     */
    RCP_QUIC_CONN_IDLE_TIMEOUT_MS,
    /**
     * Specifies callback function used in QUIC connection when cert AUTHORITY. See {@link
     * Rcp_QuicConnectionOnCertAuthority}.
     * @since 26.0.0
     */
    RCP_QUIC_TLS_CERT_AUTHORITY_FUNCTION = 1000,
    /**
     * Specifies Certificate Authority certificates bundle used to verify the peer in QUIC connection. It should
     * be in PEM format (const char *).
     * @since 26.0.0
     */
    RCP_QUIC_TLS_CERT_AUTHORITY_CONTENT,
    /**
     * Specifies callback function used in QUIC connection when session ticket updated, client only. See
     * {@link Rcp_QuicConnectionOnSessionTicketUpdate}.
     * @since 26.0.0
     */
    RCP_QUIC_TLS_SESSION_TICKET_UPDATE_FUNCTION,
    /**
     * Specifies session ticket in QUIC connection, client only (const char *).
     * @since 26.0.0
     */
    RCP_QUIC_TLS_SESSION_TICKET_CONTENT,
    /**
     * Specifies the initial_max_streams_bidi transport parameter on a QUIC connection (const int).
     * @since 26.0.0
     */
    RCP_QUIC_TP_INITIAL_MAX_BIDIRECTIONAL_STREAMS = 2000,
    /**
     * Specifies the initial_max_data transport parameter on a QUIC connection (unsigned int).
     * @since 26.0.0
     */
    RCP_QUIC_TP_INITIAL_MAX_DATA,
    /**
     * Specifies the initial_max_stream_data_bidi_local transport parameter on a QUIC connection (unsigned int).
     * @since 26.0.0
     */
    RCP_QUIC_TP_INITIAL_MAX_STREAMDATA_BIDIRECTIONAL_LOCAL,
    /**
     * Specifies the initial_max_stream_data_bidi_remote transport parameter on a QUIC connection (unsigned int).
     * @since 26.0.0
     */
    RCP_QUIC_TP_INITIAL_MAX_STREAMDATA_BIDIRECTIONAL_REMOTE,
    /**
     * Specifies the initial_max_stream_data_uni transport parameter on a QUIC connection (unsigned int).
     * @since 26.0.0
     */
    RCP_QUIC_TP_INITIAL_MAX_STREAMDATA_UNIDIRECTIONAL,
    /**
     * Specifies the initial_max_stream_data_uni transport parameter on a QUIC connection (unsigned int).
     * @since 26.0.0
     */
    RCP_QUIC_TP_INITIAL_MAX_UNIDIRECTIONAL_STREAMS,
} Rcp_QuicConnOpt;

/**
 * @brief Specifies stream option types of QUIC.
 * @since 26.0.0
 */
typedef enum {
    /**
     * Specifies callback function when QUIC stream events occur. See {@link Rcp_QuicStreamOnEvent}.
     * @since 26.0.0
     */
    RCP_QUIC_STREAM_EVENT_FUNCTION = 0,
    /**
     * Specifies callback function when QUIC stream data is received. See {@link Rcp_QuicStreamOnReceiveData}.
     * @since 26.0.0
     */
    RCP_QUIC_STREAM_DATA_FUNCTION,
    /**
     * Specifies the inbound QUIC stream user object (void *).
     * @since 26.0.0
     */
    RCP_QUIC_INBOUND_STREAM_USER_OBJECT,
    /**
     * Specifies the QUIC stream send buffer size in KB (unsigned int).
     * @since 26.0.0
     */
    RCP_QUIC_STREAM_SND_BUFFER_SIZE_KB,
} Rcp_QuicStreamOpt;

/**
 * @brief Specifies Connection info types of QUIC.
 * @since 26.0.0
 */
typedef enum {
    /**
     * Get the QUIC connection local ip address. See {@link Rcp_QuicIpAddress}.
     * @since 26.0.0
     */
    RCP_INFO_CONN_GET_LOCALADDR = 0,
    /**
     * Get the QUIC connection peer ip address. See {@link Rcp_QuicIpAddress}.
     * @since 26.0.0
     */
    RCP_INFO_CONN_GET_PEERADDR,
    /**
     * Get the QUIC connection Dns time in milliseconds (unsigned int).
     * @since 26.0.0
     */
    RCP_INFO_CONN_DNS_TIME_MS,
    /**
     * Get the QUIC connection connect time in milliseconds (unsigned int).
     * @since 26.0.0
     */
    RCP_INFO_CONN_CONNECT_TIME_MS,
    /**
     * Get the QUIC connection source cid. See {@link Rcp_QuicSlist}.
     * @since 26.0.0
     */
    RCP_INFO_CONN_SCID,
    /**
     * Get the QUIC connection dest cid. See {@link Rcp_QuicSlist}.
     * @since 26.0.0
     */
    RCP_INFO_CONN_DCID,
} Rcp_QuicConnInfo;

/**
 * @brief Specifies stream info types of QUIC.
 * @since 26.0.0
 */
typedef enum {
    /**
     * Get the QUIC stream send buffer size in KB (unsigned int).
     * @since 26.0.0
     */
    RCP_INFO_STREAM_SND_BUFFER_SIZE_KB = 0,
} Rcp_QuicStreamInfo;

/**
 * @brief Rcp QUIC error code.
 * @since 26.0.0
 */
typedef enum {
    /**
     * success
     * @since 26.0.0
     */
    RCP_QUIC_ERROR_CODE_SUCCESS = 0,
    /**
     * permission denied
     * @since 26.0.0
     */
    RCP_QUIC_PERMISSION_DENIED = 201,
    /**
     * quic operation failed
     * @since 26.0.0
     */
    RCP_QUIC_ERROR_CODE_FAILED = 1007920001,
    /**
     * invalid parameter
     * @since 26.0.0
     */
    RCP_QUIC_ERROR_CODE_INVALID_PARAM = 1007920002,
    /**
     * invalid connection state
     * @since 26.0.0
     */
    RCP_QUIC_ERROR_CODE_INVALID_STATE = 1007920003,
    /**
     * out of memory
     * @since 26.0.0
     */
    RCP_QUIC_ERROR_CODE_OUT_OF_MEM = 1007920004,
    /**
     * quic connection close by peer
     * @since 26.0.0
     */
    RCP_QUIC_ERROR_CODE_CLOSE_FROM_PEER = 1007920005,
    /**
     * quic connection handshake timeout
     * @since 26.0.0
     */
    RCP_QUIC_ERROR_CODE_HANDSHAKE_TIMEOUT = 1007920006,
    /**
     * quic connection idle timeout
     * @since 26.0.0
     */
    RCP_QUIC_ERROR_CODE_NETWORK_IDLE_TIMEOUT = 1007920007,
    /**
     * quic connection receive invalid frame
     * @since 26.0.0
     */
    RCP_QUIC_ERROR_INVALID_FRAME = 1007920008,
    /**
     * quic connection send pending
     * @since 26.0.0
     */
    RCP_QUIC_ERROR_CODE_SEND_PENDING = 1007920009,
    /**
     * quic connection close pending
     * @since 26.0.0
     */
    RCP_QUIC_ERROR_CODE_FINALIZE_PENDING = 1007920010,
    /**
     * network unreach
     * @since 26.0.0
     */
    RCP_QUIC_ERROR_CODE_NETWORK_UNREACHABLE = 1007920011,
    /**
     * encrypt error
     * @since 26.0.0
     */
    RCP_QUIC_ERROR_CODE_ENCRYPT_ERROR = 1007920012,
    /**
     * inner buffer too small
     * @since 26.0.0
     */
    RCP_QUIC_ERROR_CODE_BUFFER_TOO_SMALL = 1007920013,
    /**
     * resource temporarily unavailable
     * @since 26.0.0
     */
    RCP_QUIC_ERROR_CODE_EAGAIN = 1007920015,
    /**
     * quic stream is closed
     * @since 26.0.0
     */
    RCP_QUIC_ERROR_CODE_STREAM_CLOSED = 1007920018,
    /**
     * quic stream is reset by peer
     * @since 26.0.0
     */
    RCP_QUIC_ERROR_CODE_STREAM_RESET_RECEIVED = 1007920019,
    /**
     * quic stream is received stop sending
     * @since 26.0.0
     */
    RCP_QUIC_ERROR_CODE_STREAM_STOP_SENDING_RECEIVED = 1007920020,
} Rcp_QuicErrorCode;

/**
 * @brief QUIC stream direction.
 * @since 26.0.0
 */
typedef enum {
    /**
     * QUIC bidirection stream
     * @since 26.0.0
     */
    RCP_QUIC_STREAM_BIDI = 0,
    /**
     * QUIC unidirection stream
     * @since 26.0.0
     */
    RCP_QUIC_STREAM_UNI,
} Rcp_QuicStreamDirection;

/**
 * @brief QUIC stream shutdown flag.
 * @since 26.0.0
 */
typedef enum {
    /**
     * QUIC stream read shutdown、
     * @since 26.0.0
     */
    RCP_QUIC_STREAM_SHUTDOWN_READ = 1 << 0,
    /**
     * QUIC stream write shutdown
     * @since 26.0.0
     */
    RCP_QUIC_STREAM_SHUTDOWN_WRITE = 1 << 1,
} Rcp_QuicStreamShutdown;

/**
 * @brief A vector of data to send or receive.
 * @since 26.0.0
 */
typedef struct Rcp_QuicIoVec {
    /**
     * Data
     * @since 26.0.0
     */
    uint8_t *data;
    /**
     * Length of data
     * @since 26.0.0
     */
    uint64_t length;
} Rcp_QuicIoVec;

/**
 * @brief QUIC stream data.
 * @since 26.0.0
 */
typedef struct Rcp_QuicStreamData {
    /**
     * Vectors of data
     * @since 26.0.0
     */
    Rcp_QuicIoVec *iov;
    /**
     * Size of vectors
     * @since 26.0.0
     */
    uint32_t iovLen;
    /**
     * whether this is the last data on this stream
     * @since 26.0.0
     */
    bool fin;
} Rcp_QuicStreamData;

/**
 * @brief Callback function triggered when QUIC connection requires user certificate validation.
 *          See {@link RCP_QUIC_TLS_CERT_AUTHORITY_FUNCTION}.
 * @param conn QUIC connection object.
 * @param userObject User defined object.
 * @param certs X509 certificates in DER format.
 * @param certLens lengths of X509 certificates in DER format.
 * @param certsCount numbers of certs.
 * @return result of authority.
 * @since 26.0.0
 */
typedef Rcp_QuicErrorCode (*Rcp_QuicConnectionOnCertAuthority)(Rcp_QuicConn *conn, void *userObject,
                                                               const unsigned char *const *certs,
                                                               const size_t *certLens, size_t certsCount);

/**
 * @brief Callback function triggered when QUIC connection session ticket update, client only.
 *          See {@link RCP_QUIC_TLS_SESSION_TICKET_UPDATE_FUNCTION}.
 * @param conn QUIC connection object.
 * @param userObject User defined object.
 * @param sessionTicket Content of session ticket.
 * @param length Length of session ticket.
 * @since 26.0.0
 */
typedef void (*Rcp_QuicConnectionOnSessionTicketUpdate)(Rcp_QuicConn *conn, void *userObject, const char *sessionTicket,
                                                        size_t length);

/**
 * @brief Callback function triggered when QUIC connection is successfully established.
 *          See {@link RCP_QUIC_CONN_ON_CONNECTED_FUNCTION}.
 * @param conn QUIC connection object.
 * @param userObject User defined object.
 * @since 26.0.0
 */
typedef void (*Rcp_QuicConnectionOnConnected)(Rcp_QuicConn *conn, void *userObject);

/**
 * @brief Callback function triggered when QUIC connection error occurs. See {@link RCP_QUIC_CONN_ON_ERROR_FUNCTION}.
 * @param conn QUIC connection object.
 * @param userObject User defined object.
 * @param errCode Error code.
 * @param errDetail Detail of error.
 * @since 26.0.0
 */
typedef void (*Rcp_QuicConnectionOnError)(Rcp_QuicConn *conn, void *userObject, Rcp_QuicErrorCode errCode,
                                          const char *errDetail);

/**
 * @brief Callback function triggered when QUIC connection closed by app. See {@link RCP_QUIC_CONN_ON_CLOSED_FUNCTION}.
 * @param conn QUIC connection object.
 * @param userObject User defined object.
 * @since 26.0.0
 */
typedef void (*Rcp_QuicConnectionOnClosed)(Rcp_QuicConn *conn, void *userObject);

/**
 * @brief Callback function triggered when QUIC stream inbound. See {@link RCP_QUIC_CONN_STREAM_INBOUND_FUNCTION}.
 * @param conn QUIC connection object.
 * @param userObject User defined object.
 * @param streamId Inbound Stream Id.
 * @since 26.0.0
 */
typedef void (*Rcp_QuicConnectionOnStreamInbound)(Rcp_QuicConn *conn, void *userObject, uint64_t streamId);

/**
 * @brief Callback function triggered when QUIC stream event occurs. See {@link RCP_QUIC_STREAM_EVENT_FUNCTION}.
 * @param conn QUIC connection object.
 * @param userObject User defined object.
 * @param streamId Stream Id.
 * @param errCode Stream error code.
 * @param errDetail Detail of stream error.
 * @since 26.0.0
 */
typedef void (*Rcp_QuicStreamOnEvent)(Rcp_QuicConn *conn, void *userObject, uint64_t streamId,
                                      Rcp_QuicErrorCode errCode, const char *errDetail);

/**
 * @brief Callback function invoked when QUIC stream data arrives. See {@link RCP_QUIC_STREAM_DATA_FUNCTION}.
 * @param conn QUIC connection object.
 * @param userObject User defined object.
 * @param streamId Stream Id.
 * @param streamData Stream data.
 * @return Number of bytes received by the application.
 * @since 26.0.0
 */
typedef uint64_t (*Rcp_QuicStreamOnReceiveData)(Rcp_QuicConn *conn, void *userObject, uint64_t streamId,
                                                const Rcp_QuicStreamData *streamData);

/**
 * @brief Set QUIC connection option. See {@link Rcp_QuicConnOpt}.
 * @param conn QUIC connection object.
 * @param opt The type of QUIC connection option. See {@link Rcp_QuicConnOpt}.
 * @param optVal The value of QUIC connection option.
 * @param optLen The length of QUIC connection option.
 * @return Returns the status code of the exception.
 *         {@link RCP_QUIC_ERROR_CODE_SUCCESS} 0 - success.
 *         {@link RCP_QUIC_ERROR_CODE_FAILED} 1007920001 - quic operation failed.
 *         {@link RCP_QUIC_ERROR_CODE_INVALID_PARAM} 1007920002 - invalid parameter.
 * @since 26.0.0
 */
Rcp_QuicErrorCode HMS_Rcp_QuicConnSetOpt(Rcp_QuicConn *conn, Rcp_QuicConnOpt opt, const void *optVal, uint32_t optLen);

/**
 * @brief Get QUIC connection info. See {@link Rcp_QuicConnInfo}.
 * @param conn QUIC connection object.
 * @param info The type of QUIC connection info. See {@link Rcp_QuicConnInfo}.
 * @param infoVal The value of QUIC connection info.
 * @param infoLen The length of QUIC connection info.
 * @return Returns the status code of the exception.
 *         {@link RCP_QUIC_ERROR_CODE_SUCCESS} 0 - success.
 *         {@link RCP_QUIC_ERROR_CODE_FAILED} 1007920001 - quic operation failed.
 *         {@link RCP_QUIC_ERROR_CODE_INVALID_PARAM} 1007920002 - invalid parameter.
 *         {@link RCP_QUIC_ERROR_CODE_INVALID_STATE} 1007920003 - invalid connection state.
 * @since 26.0.0
 */
Rcp_QuicErrorCode HMS_Rcp_QuicConnGetInfo(Rcp_QuicConn *conn, Rcp_QuicConnInfo info, void *infoVal, uint32_t *infoLen);

/**
 * @brief Set QUIC stream option. See {@link Rcp_QuicStreamOpt}.
 * @param conn QUIC connection object.
 * @param streamId QUIC stream id.
 * @param opt The type of QUIC stream option. See {@link Rcp_QuicStreamOpt}.
 * @param optVal The value of QUIC stream option.
 * @param optLen The length of QUIC stream option.
 * @return Returns the status code of the exception.
 *         {@link RCP_QUIC_ERROR_CODE_SUCCESS} 0 - success.
 *         {@link RCP_QUIC_ERROR_CODE_INVALID_PARAM} 1007920002 - invalid parameter.
 *         {@link RCP_QUIC_ERROR_CODE_INVALID_STATE} 1007920003 - invalid connection state.
 * @since 26.0.0
 */
Rcp_QuicErrorCode HMS_Rcp_QuicStreamSetOpt(Rcp_QuicConn *conn, uint64_t streamId, Rcp_QuicStreamOpt opt,
                                           const void *optVal, uint32_t optLen);

/**
 * @brief Get QUIC stream info. See {@link Rcp_QuicStreamInfo}.
 * @param conn QUIC connection object.
 * @param streamId QUIC stream id.
 * @param info The type of QUIC stream info. See {@link Rcp_QuicStreamInfo}.
 * @param infoVal The value of QUIC stream info.
 * @param infoLen The length of QUIC stream info.
 * @return Returns the status code of the exception.
 *         {@link RCP_QUIC_ERROR_CODE_SUCCESS} 0 - success.
 *         {@link RCP_QUIC_ERROR_CODE_INVALID_PARAM} 1007920002 - invalid parameter.
 *         {@link RCP_QUIC_ERROR_CODE_INVALID_STATE} 1007920003 - invalid connection state.
 * @since 26.0.0
 */
Rcp_QuicErrorCode HMS_Rcp_QuicStreamGetInfo(Rcp_QuicConn *conn, uint64_t streamId, Rcp_QuicStreamInfo info,
                                            void *infoVal, uint32_t *infoLen);

/**
 * @brief Get QUIC Session Object. See {@link Rcp_QuicSession}.
 * @return Rcp_QuicSession.
 * @since 26.0.0
 */
Rcp_QuicSession *HMS_Rcp_QuicCreateSession();

/**
 * @brief Destroy a QUIC Session.
 * @param session QUIC Session information.
 * @since 26.0.0
 */
void HMS_Rcp_QuicDestroySession(Rcp_QuicSession *session);

/**
 * @brief Create a QUIC connection.
 * @param alpn String for Application-Layer Protocol Negotiation.
 * @param userObject User defined object.
 * @return QUIC connection object.
 * @since 26.0.0
 */
Rcp_QuicConn *HMS_Rcp_QuicConnCreate(char *alpn, void *userObject);

/**
 * @brief QUIC connection start making a handshake
 * @permission ohos.permission.INTERNET
 * @param session QUIC Session information.
 * @param conn QUIC connection object.
 * @param serverName String for server name.
 * @param port Port of server.
 * @return Returns the status code of the exception.
 *         {@link RCP_QUIC_ERROR_CODE_SUCCESS} 0 - success.
 *         {@link RCP_QUIC_PERMISSION_DENIED} 201 - permission denied.
 *         {@link RCP_QUIC_ERROR_CODE_FAILED} 1007920001 - quic operation failed.
 *         {@link RCP_QUIC_ERROR_CODE_INVALID_PARAM} 1007920002 - invalid parameter.
 *         {@link RCP_QUIC_ERROR_CODE_INVALID_STATE} 1007920003 - invalid connection state.
 *         {@link RCP_QUIC_ERROR_CODE_OUT_OF_MEM} 1007920004 - out of memory.
 *         {@link RCP_QUIC_ERROR_CODE_CLOSE_FROM_PEER} 1007920005 - quic connection close by peer.
 *         {@link RCP_QUIC_ERROR_CODE_HANDSHAKE_TIMEOUT} 1007920006 - quic connection handshake timeout.
 *         {@link RCP_QUIC_ERROR_CODE_NETWORK_IDLE_TIMEOUT} 1007920007 - quic connection idle timeout.
 *         {@link RCP_QUIC_ERROR_INVALID_FRAME} 1007920008 - quic connection receive invalid frame.
 *         {@link RCP_QUIC_ERROR_CODE_SEND_PENDING} 1007920009 - quic connection send pending.
 *         {@link RCP_QUIC_ERROR_CODE_FINALIZE_PENDING} 1007920010 - quic connection close pending.
 *         {@link RCP_QUIC_ERROR_CODE_NETWORK_UNREACHABLE} 1007920011 - network unreach.
 *         {@link RCP_QUIC_ERROR_CODE_ENCRYPT_ERROR} 1007920012 - encrypt error.
 *         {@link RCP_QUIC_ERROR_CODE_BUFFER_TOO_SMALL} 1007920013 - inner buffer too small.
 *         {@link RCP_QUIC_ERROR_CODE_EAGAIN} 1007920015 - resource temporarily unavailable.
 *         {@link RCP_QUIC_ERROR_CODE_STREAM_CLOSED} 1007920018 - quic stream is closed.
 *         {@link RCP_QUIC_ERROR_CODE_STREAM_RESET_RECEIVED} 1007920019 - quic stream is reset by peer.
 *         {@link RCP_QUIC_ERROR_CODE_STREAM_STOP_SENDING_RECEIVED} 1007920020 - quic stream is received stop sending.
 * @since 26.0.0
 */
Rcp_QuicErrorCode HMS_Rcp_QuicConnConnect(Rcp_QuicSession *session, Rcp_QuicConn *conn, const char *serverName,
                                          uint16_t port);

/**
 * @brief Destroy a QUIC connection. It’s better to call after Rcp_QuicConnectionOnClosed, once
 *           has been called. Do not perform this operation on the same Rcp_QuicConn instance repeatedly.
 * @param conn QUIC connection object.
 * @return Returns the status code of the exception.
 *         {@link RCP_QUIC_ERROR_CODE_SUCCESS} 0 - success.
 *         {@link RCP_QUIC_ERROR_CODE_INVALID_PARAM} 1007920002 - invalid parameter.
 *         {@link RCP_QUIC_ERROR_CODE_INVALID_STATE} 1007920003 - invalid connection state.
 * @since 26.0.0
 */
Rcp_QuicErrorCode HMS_Rcp_QuicConnDestroy(Rcp_QuicConn *conn);

/**
 * @brief Open a QUIC stream.
 * @permission ohos.permission.INTERNET
 * @param conn QUIC connection object.
 * @param direction QUIC stream direction.
 * @param streamId The created QUIC stream ID.
 * @param userObject User defined object for stream callback.
 * @return Returns the status code of the exception.
 *         {@link RCP_QUIC_ERROR_CODE_SUCCESS} 0 - success.
 *         {@link RCP_QUIC_PERMISSION_DENIED} 201 - permission denied.
 *         {@link RCP_QUIC_ERROR_CODE_FAILED} 1007920001 - quic operation failed.
 *         {@link RCP_QUIC_ERROR_CODE_INVALID_PARAM} 1007920002 - invalid parameter.
 *         {@link RCP_QUIC_ERROR_CODE_INVALID_STATE} 1007920003 - invalid connection state.
 *         {@link RCP_QUIC_ERROR_CODE_OUT_OF_MEM} 1007920004 - out of memory.
 *         {@link RCP_QUIC_ERROR_CODE_CLOSE_FROM_PEER} 1007920005 - quic connection close by peer.
 *         {@link RCP_QUIC_ERROR_CODE_HANDSHAKE_TIMEOUT} 1007920006 - quic connection handshake timeout.
 *         {@link RCP_QUIC_ERROR_CODE_NETWORK_IDLE_TIMEOUT} 1007920007 - quic connection idle timeout.
 *         {@link RCP_QUIC_ERROR_INVALID_FRAME} 1007920008 - quic connection receive invalid frame.
 *         {@link RCP_QUIC_ERROR_CODE_SEND_PENDING} 1007920009 - quic connection send pending.
 *         {@link RCP_QUIC_ERROR_CODE_FINALIZE_PENDING} 1007920010 - quic connection close pending.
 *         {@link RCP_QUIC_ERROR_CODE_NETWORK_UNREACHABLE} 1007920011 - network unreach.
 *         {@link RCP_QUIC_ERROR_CODE_ENCRYPT_ERROR} 1007920012 - encrypt error.
 *         {@link RCP_QUIC_ERROR_CODE_BUFFER_TOO_SMALL} 1007920013 - inner buffer too small.
 *         {@link RCP_QUIC_ERROR_CODE_EAGAIN} 1007920015 - resource temporarily unavailable.
 *         {@link RCP_QUIC_ERROR_CODE_STREAM_CLOSED} 1007920018 - quic stream is closed.
 *         {@link RCP_QUIC_ERROR_CODE_STREAM_RESET_RECEIVED} 1007920019 - quic stream is reset by peer.
 *         {@link RCP_QUIC_ERROR_CODE_STREAM_STOP_SENDING_RECEIVED} 1007920020 - quic stream is received stop sending.
 * @since 26.0.0
 */
Rcp_QuicErrorCode HMS_Rcp_QuicConnStreamOpen(Rcp_QuicConn *conn, Rcp_QuicStreamDirection direction, uint64_t *streamId,
                                             void *userObject);

/**
 * @brief QUIC stream send data.
 * @permission ohos.permission.INTERNET
 * @param conn QUIC connection object.
 * @param streamId The created QUIC stream ID.
 * @param ioVec Data vectors to send.
 * @param ioVecCount Numbers of data vectors.
 * @param fin Indicate the last data segment in the stream.
 * @return Returns the status code of the exception.
 *         {@link RCP_QUIC_ERROR_CODE_SUCCESS} 0 - success.
 *         {@link RCP_QUIC_PERMISSION_DENIED} 201 - permission denied.
 *         {@link RCP_QUIC_ERROR_CODE_FAILED} 1007920001 - quic operation failed.
 *         {@link RCP_QUIC_ERROR_CODE_INVALID_PARAM} 1007920002 - invalid parameter.
 *         {@link RCP_QUIC_ERROR_CODE_INVALID_STATE} 1007920003 - invalid connection state.
 *         {@link RCP_QUIC_ERROR_CODE_OUT_OF_MEM} 1007920004 - out of memory.
 *         {@link RCP_QUIC_ERROR_CODE_CLOSE_FROM_PEER} 1007920005 - quic connection close by peer.
 *         {@link RCP_QUIC_ERROR_CODE_HANDSHAKE_TIMEOUT} 1007920006 - quic connection handshake timeout.
 *         {@link RCP_QUIC_ERROR_CODE_NETWORK_IDLE_TIMEOUT} 1007920007 - quic connection idle timeout.
 *         {@link RCP_QUIC_ERROR_INVALID_FRAME} 1007920008 - quic connection receive invalid frame.
 *         {@link RCP_QUIC_ERROR_CODE_SEND_PENDING} 1007920009 - quic connection send pending.
 *         {@link RCP_QUIC_ERROR_CODE_FINALIZE_PENDING} 1007920010 - quic connection close pending.
 *         {@link RCP_QUIC_ERROR_CODE_NETWORK_UNREACHABLE} 1007920011 - network unreach.
 *         {@link RCP_QUIC_ERROR_CODE_ENCRYPT_ERROR} 1007920012 - encrypt error.
 *         {@link RCP_QUIC_ERROR_CODE_BUFFER_TOO_SMALL} 1007920013 - inner buffer too small.
 *         {@link RCP_QUIC_ERROR_CODE_EAGAIN} 1007920015 - resource temporarily unavailable.
 *         {@link RCP_QUIC_ERROR_CODE_STREAM_CLOSED} 1007920018 - quic stream is closed.
 *         {@link RCP_QUIC_ERROR_CODE_STREAM_RESET_RECEIVED} 1007920019 - quic stream is reset by peer.
 *         {@link RCP_QUIC_ERROR_CODE_STREAM_STOP_SENDING_RECEIVED} 1007920020 - quic stream is received stop sending.
 * @since 26.0.0
 */
Rcp_QuicErrorCode HMS_Rcp_QuicConnStreamSend(Rcp_QuicConn *conn, uint64_t streamId, const Rcp_QuicIoVec *ioVec,
                                             uint32_t ioVecCount, bool fin);

/**
 * @brief Trigger the QUIC stream callback. See {@link RCP_QUIC_STREAM_DATA_FUNCTION} to read data.
 * @param conn QUIC connection object.
 * @param streamId The created QUIC stream ID.
 * @return Returns the status code of the exception.
 *         {@link RCP_QUIC_ERROR_CODE_SUCCESS} 0 - success.
 *         {@link RCP_QUIC_PERMISSION_DENIED} 201 - permission denied.
 *         {@link RCP_QUIC_ERROR_CODE_FAILED} 1007920001 - quic operation failed.
 *         {@link RCP_QUIC_ERROR_CODE_INVALID_PARAM} 1007920002 - invalid parameter.
 *         {@link RCP_QUIC_ERROR_CODE_INVALID_STATE} 1007920003 - invalid connection state.
 *         {@link RCP_QUIC_ERROR_CODE_OUT_OF_MEM} 1007920004 - out of memory.
 *         {@link RCP_QUIC_ERROR_CODE_CLOSE_FROM_PEER} 1007920005 - quic connection close by peer.
 *         {@link RCP_QUIC_ERROR_CODE_HANDSHAKE_TIMEOUT} 1007920006 - quic connection handshake timeout.
 *         {@link RCP_QUIC_ERROR_CODE_NETWORK_IDLE_TIMEOUT} 1007920007 - quic connection idle timeout.
 *         {@link RCP_QUIC_ERROR_INVALID_FRAME} 1007920008 - quic connection receive invalid frame.
 *         {@link RCP_QUIC_ERROR_CODE_SEND_PENDING} 1007920009 - quic connection send pending.
 *         {@link RCP_QUIC_ERROR_CODE_FINALIZE_PENDING} 1007920010 - quic connection close pending.
 *         {@link RCP_QUIC_ERROR_CODE_NETWORK_UNREACHABLE} 1007920011 - network unreach.
 *         {@link RCP_QUIC_ERROR_CODE_ENCRYPT_ERROR} 1007920012 - encrypt error.
 *         {@link RCP_QUIC_ERROR_CODE_BUFFER_TOO_SMALL} 1007920013 - inner buffer too small.
 *         {@link RCP_QUIC_ERROR_CODE_EAGAIN} 1007920015 - resource temporarily unavailable.
 *         {@link RCP_QUIC_ERROR_CODE_STREAM_CLOSED} 1007920018 - quic stream is closed.
 *         {@link RCP_QUIC_ERROR_CODE_STREAM_RESET_RECEIVED} 1007920019 - quic stream is reset by peer.
 *         {@link RCP_QUIC_ERROR_CODE_STREAM_STOP_SENDING_RECEIVED} 1007920020 - quic stream is received stop sending.
 * @since 26.0.0
 */
Rcp_QuicErrorCode HMS_Rcp_QuicConnStreamWantRead(Rcp_QuicConn *conn, uint64_t streamId);

/**
 * @brief Reset a QUIC stream.
 * @permission ohos.permission.INTERNET
 * @param conn QUIC connection object.
 * @param streamId The created QUIC stream ID.
 * @param appErr Application error code
 * @return Returns the status code of the exception.
 *         {@link RCP_QUIC_ERROR_CODE_SUCCESS} 0 - success.
 *         {@link RCP_QUIC_PERMISSION_DENIED} 201 - permission denied.
 *         {@link RCP_QUIC_ERROR_CODE_FAILED} 1007920001 - quic operation failed.
 *         {@link RCP_QUIC_ERROR_CODE_INVALID_PARAM} 1007920002 - invalid parameter.
 *         {@link RCP_QUIC_ERROR_CODE_INVALID_STATE} 1007920003 - invalid connection state.
 *         {@link RCP_QUIC_ERROR_CODE_OUT_OF_MEM} 1007920004 - out of memory.
 *         {@link RCP_QUIC_ERROR_CODE_CLOSE_FROM_PEER} 1007920005 - quic connection close by peer.
 *         {@link RCP_QUIC_ERROR_CODE_HANDSHAKE_TIMEOUT} 1007920006 - quic connection handshake timeout.
 *         {@link RCP_QUIC_ERROR_CODE_NETWORK_IDLE_TIMEOUT} 1007920007 - quic connection idle timeout.
 *         {@link RCP_QUIC_ERROR_INVALID_FRAME} 1007920008 - quic connection receive invalid frame.
 *         {@link RCP_QUIC_ERROR_CODE_SEND_PENDING} 1007920009 - quic connection send pending.
 *         {@link RCP_QUIC_ERROR_CODE_FINALIZE_PENDING} 1007920010 - quic connection close pending.
 *         {@link RCP_QUIC_ERROR_CODE_NETWORK_UNREACHABLE} 1007920011 - network unreach.
 *         {@link RCP_QUIC_ERROR_CODE_ENCRYPT_ERROR} 1007920012 - encrypt error.
 *         {@link RCP_QUIC_ERROR_CODE_BUFFER_TOO_SMALL} 1007920013 - inner buffer too small.
 *         {@link RCP_QUIC_ERROR_CODE_EAGAIN} 1007920015 - resource temporarily unavailable.
 *         {@link RCP_QUIC_ERROR_CODE_STREAM_CLOSED} 1007920018 - quic stream is closed.
 *         {@link RCP_QUIC_ERROR_CODE_STREAM_RESET_RECEIVED} 1007920019 - quic stream is reset by peer.
 *         {@link RCP_QUIC_ERROR_CODE_STREAM_STOP_SENDING_RECEIVED} 1007920020 - quic stream is received stop sending.
 * @since 26.0.0
 */
Rcp_QuicErrorCode HMS_Rcp_QuicConnStreamReset(Rcp_QuicConn *conn, uint64_t streamId, uint64_t appErr);

/**
 * @brief Shutdown a QUIC stream.
 * @permission ohos.permission.INTERNET
 * @param conn QUIC connection object.
 * @param streamId The created QUIC stream ID.
 * @param flag QUIC stream shutdown flag.
 * @param appErr Application error code.
 * @return Returns the status code of the exception.
 *         {@link RCP_QUIC_ERROR_CODE_SUCCESS} 0 - success.
 *         {@link RCP_QUIC_PERMISSION_DENIED} 201 - permission denied.
 *         {@link RCP_QUIC_ERROR_CODE_FAILED} 1007920001 - quic operation failed.
 *         {@link RCP_QUIC_ERROR_CODE_INVALID_PARAM} 1007920002 - invalid parameter.
 *         {@link RCP_QUIC_ERROR_CODE_INVALID_STATE} 1007920003 - invalid connection state.
 *         {@link RCP_QUIC_ERROR_CODE_OUT_OF_MEM} 1007920004 - out of memory.
 *         {@link RCP_QUIC_ERROR_CODE_CLOSE_FROM_PEER} 1007920005 - quic connection close by peer.
 *         {@link RCP_QUIC_ERROR_CODE_HANDSHAKE_TIMEOUT} 1007920006 - quic connection handshake timeout.
 *         {@link RCP_QUIC_ERROR_CODE_NETWORK_IDLE_TIMEOUT} 1007920007 - quic connection idle timeout.
 *         {@link RCP_QUIC_ERROR_INVALID_FRAME} 1007920008 - quic connection receive invalid frame.
 *         {@link RCP_QUIC_ERROR_CODE_SEND_PENDING} 1007920009 - quic connection send pending.
 *         {@link RCP_QUIC_ERROR_CODE_FINALIZE_PENDING} 1007920010 - quic connection close pending.
 *         {@link RCP_QUIC_ERROR_CODE_NETWORK_UNREACHABLE} 1007920011 - network unreach.
 *         {@link RCP_QUIC_ERROR_CODE_ENCRYPT_ERROR} 1007920012 - encrypt error.
 *         {@link RCP_QUIC_ERROR_CODE_BUFFER_TOO_SMALL} 1007920013 - inner buffer too small.
 *         {@link RCP_QUIC_ERROR_CODE_EAGAIN} 1007920015 - resource temporarily unavailable.
 *         {@link RCP_QUIC_ERROR_CODE_STREAM_CLOSED} 1007920018 - quic stream is closed.
 *         {@link RCP_QUIC_ERROR_CODE_STREAM_RESET_RECEIVED} 1007920019 - quic stream is reset by peer.
 *         {@link RCP_QUIC_ERROR_CODE_STREAM_STOP_SENDING_RECEIVED} 1007920020 - quic stream is received stop sending.
 * @since 26.0.0
 */
Rcp_QuicErrorCode HMS_Rcp_QuicConnStreamShutdown(Rcp_QuicConn *conn, uint64_t streamId, Rcp_QuicStreamShutdown flag,
                                                 uint64_t appErr);

/**
 * @brief Get quic stream type  based on stream id.
 * @param streamId The created QUIC stream ID.
 * @return Rcp_QuicStreamDirection.
 * @since 26.0.0
 */
Rcp_QuicStreamDirection HMS_Rcp_QuicStreamGetDirection(uint64_t streamId);

/**
 * @brief free Rcp_QuicSlist. See {@link Rcp_QuicSlist}.
 * @param list The pointer of Rcp_QuicSlist.
 * @since 26.0.0
 */
void HMS_Rcp_QuicFreeSlist(Rcp_QuicSlist *list);

#ifdef __cplusplus
}
#endif

#endif // RCP_QUIC_H

/** @} */
