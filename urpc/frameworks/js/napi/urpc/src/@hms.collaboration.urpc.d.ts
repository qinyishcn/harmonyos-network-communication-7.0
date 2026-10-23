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
 * @file This module is used for remote procedure call.
 * @kit RemoteCommunicationKit
 */

import type { BusinessError } from '@ohos.base';

/**
 * Provides urpc APIs.
 * @namespace urpc
 * @syscap SystemCapability.Collaboration.RemoteCommunication
 * @stagemodelonly
 * @since 5.0.1(13) dynamic
 * @since 6.1.1(24) static
 */
declare namespace urpc {
    /**
     * Flowbuf data type.
     * @typedef {'INT8'
     *     | 'UINT8'
     *     | 'INT16'
     *     | 'UINT16'
     *     | 'INT32'
     *     | 'UINT32'
     *     | 'INT64'
     *     | 'UINT64'
     *     | 'BOOL'
     *     | 'FLOAT'
     *     | 'DOUBLE'
     *     | 'STRING'
     *     | 'BYTES'
     *     | 'MESSAGE'
     *     | 'REPEATED_INT8'
     *     | 'REPEATED_UINT8'
     *     | 'REPEATED_INT16'
     *     | 'REPEATED_UINT16'
     *     | 'REPEATED_INT32'
     *     | 'REPEATED_UINT32'
     *     | 'REPEATED_INT64'
     *     | 'REPEATED_UINT64'
     *     | 'REPEATED_BOOL'
     *     | 'REPEATED_FLOAT'
     *     | 'REPEATED_DOUBLE'
     *     | 'REPEATED_STRING'
     *     | 'REPEATED_BYTES'
     *     | 'REPEATED_MESSAGE'
     *     | 'ARRAY_INT8'
     *     | 'ARRAY_UINT8'
     *     | 'ARRAY_INT16'
     *     | 'ARRAY_UINT16'
     *     | 'ARRAY_INT32'
     *     | 'ARRAY_UINT32'
     *     | 'ARRAY_INT64'
     *     | 'ARRAY_UINT64'
     *     | 'ARRAY_BOOL'
     *     | 'ARRAY_FLOAT'
     *     | 'ARRAY_DOUBLE'}
     * @syscap SystemCapability.Collaboration.RemoteCommunication
     * @stagemodelonly
     * @since 5.0.1(13) dynamic
     * @since 6.1.1(24) static
     */
    type FlowbufType =
          'INT8'
        | 'UINT8'
        | 'INT16'
        | 'UINT16'
        | 'INT32'
        | 'UINT32'
        | 'INT64'
        | 'UINT64'
        | 'BOOL'
        | 'FLOAT'
        | 'DOUBLE'
        | 'STRING'
        | 'BYTES'
        | 'MESSAGE'
        | 'REPEATED_INT8'
        | 'REPEATED_UINT8'
        | 'REPEATED_INT16'
        | 'REPEATED_UINT16'
        | 'REPEATED_INT32'
        | 'REPEATED_UINT32'
        | 'REPEATED_INT64'
        | 'REPEATED_UINT64'
        | 'REPEATED_BOOL'
        | 'REPEATED_FLOAT'
        | 'REPEATED_DOUBLE'
        | 'REPEATED_STRING'
        | 'REPEATED_BYTES'
        | 'REPEATED_MESSAGE'
        | 'ARRAY_INT8'
        | 'ARRAY_UINT8'
        | 'ARRAY_INT16'
        | 'ARRAY_UINT16'
        | 'ARRAY_INT32'
        | 'ARRAY_UINT32'
        | 'ARRAY_INT64'
        | 'ARRAY_UINT64'
        | 'ARRAY_BOOL'
        | 'ARRAY_FLOAT'
        | 'ARRAY_DOUBLE';

    /**
     * Flowbuf data element.
     * @typedef FlowbufElement<T>
     * @syscap SystemCapability.Collaboration.RemoteCommunication
     * @stagemodelonly
     * @since 5.0.1(13) dynamic
     * @since 6.1.1(24) static
     */
    interface FlowbufElement<T> {
        /**
         * Flowbuf data type.
         * @type { FlowbufType }
         * @syscap SystemCapability.Collaboration.RemoteCommunication
         * @stagemodelonly
         * @since 5.0.1(13) dynamic
         * @since 6.1.1(24) static
         */
        type: FlowbufType;
        /**
         * Flowbuf data value.
         * @type { T }
         * @syscap SystemCapability.Collaboration.RemoteCommunication
         * @stagemodelonly
         * @since 5.0.1(13) dynamic
         * @since 6.1.1(24) static
         */
        value: T;
        /**
         * Flowbuf data name.
         * @type { T }
         * @syscap SystemCapability.Collaboration.RemoteCommunication
         * @stagemodelonly
         * @since 5.0.1(13) dynamic
         * @since 6.1.1(24) static
         */
        name : string;
    }

