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

#include "transport_parameters.h"
#include <inttypes.h>

// Decimal radix for strtoull parsing (eliminate magic number)
#define DECIMAL_RADIX 10
// Max decimal digits for uint64 (19-20 digits, plus "=" and ";")
#define TP_FIELD_VALUE_MAX_LEN 22

#define TP_KEY_MAX_IDLE_TIMEOUT_MS "maxIdleTimeoutMs"
#define TP_KEY_INITIAL_MAX_DATA "initialMaxData"
#define TP_KEY_INITIAL_MAX_STREAM_DATA_BIDI_LOCAL "initialMaxStreamDataBidiLocal"
#define TP_KEY_INITIAL_MAX_STREAM_DATA_BIDI_REMOTE "initialMaxStreamDataBidiRemote"
#define TP_KEY_INITIAL_MAX_STREAM_DATA_UNI "initialMaxStreamDataUni"
#define TP_KEY_INITIAL_MAX_STREAMS_BIDI "initialMaxStreamsBidi"
#define TP_KEY_INITIAL_MAX_STREAMS_UNI "initialMaxStreamsUni"
#define TP_KEY_ACK_DELAY_EXPONENT "ackDelayExponent"
#define TP_KEY_MAX_ACK_DELAY "maxAckDelay"
#define TP_KEY_MAX_UDP_PAYLOAD_SIZE "maxUdpPayloadSize"
#define TP_KEY_ACTIVE_CONNECTION_ID_LIMIT "activeConnectionIdLimit"
#define TP_KEY_DISABLE_ACTIVE_MIGRATION "disableActiveMigration"

static bool EAT_TransportParamWriteVarInt(EAT_PacketBuffer *writer, uint64_t id, uint64_t value)
{
    uint8_t length = EAT_VariableIntSize(value);
    if (EAT_EncodeVariableInt(id, writer) == 0) {
        return false;
    }
    if (EAT_EncodeVariableInt(length, writer) == 0) {
        return false;
    }
    if (EAT_EncodeVariableInt(value, writer) == 0) {
        return false;
    }
    return true;
}

static bool EAT_TransportParamWriteVarArray(EAT_PacketBuffer *writer, uint64_t id, uint8_t *value, uint8_t length)
{
    if (EAT_EncodeVariableInt(id, writer) == 0) {
        return false;
    }
    if (EAT_EncodeVariableInt(length, writer) == 0) {
        return false;
    }
    if (!EAT_PacketBufferPut(writer, value, length)) {
        return false;
    }

    return true;
}

