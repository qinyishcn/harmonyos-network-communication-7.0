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

declare function requireInternal(s: string): object;

export namespace urpc {
    type FlowbufType =
        'UINT8' | 'UINT16' | 'UINT32' | 'UINT64' |
        'INT8' | 'INT16' | 'INT32' | 'INT64' |
        'BOOL' | 'FLOAT' | 'DOUBLE' | 'STRING' | 'BYTES' | 'MESSAGE' |
        'REPEATED_UINT8' | 'REPEATED_UINT16' | 'REPEATED_UINT32' | 'REPEATED_UINT64' |
        'REPEATED_INT8' | 'REPEATED_INT16' | 'REPEATED_INT32' | 'REPEATED_INT64' |
        'REPEATED_BOOL' | 'REPEATED_FLOAT' | 'REPEATED_DOUBLE' |
        'REPEATED_STRING' | 'REPEATED_BYTES' | 'REPEATED_MESSAGE' |
        'ARRAY_UINT8' | 'ARRAY_UINT16' | 'ARRAY_UINT32' | 'ARRAY_UINT64' |
        'ARRAY_INT8' | 'ARRAY_INT16' | 'ARRAY_INT32' | 'ARRAY_INT64' |
        'ARRAY_BOOL' | 'ARRAY_FLOAT' | 'ARRAY_DOUBLE';

    export interface FlowbufElement<T> {
        type: FlowbufType;
        value: T;
        name : string;
    }

    export interface FlowbufArrayElement<T> {
        type: FlowbufType;
        value: T[];
        length: number;
    }

    export type UrpcMode = 'client';

    export type UrpcProtocol = 'eat';

    export interface IpAndPort {
        ip: string;
        port: number;
    }

    export interface UrpcPromise {
        promise: Promise<object>;
        callingId: number;
    }

    export interface UrpcConnectConfiguration {
        node: IpAndPort;
        protocol?: UrpcProtocol;
        multiPath?: boolean;
        flags?: number;
        host?: string;
        /** CA path; TLS is on when set and file is readable, otherwise plain TCP. */
        caPath?: string;
    }

    export interface UrpcInitConfiguration {
        mode?: UrpcMode;
        connect: UrpcConnectConfiguration;
        timeout: number;
    }

    export interface CallingOption {
        priority: number;
    }

    interface NativeUrpc {
        hasPermission(): string;
        registerConstructor(classConstructor: Function, className: string): void;
        stubCreate(config: UrpcInitConfiguration, funcList: string[]): Promise<UrpcStub>;
        call(stubId: number, funcName: string, request: object, returnValue: object, config?: CallingOption): UrpcPromise;
        destroy(stubId: number): void;
        cancel(stubId: number, callingIds: number[]): void;
    }

    const nativeUrpc = <NativeUrpc>requireInternal('collaboration.urpc');

    export class UrpcStub {
        readonly id: number;

        constructor(id: number) {
            this.id = id;
        }

        call(funcName: string, request: object, returnValue: object, config?: CallingOption): UrpcPromise {
            if (!nativeUrpc.hasPermission()) {
                throw permissionDeniedError;
            }
            return nativeUrpc.call(this.id, funcName, request, returnValue, config);
        }

        cancel(callingId?: number | number[]) {
            if (!nativeUrpc.hasPermission()) {
                throw permissionDeniedError;
            }
            let callingIds: number[];
            if (typeof callingId !== 'undefined') {
                callingIds = typeof callingId === 'number' ? [callingId] : callingId;
                if (callingIds.length === 0) {
                    return;
                }
            } else {
                callingIds = [];
            }
            nativeUrpc.cancel(this.id, callingIds);
        }

        destroy() {
            if (!nativeUrpc.hasPermission()) {
                throw permissionDeniedError;
            }
            nativeUrpc.destroy(this.id);
        }
    }
    const permissionDeniedErrorCode = 201;
    const permissionDeniedError = { code: permissionDeniedErrorCode, data: 'Permission Denied' };
    export function urpcStubCreate(config: UrpcInitConfiguration, funcList: string | string[]): Promise<UrpcStub> {
        if (!nativeUrpc.hasPermission()) {
            throw permissionDeniedError;
        }
        let funcs = typeof funcList === 'string' ? [funcList] : funcList;
        return nativeUrpc.stubCreate(config, funcs);
    }

    nativeUrpc.registerConstructor(UrpcStub, UrpcStub.name);
}