    /**
     * Flowbuf array element.
     * @typedef FlowbufArrayElement<T>
     * @syscap SystemCapability.Collaboration.RemoteCommunication
     * @stagemodelonly
     * @since 5.0.1(13) dynamic
     * @since 6.1.1(24) static
     */
    interface FlowbufArrayElement<T> {
        /**
         * Flowbuf data type.
         * @type { FlowbufType }
         * @syscap SystemCapability.Collaboration.RemoteCommunication
         * @stagemodelonly
         * @since 5.0.1(13) dynamic
         * @since 6.1.1(24) static
         */
        type: FlowbufType;
        /**
         * Flowbuf array value.
         * @type { T[] }
         * @syscap SystemCapability.Collaboration.RemoteCommunication
         * @stagemodelonly
         * @since 5.0.1(13) dynamic
         * @since 6.1.1(24) static
         */
        value: T[];
        /**
         * Flowbuf array length.
         * @type { int }
         * @syscap SystemCapability.Collaboration.RemoteCommunication
         * @stagemodelonly
         * @since 5.0.1(13) dynamic
         * @since 6.1.1(24) static
         */
        length: int;
    }

    /**
     * Urpc mode.
     * @typedef { string }
     * @syscap SystemCapability.Collaboration.RemoteCommunication
     * @stagemodelonly
     * @since 5.0.1(13) dynamic
     * @since 6.1.1(24) static
     */
    type UrpcMode = 'client';

    /**
     * Urpc communication protocol.
     * @typedef { string }
     * @syscap SystemCapability.Collaboration.RemoteCommunication
     * @stagemodelonly
     * @since 5.0.1(13) dynamic
     * @since 6.1.1(24) static
     */
    type UrpcProtocol = 'eat';

    /**
     * Ip and port.
     * @typedef IpAndPort
     * @syscap SystemCapability.Collaboration.RemoteCommunication
     * @stagemodelonly
     * @since 5.0.1(13) dynamic
     * @since 6.1.1(24) static
     */
    interface IpAndPort {
        /**
         * Service ip address.
         * @type { string }
         * @syscap SystemCapability.Collaboration.RemoteCommunication
         * @stagemodelonly
         * @since 5.0.1(13) dynamic
         * @since 6.1.1(24) static
         */
        ip: string;
        /**
         * Service port.
         * @type { int }
         * @syscap SystemCapability.Collaboration.RemoteCommunication
         * @stagemodelonly
         * @since 5.0.1(13) dynamic
         * @since 6.1.1(24) static
         */
        port: int;
    }

    /**
     * Urpc response object and calling id.
     * @typedef UrpcPromise
     * @syscap SystemCapability.Collaboration.RemoteCommunication
     * @stagemodelonly
     * @since 5.0.1(13) dynamic
     * @since 6.1.1(24) static
     */
    interface UrpcPromise {
        /**
         * Urpc response object.
         * @type { Promise<Object> }
         * @syscap SystemCapability.Collaboration.RemoteCommunication
         * @stagemodelonly
         * @since 5.0.1(13) dynamic
         * @since 6.1.1(24) static
         */
        promise: Promise<Object>;
        /**
         * Calling id.
         * @type { int }
         * @syscap SystemCapability.Collaboration.RemoteCommunication
         * @stagemodelonly
         * @since 5.0.1(13) dynamic
         * @since 6.1.1(24) static
         */
        callingId: int;
    }