bool EAT_TransportParametersEncode(
    const EAT_TransportParameters *param, uint8_t *buffer, uint16_t bufLen, uint16_t *tpLen)
{
    EAT_PacketBuffer writer = {
        .base = buffer,
        .offset = 0,
        .length = bufLen,
    };

    *tpLen = 0;
    // EAT_TP_ID_ORIGINAL_DESTINATION_CONNECTION_ID 0x00
    if (param->isSet.originalDestinationConnectionId > 0U) {
        if (!EAT_TransportParamWriteVarArray(&writer, EAT_TP_ID_ORIGINAL_DESTINATION_CONNECTION_ID,
            (uint8_t *)param->originalDestinationConnectionId, param->originalDestinationConnectionIdLength)) {
            return false;
        }
    }

    // EAT_TP_ID_IDLE_TIMEOUT 0x01
    if (param->isSet.maxIdleTimeoutMs > 0U) {
        if (!EAT_TransportParamWriteVarInt(&writer, EAT_TP_ID_IDLE_TIMEOUT, param->maxIdleTimeoutMs)) {
            return false;
        }
    }

    // EAT_TP_ID_STATELESS_RESET_TOKEN 0x02
    if (param->isSet.statelessResetToken > 0U) {
        if (!EAT_TransportParamWriteVarArray(&writer, EAT_TP_ID_STATELESS_RESET_TOKEN,
            (uint8_t *)param->statelessResetToken, EAT_STATELESS_RESET_TOKEN_LEN)) {
            return false;
        }
    }

    // EAT_TP_ID_MAX_UDP_PAYLOAD_SIZE 0x03
    if (param->isSet.maxUdpPayloadSize > 0U) {
        if (!EAT_TransportParamWriteVarInt(&writer, EAT_TP_ID_MAX_UDP_PAYLOAD_SIZE, param->maxUdpPayloadSize)) {
            return false;
        }
    }

    // EAT_TP_ID_INITIAL_MAX_DATA 0x04
    if (param->isSet.initialMaxData > 0U) {
        if (!EAT_TransportParamWriteVarInt(&writer, EAT_TP_ID_INITIAL_MAX_DATA, param->initialMaxData)) {
            return false;
        }
    }

    // EAT_TP_ID_INITIAL_MAX_STREAM_DATA_BIDI_LOCAL 0x05
    if (param->isSet.initialMaxStreamDataBidiLocal > 0U) {
        if (!EAT_TransportParamWriteVarInt(
            &writer, EAT_TP_ID_INITIAL_MAX_STREAM_DATA_BIDI_LOCAL, param->initialMaxStreamDataBidiLocal)) {
            return false;
        }
    }

    // EAT_TP_ID_INITIAL_MAX_STREAM_DATA_BIDI_REMOTE 0x06
    if (param->isSet.initialMaxStreamDataBidiRemote > 0U) {
        if (!EAT_TransportParamWriteVarInt(
            &writer, EAT_TP_ID_INITIAL_MAX_STREAM_DATA_BIDI_REMOTE, param->initialMaxStreamDataBidiRemote)) {
            return false;
        }
    }

    // EAT_TP_ID_INITIAL_MAX_STREAM_DATA_UNI 0x07
    if (param->isSet.initialMaxStreamDataUni > 0U) {
        if (!EAT_TransportParamWriteVarInt(
            &writer, EAT_TP_ID_INITIAL_MAX_STREAM_DATA_UNI, param->initialMaxStreamDataUni)) {
            return false;
        }
    }

    // EAT_TP_ID_INITIAL_MAX_STREAMS_BIDI 0x08
    if (param->isSet.initialMaxStreamsBidi > 0U) {
        if (!EAT_TransportParamWriteVarInt(&writer, EAT_TP_ID_INITIAL_MAX_STREAMS_BIDI, param->initialMaxStreamsBidi)) {
            return false;
        }
    }

    // EAT_TP_ID_INITIAL_MAX_STREAMS_UNI 0x09
    if (param->isSet.initialMaxStreamsUni > 0U) {
        if (!EAT_TransportParamWriteVarInt(&writer, EAT_TP_ID_INITIAL_MAX_STREAMS_UNI, param->initialMaxStreamsUni)) {
            return false;
        }
    }

    // EAT_TP_ID_ACK_DELAY_EXPONENT 0x0A
    if (param->isSet.ackDelayExponent > 0U) {
        if (!EAT_TransportParamWriteVarInt(&writer, EAT_TP_ID_ACK_DELAY_EXPONENT, param->ackDelayExponent)) {
            return false;
        }
    }

    // EAT_TP_ID_MAX_ACK_DELAY 0x0B
    if (param->isSet.maxAckDelay > 0U) {
        if (!EAT_TransportParamWriteVarInt(&writer, EAT_TP_ID_MAX_ACK_DELAY, param->maxAckDelay)) {
            return false;
        }
    }

    // EAT_TP_ID_DISABLE_ACTIVE_MIGRATION 0x0C
    // EAT_TP_ID_PREFERRED_ADDRESS 0x0D
    // EAT_TP_ID_ACTIVE_CONNECTION_ID_LIMIT 0x0E
    if (param->isSet.activeConnectionIdLimit > 0U) {
        if (!EAT_TransportParamWriteVarInt(
            &writer, EAT_TP_ID_ACTIVE_CONNECTION_ID_LIMIT, param->activeConnectionIdLimit)) {
            return false;
        }
    }

    // EAT_TP_ID_INITIAL_SOURCE_CONNECTION_ID 0x0F
    if (param->isSet.initialSourceConnectionId > 0U) {
        if (!EAT_TransportParamWriteVarArray(&writer, EAT_TP_ID_INITIAL_SOURCE_CONNECTION_ID,
            (uint8_t *)param->initialSourceConnectionId, param->initialSourceConnectionIdLength)) {
            return false;
        }
    }

    // EAT_TP_ID_RETRY_SOURCE_CONNECTION_ID 0x10
    if (param->isSet.retrySourceConnectionId > 0U) {
        if (!EAT_TransportParamWriteVarArray(&writer, EAT_TP_ID_RETRY_SOURCE_CONNECTION_ID,
            (uint8_t *)param->retrySourceConnectionId, param->retrySourceConnectionIdLength)) {
            return false;
        }
    }

    *tpLen = writer.offset;
    return true;
}

bool EAT_TransportParametersDecode(EAT_TransportParameters *param, const uint8_t *buffer, uint16_t bufLen)
{
    EAT_PacketBuffer reader = {
        .base = (uint8_t *)buffer,
        .offset = 0,
        .length = bufLen,
    };

    param->flags = 0U;
    while (reader.offset < reader.length) {
        uint64_t id;
        if (EAT_DecodeVariableInt(&id, &reader) == 0) {
            return false;
        }

        uint64_t length;
        if (EAT_DecodeVariableInt(&length, &reader) == 0) {
            return false;
        }

        if (length > EAT_PacketBufferLeft(&reader)) {
            return false;
        }

        // EAT_TP_ID_DISABLE_ACTIVE_MIGRATION, EAT_TP_ID_PREFERRED_ADDRESS haven't been used yet
        switch (id) {
            case EAT_TP_ID_ORIGINAL_DESTINATION_CONNECTION_ID:
                if (length > EAT_CID_MAX_LEN) {
                    return false;
                }
                param->originalDestinationConnectionIdLength = (uint8_t)length;
                (void)memcpy_s(
                    param->originalDestinationConnectionId, EAT_CID_MAX_LEN, EAT_PacketBufferTail(&reader), length);
                reader.offset += (uint16_t)length;
                param->isSet.originalDestinationConnectionId = 1U;
                break;
            case EAT_TP_ID_IDLE_TIMEOUT:
                if (EAT_DecodeVariableInt(&param->maxIdleTimeoutMs, &reader) == 0) {
                    return false;
                }
                param->isSet.maxIdleTimeoutMs = 1U;
                break;
            case EAT_TP_ID_STATELESS_RESET_TOKEN:
                if (length > EAT_STATELESS_RESET_TOKEN_LEN) {
                    return false;
                }
                (void)memcpy_s(
                    param->statelessResetToken, EAT_STATELESS_RESET_TOKEN_LEN, EAT_PacketBufferTail(&reader), length);
                reader.offset += length;
                param->isSet.statelessResetToken = 1U;
                break;
            case EAT_TP_ID_MAX_UDP_PAYLOAD_SIZE:
                if (EAT_DecodeVariableInt(&param->maxUdpPayloadSize, &reader) == 0) {
                    return false;
                }
                param->isSet.maxUdpPayloadSize = 1U;
                break;
            case EAT_TP_ID_INITIAL_MAX_DATA:
                if (EAT_DecodeVariableInt(&param->initialMaxData, &reader) == 0) {
                    return false;
                }
                param->isSet.initialMaxData = 1U;
                break;
            case EAT_TP_ID_INITIAL_MAX_STREAM_DATA_BIDI_LOCAL:
                if (EAT_DecodeVariableInt(&param->initialMaxStreamDataBidiLocal, &reader) == 0) {
                    return false;
                }
                param->isSet.initialMaxStreamDataBidiLocal = 1U;
                break;
            case EAT_TP_ID_INITIAL_MAX_STREAM_DATA_BIDI_REMOTE:
                if (EAT_DecodeVariableInt(&param->initialMaxStreamDataBidiRemote, &reader) == 0) {
                    return false;
                }
                param->isSet.initialMaxStreamDataBidiRemote = 1U;
                break;
            case EAT_TP_ID_INITIAL_MAX_STREAM_DATA_UNI:
                if (EAT_DecodeVariableInt(&param->initialMaxStreamDataUni, &reader) == 0) {
                    return false;
                }
                param->isSet.initialMaxStreamDataUni = 1U;
                break;
            case EAT_TP_ID_INITIAL_MAX_STREAMS_BIDI:
                if (EAT_DecodeVariableInt(&param->initialMaxStreamsBidi, &reader) == 0) {
                    return false;
                }
                param->isSet.initialMaxStreamsBidi = 1U;
                break;
            case EAT_TP_ID_INITIAL_MAX_STREAMS_UNI:
                if (EAT_DecodeVariableInt(&param->initialMaxStreamsUni, &reader) == 0) {
                    return false;
                }
                param->isSet.initialMaxStreamsUni = 1U;
                break;
            case EAT_TP_ID_ACK_DELAY_EXPONENT:
                if (EAT_DecodeVariableInt(&param->ackDelayExponent, &reader) == 0) {
                    return false;
                }
                param->isSet.ackDelayExponent = 1U;
                break;
            case EAT_TP_ID_MAX_ACK_DELAY:
                if (EAT_DecodeVariableInt(&param->maxAckDelay, &reader) == 0) {
                    return false;
                }
                param->isSet.maxAckDelay = 1U;
                break;
            case EAT_TP_ID_ACTIVE_CONNECTION_ID_LIMIT:
                if (EAT_DecodeVariableInt(&param->activeConnectionIdLimit, &reader) == 0) {
                    return false;
                }
                param->isSet.activeConnectionIdLimit = 1U;
                break;
            case EAT_TP_ID_INITIAL_SOURCE_CONNECTION_ID:
                if (length > EAT_CID_MAX_LEN) {
                    return false;
                }
                param->initialSourceConnectionIdLength = (uint8_t)length;
                (void)memcpy_s(
                    param->initialSourceConnectionId, EAT_CID_MAX_LEN, EAT_PacketBufferTail(&reader), length);
                reader.offset += (uint16_t)length;
                param->isSet.initialSourceConnectionId = 1U;
                break;
            case EAT_TP_ID_RETRY_SOURCE_CONNECTION_ID:
                if (length > EAT_CID_MAX_LEN) {
                    return false;
                }
                param->retrySourceConnectionIdLength = (uint8_t)length;
                (void)memcpy_s(param->retrySourceConnectionId, EAT_CID_MAX_LEN, EAT_PacketBufferTail(&reader), length);
                reader.offset += (uint16_t)length;
                param->isSet.retrySourceConnectionId = 1U;
                break;
            default:
                reader.offset += (uint16_t)length;
                break;
        }
    }
    return true;
}