    /**
     * Urpc connect configuration.
     * @typedef UrpcConnectConfiguration
     * @syscap SystemCapability.Collaboration.RemoteCommunication
     * @stagemodelonly
     * @since 5.0.1(13) dynamic
     * @since 6.1.1(24) static
     */
    interface UrpcConnectConfiguration {
        /**
         * Service node.
         * @type { IpAndPort }
         * @syscap SystemCapability.Collaboration.RemoteCommunication
         * @stagemodelonly
         * @since 5.0.1(13) dynamic
         * @since 6.1.1(24) static
         */
        node: IpAndPort;
        /**
         * Urpc protocol.
         * @type { ?UrpcProtocol }
         * @syscap SystemCapability.Collaboration.RemoteCommunication
         * @stagemodelonly
         * @since 5.0.1(13) dynamic
         * @since 6.1.1(24) static
         */
        protocol?: UrpcProtocol;
        /**
         * Multi path switch.
         * @type { ?boolean }
         * @syscap SystemCapability.Collaboration.RemoteCommunication
         * @stagemodelonly
         * @since 5.0.1(13) dynamic
         * @since 6.1.1(24) static
         */
        multiPath?: boolean;
        /**
         * Cert flags.
         * @type { ?int }
         * @syscap SystemCapability.Collaboration.RemoteCommunication
         * @stagemodelonly
         * @since 5.0.1(13) dynamic
         * @since 6.1.1(24) static
         */
        flags?: int;
        /**
         * Cert host.
         * @type { ?string }
         * @syscap SystemCapability.Collaboration.RemoteCommunication
         * @stagemodelonly
         * @since 5.0.1(13) dynamic
         * @since 6.1.1(24) static
         */
        host?: string;
        /**
         * CA certificate path. TLS is enabled when caPath is set and the file is readable;
         * otherwise plain TCP is used.
         * @type { ?string }
         * @syscap SystemCapability.Collaboration.RemoteCommunication
         * @stagemodelonly
         * @since 5.0.1(13) dynamic
         * @since 6.1.1(24) static
         */
        caPath?: string;
    }

    /**
     * urpc init configuration.
     * @typedef UrpcInitConfiguration
     * @syscap SystemCapability.Collaboration.RemoteCommunication
     * @stagemodelonly
     * @since 5.0.1(13) dynamic
     * @since 6.1.1(24) static
     */
    interface UrpcInitConfiguration {
        /**
         * Urpc mode.
         * @type { ?UrpcMode }
         * @syscap SystemCapability.Collaboration.RemoteCommunication
         * @stagemodelonly
         * @since 5.0.1(13) dynamic
         * @since 6.1.1(24) static
         */
        mode?: UrpcMode;
        /**
         * Urpc connect configuration.
         * @type { UrpcConnectConfiguration }
         * @syscap SystemCapability.Collaboration.RemoteCommunication
         * @stagemodelonly
         * @since 5.0.1(13) dynamic
         * @since 6.1.1(24) static
         */
        connect: UrpcConnectConfiguration;
        /**
         * Urpc request timeout.
         * @type { int }
         * @syscap SystemCapability.Collaboration.RemoteCommunication
         * @stagemodelonly
         * @since 5.0.1(13) dynamic
         * @since 6.1.1(24) static
         */
        timeout: int;
    }

    /**
     * Urpc call option.
     * @typedef CallingOption
     * @syscap SystemCapability.Collaboration.RemoteCommunication
     * @stagemodelonly
     * @since 5.0.1(13) dynamic
     * @since 6.1.1(24) static
     */
    interface CallingOption {
        /**
         * Urpc request priority.
         * @type { ?int }
         * @syscap SystemCapability.Collaboration.RemoteCommunication
         * @stagemodelonly
         * @since 5.0.1(13) dynamic
         * @since 6.1.1(24) static
         */
        priority?: int;
    }

    /**
     * Callback for urpc call.
     * @typedef { function }
     * @param { string } funcName - An service method name.
     * @param { object } request - An urpc request.
     * @param { object } returnValue - An urpc response.
     * @param { CallingOption } [config] - Optional parameters {@link CallingOption}.
     * @returns { UrpcPromise } The promise returned by the callback.
     * @throws { BusinessError } 401 - Parameter error.
     * @throws { BusinessError } 1007910001 - Urpc some error.
     * @throws { BusinessError } 1007910002 - Timeout was reached.
     * @throws { BusinessError } 1007910003 - Request is cancel.
     * @throws { BusinessError } 1007910004 - Urpc disconnect.
     * @throws { BusinessError } 1007910005 - Limit of request number.
     * @throws { BusinessError } 1007910006 - Limit of request size.
     * @throws { BusinessError } 1007910008 - Resume transmit error.
     * @throws { BusinessError } 10079100997 - Deserialize failed.
     * @throws { BusinessError } 10079100999 - Urpc stub not found.
     * @syscap SystemCapability.Collaboration.RemoteCommunication
     * @stagemodelonly
     * @since 5.0.1(13) dynamic
     * @since 6.1.1(24) static
     */
    type UrpcCall = (funcName: string, request: object, returnValue: object, config?: CallingOption) => UrpcPromise;