static int EAT_TpSerializeFieldUint64(const char *name, uint64_t value, char *buf, size_t bufLen, bool isSet)
{
    if (!isSet) {
        return 0;
    }
    size_t len = strlen(name) + TP_FIELD_VALUE_MAX_LEN;
    if (buf == NULL && bufLen == 0) {
        return (int)len;
    }
    if (bufLen < len + 1) {
        return -1;
    }
    return sprintf_s(buf, bufLen, "%s=%" PRIu64 ";", name, value);
}

/**
 * @brief Get the buffer size needed to serialize transport parameters
 *
 * @param tp Transport parameters
 * @return Required buffer size (not including null terminator), or 0 on error
 */
size_t EAT_TransportParametersGetSerializeSize(const EAT_TransportParameters *tp)
{
    if (tp == NULL) {
        return 0;
    }

    size_t totalLen = 0;
    int n = EAT_TpSerializeFieldUint64(
        TP_KEY_MAX_IDLE_TIMEOUT_MS, tp->maxIdleTimeoutMs, NULL, 0, tp->isSet.maxIdleTimeoutMs);
    if (n < 0) {
        return 0;
    }
    totalLen += n;

    n = EAT_TpSerializeFieldUint64(TP_KEY_INITIAL_MAX_DATA, tp->initialMaxData, NULL, 0, tp->isSet.initialMaxData);
    if (n < 0) {
        return 0;
    }
    totalLen += n;

    n = EAT_TpSerializeFieldUint64(TP_KEY_INITIAL_MAX_STREAM_DATA_BIDI_LOCAL, tp->initialMaxStreamDataBidiLocal, NULL,
        0, tp->isSet.initialMaxStreamDataBidiLocal);
    if (n < 0) {
        return 0;
    }
    totalLen += n;

    n = EAT_TpSerializeFieldUint64(TP_KEY_INITIAL_MAX_STREAM_DATA_BIDI_REMOTE, tp->initialMaxStreamDataBidiRemote, NULL,
        0, tp->isSet.initialMaxStreamDataBidiRemote);
    if (n < 0) {
        return 0;
    }
    totalLen += n;

    n = EAT_TpSerializeFieldUint64(
        TP_KEY_INITIAL_MAX_STREAM_DATA_UNI, tp->initialMaxStreamDataUni, NULL, 0, tp->isSet.initialMaxStreamDataUni);
    if (n < 0) {
        return 0;
    }
    totalLen += n;

    n = EAT_TpSerializeFieldUint64(
        TP_KEY_INITIAL_MAX_STREAMS_BIDI, tp->initialMaxStreamsBidi, NULL, 0, tp->isSet.initialMaxStreamsBidi);
    if (n < 0) {
        return 0;
    }
    totalLen += n;

    n = EAT_TpSerializeFieldUint64(
        TP_KEY_INITIAL_MAX_STREAMS_UNI, tp->initialMaxStreamsUni, NULL, 0, tp->isSet.initialMaxStreamsUni);
    if (n < 0) {
        return 0;
    }
    totalLen += n;

    n = EAT_TpSerializeFieldUint64(
        TP_KEY_ACK_DELAY_EXPONENT, tp->ackDelayExponent, NULL, 0, tp->isSet.ackDelayExponent);
    if (n < 0) {
        return 0;
    }
    totalLen += n;

    n = EAT_TpSerializeFieldUint64(TP_KEY_MAX_ACK_DELAY, tp->maxAckDelay, NULL, 0, tp->isSet.maxAckDelay);
    if (n < 0) {
        return 0;
    }
    totalLen += n;

    n = EAT_TpSerializeFieldUint64(
        TP_KEY_MAX_UDP_PAYLOAD_SIZE, tp->maxUdpPayloadSize, NULL, 0, tp->isSet.maxUdpPayloadSize);
    if (n < 0) {
        return 0;
    }
    totalLen += n;

    n = EAT_TpSerializeFieldUint64(TP_KEY_DISABLE_ACTIVE_MIGRATION, 1, NULL, 0, tp->isSet.disableActiveMigration);
    if (n < 0) {
        return 0;
    }
    totalLen += n;

    n = EAT_TpSerializeFieldUint64(
        TP_KEY_ACTIVE_CONNECTION_ID_LIMIT, tp->activeConnectionIdLimit, NULL, 0, tp->isSet.activeConnectionIdLimit);
    if (n < 0) {
        return 0;
    }
    totalLen += n;

    return totalLen;
}

/**
 * @brief Serialize Transport Parameters to string format for 0-RTT persistence
 *
 * Output format: "key1=value1;key2=value2;..."
 *
 * @param tp Transport parameters to serialize
 * @param buf Output buffer
 * @param bufLen Buffer length
 * @return true on success, false on failure
 */
bool EAT_TransportParametersSerializeToString(const EAT_TransportParameters *tp, char *buf, size_t bufLen)
{
    if (tp == NULL || buf == NULL || bufLen == 0) {
        return false;
    }

    char *p = buf;
    size_t remaining = bufLen;
    int n = EAT_TpSerializeFieldUint64(
        TP_KEY_MAX_IDLE_TIMEOUT_MS, tp->maxIdleTimeoutMs, p, remaining, tp->isSet.maxIdleTimeoutMs);
    if (n < 0) {
        return false;
    }
    p += (size_t)n;
    remaining -= (size_t)n;

    n = EAT_TpSerializeFieldUint64(TP_KEY_INITIAL_MAX_DATA, tp->initialMaxData, p, remaining, tp->isSet.initialMaxData);
    if (n < 0) {
        return false;
    }
    p += (size_t)n;
    remaining -= (size_t)n;

    n = EAT_TpSerializeFieldUint64(TP_KEY_INITIAL_MAX_STREAM_DATA_BIDI_LOCAL, tp->initialMaxStreamDataBidiLocal, p,
        remaining, tp->isSet.initialMaxStreamDataBidiLocal);
    if (n < 0) {
        return false;
    }
    p += (size_t)n;
    remaining -= (size_t)n;

    n = EAT_TpSerializeFieldUint64(TP_KEY_INITIAL_MAX_STREAM_DATA_BIDI_REMOTE, tp->initialMaxStreamDataBidiRemote, p,
        remaining, tp->isSet.initialMaxStreamDataBidiRemote);
    if (n < 0) {
        return false;
    }
    p += (size_t)n;
    remaining -= (size_t)n;

    n = EAT_TpSerializeFieldUint64(TP_KEY_INITIAL_MAX_STREAM_DATA_UNI, tp->initialMaxStreamDataUni, p, remaining,
        tp->isSet.initialMaxStreamDataUni);
    if (n < 0) {
        return false;
    }
    p += (size_t)n;
    remaining -= (size_t)n;

    n = EAT_TpSerializeFieldUint64(
        TP_KEY_INITIAL_MAX_STREAMS_BIDI, tp->initialMaxStreamsBidi, p, remaining, tp->isSet.initialMaxStreamsBidi);
    if (n < 0) {
        return false;
    }
    p += (size_t)n;
    remaining -= (size_t)n;

    n = EAT_TpSerializeFieldUint64(
        TP_KEY_INITIAL_MAX_STREAMS_UNI, tp->initialMaxStreamsUni, p, remaining, tp->isSet.initialMaxStreamsUni);
    if (n < 0) {
        return false;
    }
    p += (size_t)n;
    remaining -= (size_t)n;

    n = EAT_TpSerializeFieldUint64(
        TP_KEY_ACK_DELAY_EXPONENT, tp->ackDelayExponent, p, remaining, tp->isSet.ackDelayExponent);
    if (n < 0) {
        return false;
    }
    p += (size_t)n;
    remaining -= (size_t)n;

    n = EAT_TpSerializeFieldUint64(TP_KEY_MAX_ACK_DELAY, tp->maxAckDelay, p, remaining, tp->isSet.maxAckDelay);
    if (n < 0) {
        return false;
    }
    p += (size_t)n;
    remaining -= (size_t)n;

    n = EAT_TpSerializeFieldUint64(
        TP_KEY_MAX_UDP_PAYLOAD_SIZE, tp->maxUdpPayloadSize, p, remaining, tp->isSet.maxUdpPayloadSize);
    if (n < 0) {
        return false;
    }
    p += (size_t)n;
    remaining -= (size_t)n;

    n = EAT_TpSerializeFieldUint64(TP_KEY_DISABLE_ACTIVE_MIGRATION, 1, p, remaining, tp->isSet.disableActiveMigration);
    if (n < 0) {
        return false;
    }
    p += (size_t)n;
    remaining -= (size_t)n;

    n = EAT_TpSerializeFieldUint64(TP_KEY_ACTIVE_CONNECTION_ID_LIMIT, tp->activeConnectionIdLimit, p, remaining,
        tp->isSet.activeConnectionIdLimit);
    if (n < 0) {
        return false;
    }

    return true;
}