    /**
     * Callback for urpc cancel.
     * @typedef { function }
     * @param { int | int[] } [callingId] - Request number {int | int[]}.
     * @throws { BusinessError } 401 - Parameter error. Possible causes: 1.Incorrect parameter types.
     * @throws { BusinessError } 1007910099 - Urpc stub not found.
     * @syscap SystemCapability.Collaboration.RemoteCommunication
     * @stagemodelonly
     * @since 5.0.1(13) dynamic
     * @since 6.1.1(24) static
     */
    type UrpcCancel = (callingId?: int | int[]) => void;

    /**
     * Callback for urpc destroy.
     * @typedef { function }
     * @throws { BusinessError } 401 - Parameter error.
     * @throws { BusinessError } 10079100999 - Urpc stub not found.
     * @syscap SystemCapability.Collaboration.RemoteCommunication
     * @stagemodelonly
     * @since 5.0.1(13) dynamic
     * @since 6.1.1(24) static
     */
    type UrpcDestroy = () => void;

    /**
     * UrpcStub is a main object to send urpc requests.
     * @syscap SystemCapability.Collaboration.RemoteCommunication
     * @stagemodelonly
     * @since 5.0.1(13) dynamic
     * @since 6.1.1(24) static
     */
    class UrpcStub {
        /**
         * An unique id of UrpcStub.
         * @type { int }
         * @readonly
         * @syscap SystemCapability.Collaboration.RemoteCommunication
         * @stagemodelonly
         * @since 5.0.1(13) dynamic
         * @since 6.1.1(24) static
         */
        readonly id: int;
        /**
         * Send an urpc request and get urpc response.
         *
         * @param { string } funcName - An service method name.
         * @param { object } request - An urpc request.
         * @param { object } returnValue - An urpc response.
         * @param { CallingOption } [config] - Optional parameters {@link CallingOption}.
         * @returns { UrpcPromise } The promise returned by the callback.
         * @throws { BusinessError } 1007910001 - Urpc some error.
         * @throws { BusinessError } 1007910002 - Timeout was reached.
         * @throws { BusinessError } 1007910003 - Request is cancel.
         * @throws { BusinessError } 1007910004 - Urpc disconnect.
         * @throws { BusinessError } 1007910005 - Limit of request number.
         * @throws { BusinessError } 1007910006 - Limit of request size.
         * @throws { BusinessError } 1007910008 - Resume transmit error.
         * @throws { BusinessError } 10079100997 - Deserialize failed.
         * @throws { BusinessError } 10079100999 - Urpc stub not found.
         * @syscap SystemCapability.Collaboration.RemoteCommunication
         * @stagemodelonly
         * @since 6.1.1(24) static
         */
        call(funcName: string, request: object, returnValue: object, config?: CallingOption): UrpcPromise;
        /**
         * Cancel a request or cancel some requests or cancel all requests.
         *
         * @param { int | int[] } [callingId] - Request number {int | int[]}.
         * @throws { BusinessError } 1007910099 - Urpc stub not found.
         * @syscap SystemCapability.Collaboration.RemoteCommunication
         * @stagemodelonly
         * @since 6.1.1(24) static
         */
        cancel(callingId?: int | int[]): void;
        /**
         * Close a stub.
         *
         * @throws { BusinessError } 10079100999 - Urpc stub not found.
         * @syscap SystemCapability.Collaboration.RemoteCommunication
         * @stagemodelonly
         * @since 6.1.1(24) static
         */
        destroy(): void;
    }

    /**
     * Creates a stub.
     * @permission ohos.permission.INTERNET
     * @param { UrpcInitConfiguration } config - urpc configuration.
     * @param { string | string[] } funcList - urpc service method.
     * @returns { Promise<UrpcStub> } The promise returned by the function.
     * @throws { BusinessError } 401 - Parameter error.
     * @throws { BusinessError } 201 - Permission denied.
     * @throws { BusinessError } 10079100998 - Function name error.
     * @syscap SystemCapability.Collaboration.RemoteCommunication
     * @stagemodelonly
     * @since 5.0.1(13) dynamic
     * @since 6.1.1(24) static
     */
    function urpcStubCreate(config: UrpcInitConfiguration, funcList: string | string[]): Promise<UrpcStub>;
}

export default urpc;