static bool EAT_TpTryParseField(
    char **p, const char *key, size_t keyLen, uint64_t minVal, uint64_t maxVal, uint64_t *valuePtr)
{
    if (strncmp(*p, key, keyLen) != 0 || *(*p + keyLen) != '=') {
        return false;
    }
    *p += keyLen + 1;
    uint64_t val = (errno = 0, (uint64_t)strtoull(*p, p, DECIMAL_RADIX));
    if (errno != 0 || (**p != ';' && **p != '\0')) {
        return false;
    }
    if (minVal != 0 && maxVal != 0 && (val < minVal || val > maxVal)) {
        return false;
    }
    *valuePtr = val;
    return true;
}

static void EAT_TpParseStringEntry(EAT_TransportParameters *tp, char **p)
{
    if (EAT_TpTryParseField(
        p, TP_KEY_MAX_IDLE_TIMEOUT_MS, strlen(TP_KEY_MAX_IDLE_TIMEOUT_MS), 0, 0, &tp->maxIdleTimeoutMs)) {
        tp->isSet.maxIdleTimeoutMs = 1U;
        return;
    }
    if (EAT_TpTryParseField(p, TP_KEY_INITIAL_MAX_DATA, strlen(TP_KEY_INITIAL_MAX_DATA), 0, 0, &tp->initialMaxData)) {
        tp->isSet.initialMaxData = 1U;
        return;
    }
    if (EAT_TpTryParseField(p, TP_KEY_INITIAL_MAX_STREAM_DATA_BIDI_LOCAL,
            strlen(TP_KEY_INITIAL_MAX_STREAM_DATA_BIDI_LOCAL), 0, 0, &tp->initialMaxStreamDataBidiLocal)) {
        tp->isSet.initialMaxStreamDataBidiLocal = 1U;
        return;
    }
    if (EAT_TpTryParseField(p, TP_KEY_INITIAL_MAX_STREAM_DATA_BIDI_REMOTE,
            strlen(TP_KEY_INITIAL_MAX_STREAM_DATA_BIDI_REMOTE), 0, 0, &tp->initialMaxStreamDataBidiRemote)) {
        tp->isSet.initialMaxStreamDataBidiRemote = 1U;
        return;
    }
    if (EAT_TpTryParseField(p, TP_KEY_INITIAL_MAX_STREAM_DATA_UNI, strlen(TP_KEY_INITIAL_MAX_STREAM_DATA_UNI), 0, 0,
            &tp->initialMaxStreamDataUni)) {
        tp->isSet.initialMaxStreamDataUni = 1U;
        return;
    }
    if (EAT_TpTryParseField(p, TP_KEY_INITIAL_MAX_STREAMS_BIDI, strlen(TP_KEY_INITIAL_MAX_STREAMS_BIDI), 0, 0,
            &tp->initialMaxStreamsBidi)) {
        tp->isSet.initialMaxStreamsBidi = 1U;
        return;
    }
    if (EAT_TpTryParseField(p, TP_KEY_INITIAL_MAX_STREAMS_UNI, strlen(TP_KEY_INITIAL_MAX_STREAMS_UNI), 0, 0,
            &tp->initialMaxStreamsUni)) {
        tp->isSet.initialMaxStreamsUni = 1U;
        return;
    }
    if (EAT_TpTryParseField(p, TP_KEY_ACK_DELAY_EXPONENT, strlen(TP_KEY_ACK_DELAY_EXPONENT), 0,
            EAT_MAX_ACK_DELAY_EXPONENT, &tp->ackDelayExponent)) {
        tp->isSet.ackDelayExponent = 1U;
        return;
    }
    if (EAT_TpTryParseField(p, TP_KEY_MAX_ACK_DELAY, strlen(TP_KEY_MAX_ACK_DELAY), 0, EAT_MAX_VALUE_MAX_ACK_DELAY_MS,
            &tp->maxAckDelay)) {
        tp->isSet.maxAckDelay = 1U;
        return;
    }
    if (EAT_TpTryParseField(p, TP_KEY_MAX_UDP_PAYLOAD_SIZE, strlen(TP_KEY_MAX_UDP_PAYLOAD_SIZE),
            EAT_MIN_UDP_PAYLOAD_SIZE, EAT_MAX_UDP_PAYLOAD_SIZE, &tp->maxUdpPayloadSize)) {
        tp->isSet.maxUdpPayloadSize = 1U;
        return;
    }
    if (EAT_TpTryParseField(p, TP_KEY_ACTIVE_CONNECTION_ID_LIMIT, strlen(TP_KEY_ACTIVE_CONNECTION_ID_LIMIT), 0, 0,
            &tp->activeConnectionIdLimit)) {
        tp->isSet.activeConnectionIdLimit = 1U;
        return;
    }
    if (EAT_TpTryParseField(p, TP_KEY_DISABLE_ACTIVE_MIGRATION, strlen(TP_KEY_DISABLE_ACTIVE_MIGRATION), 1U, 1U,
            (uint64_t *)&tp->disableActiveMigration)) {
        tp->isSet.disableActiveMigration = 1U;
    }
}

/**
 * @brief Parse Transport Parameters from string format
 *
 * Input format: "key1=value1;key2=value2;..."
 *
 * @param tp Output Transport parameters structure
 * @param tpStr Input string
 * @return true on success, false on failure
 */
bool EAT_TransportParametersParseFromString(EAT_TransportParameters *tp, const char *tpStr)
{
    if (tp == NULL || tpStr == NULL) {
        return false;
    }

    (void)memset_s(tp, sizeof(EAT_TransportParameters), 0, sizeof(EAT_TransportParameters));

    char *p = (char *)tpStr;
    while (*p != '\0') {
        if (*p == ';') {
            p++;
            continue;
        }
        EAT_TpParseStringEntry(tp, &p);
        char *next = strchr(p, ';');
        if (next != NULL) {
            p = next + 1;
        } else {
            break;
        }
    }

    return true;
}