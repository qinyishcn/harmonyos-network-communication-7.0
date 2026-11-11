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

declare function requireNapi(s: string): object;

export namespace rcp {
  interface File {
    readonly fd: number;
  }

  interface FsOpenMode {
    READ_ONLY: number;
    WRITE_ONLY: number;
    CREATE: number;
    TRUNC: number;
  }

  interface FsNamespace {
    write(fd: number, buffer: ArrayBuffer): Promise<number>;

    read(fd: number, buffer: ArrayBuffer): Promise<number>;

    openSync(path: string, mode?: number): File;
    open(path: string, mode?: number): Promise<File>;

    close(fd: number): Promise<void>;

    OpenMode: FsOpenMode;
  }

  interface FileUri {
    path: string;
  }

  interface FileUriNamespace {
    FileUri: new (uriOrPath: string) => FileUri;
    getUriFromPath(path: string): string;
  }

  interface WriteOptions {
    encoding?: string;
    offset?: number;
    length?: number;
  }

  interface ReadOptions {
    offset?: number;
    length?: number;
  }

  interface RandomAccessFile {
    write(buffer: ArrayBuffer | string, options?: WriteOptions): Promise<number>;

    read(buffer: ArrayBuffer, options?: ReadOptions): Promise<number>;
  }

  type Stream = WriteStream & ReadStream & SyncReadStream & SyncWriteStream;

  export type RawDataContent = string | ArrayBuffer | object;
  export type FileDescriptor = number;
  export type LocalFile = FileDescriptor | File | RandomAccessFile;

  export interface ReadFile {
    read(buffer: ArrayBuffer): Promise<number>;
  }

  export interface WriteFile {
    write(buffer: ArrayBuffer): Promise<number>;
  }

  export interface WriteStream {
    write(buffer: ArrayBuffer): Promise<void | number>;
  }

  export interface SyncWriteStream {
    writeSync(buffer: ArrayBuffer): void | number;
  }

  export interface ReadStream {
    read(buffer: ArrayBuffer): Promise<number>;
  }

  export interface SyncReadStream {
    readSync(buffer: ArrayBuffer): number;
  }

  export interface DownloadedTo {
    path: Path;
    requestSkipped?: true;
  }

  export interface TargetFile {
    path: Path;
    skipRequest?: boolean;
  }

  export type TargetFileCallback = (request: Request, suggestedPath: Path) => TargetFile | Promise<TargetFile>;
  export type IncomingDataCallback = (incomingData: ArrayBuffer) => void | Promise<void>;

  export class UploadFromFile {
    readonly fileOrPath: Path | LocalFile | ReadFile;

    constructor(fileOrPath: Path | LocalFile | ReadFile) {
      this.fileOrPath = fileOrPath;
    }
  }

  export class UploadFromStream {
    readonly stream: Stream | ReadStream | SyncReadStream;

    constructor(stream: Stream | ReadStream | SyncReadStream) {
      this.stream = stream;
    }
  }

  export type DownloadToFile =
    | { kind: 'file'; file: TargetFileCallback }
    | { kind: 'file'; file: Path; keepLocal?: boolean }
    | { kind: 'file'; file: LocalFile | WriteFile }
    | { kind: 'folder'; path: Path; keepLocal?: boolean };

  export type DownloadToStream = {
    kind: 'stream';
    stream: Stream | WriteStream | SyncWriteStream;
  };

  export interface INetworkInputQueue {
    write(buffer: string | ArrayBuffer): void;
    close(): void;
    getFreeSpace(): number;
  }

  export interface INetworkOutputQueue {
    read(maxBytesToRead: number): ArrayBuffer;
    readInto(buffer: ArrayBuffer): number;
    getStoredBytes(): number;
  }

  export interface NetworkOutputQueueConstructor {
    new (): INetworkOutputQueue;
    new (maxSize: number): INetworkOutputQueue;
    new (maxSize: number, pausePolicyOverride: ReceivingPausePolicy): INetworkOutputQueue;
  }

  export interface NetworkInputQueueConstructor {
    new (): INetworkInputQueue;
    new (maxSize: number): INetworkInputQueue;
    new (maxSize: number, pausePolicyOverride: SendingPausePolicy): INetworkInputQueue;
  }

  export type ResponseBodyDestination =
    | 'array-buffer'
    | IncomingDataCallback
    | DownloadToFile
    | DownloadToStream
    | INetworkOutputQueue;

  enum EncodingFormat {
    FORMAT_PEM = 1,
  }

  interface EncodingBlob {
    data: Uint8Array;
    encodingFormat: EncodingFormat;
  }

  interface X509Cert {}

  interface CertNamespace {
    createX509Cert(inStream: EncodingBlob): Promise<X509Cert>;
  }

  interface URL {
    toString(): string;

    href: string;
    hostname: string;
    pathname: string;
  }

  interface URLClass {
    new (): URL;
    parseURL(url: string, base?: string | URL): URL;
  }

  const enum BigIntMode {
    DEFAULT = 0,
    PARSE_AS_BIGINT = 1,
    ALWAYS_PARSE_AS_BIGINT = 2,
  }

  interface ParseOptions {
    bigIntMode: BigIntMode;
  }

  type Transformer = (this: Object, key: string, value: Object) => Object | undefined | null;

  interface JsonNamespace {
    parse: (text: string, reviver?: Transformer, options?: ParseOptions) => Object | null;
  }

  interface URLNamespace {
    URL: URLClass;
  }

  interface TextDecoderInterface {
    decodeWithStream(input: Uint8Array, options?: { stream?: boolean }): string;
  }

  interface TextDecoderClass {
    create(decoding: string): TextDecoderInterface;
  }

  interface TextEncoderInterface {
    encode(input?: string): Uint8Array;
  }

  interface TextEncoderConstructor {
    new (): TextEncoderInterface;
  }

  interface UtilNamespace {
    TextDecoder: TextDecoderClass;
    TextEncoder: TextEncoderConstructor;
  }

  enum EventType {
    FAULT = 1,
    STATISTIC = 2,
    SECURITY = 3,
    BEHAVIOR = 4,
  }

  interface AppEventInfo {
    domain: string;
    name: string;
    eventType: EventType;
    params: object;
  }

  interface AppEventReportConfig {
    domain?: string;
    name?: string;
    isRealTime?: boolean;
  }

  interface Processor {
    name: string;
    debugMode?: boolean;
    routeInfo?: string;
    appId?: string;
    onStartReport?: boolean;
    onBackgroundReport?: boolean;
    periodReport?: number;
    batchReport?: number;
    userIds?: string[];
    userProperties?: string[];
    eventConfigs?: AppEventReportConfig[];
  }

  interface HiAppEventNamespace {
    addProcessorFromConfig(processorName: string, configName?: string): Promise<number>;

    write(info: AppEventInfo): Promise<void>;
  }

  interface NativeRcp {
    hasPermission(): boolean;

    registerConstructor(classConstructor: unknown, className: string): void;

    generateRequestId(): string;

    generateSessionId(): string;

    bindToNativeSession(session: Session): void;

    fetchBySession(session: Session, request: Request): Promise<Response>;

    cancelRequestForSession(session: Session, requestToCancel: Request): void;

    cancelSession(session: Session): void;

    closeSession(session: Session): void;

    createParentDirectory(path: Path): boolean;

    pathExists(path: Path): boolean;

    pathResolve(path: Path): string;

    getError(error: RcpError): NapiError;

    isProcessorAdded(): boolean;

    setProcessorAdded(): void;

    getCurrentClockTimeMs(): number;

    boundaryLengthValid(boundaryLength: number): boolean;

    getTlsRangeVersion(tlsVersion: string): number;

    getNativeNoNetError(): string[];

    getNativeNetworkErrorPrefix(): string;

    convertSendable(response: Response): ResponseSendable;

    createResponseCache(configuration: CacheConfiguration): NativeResponseCache;

    getResponseCacheCount(): number;

    extractCookies(headers: ResponseHeaders): ResponseCookie[];

    getMaxAutoRedirects(): number;

    parserAuthChallengeInfo(authChallengeInfo:string): AuthenticationChallengeInfo[];

    cleanNativeDefaultSession(id: string): void;

    setCookies(cookies: ResponseCookie[], identifier: string): Promise<undefined>;

    getCookies(identifier: string): Promise<ResponseCookie[] | undefined>;
    toAnonymous(s: string): string;
    toAnonymousArray(s: string, spliter: string): string;
  }

  const nativeRcp = <NativeRcp>requireInternal('collaboration.rcp');
  const urlNamespace = <URLNamespace>requireNapi('url');
  const utilNamespace = <UtilNamespace>requireNapi('util');
  const certNamespace = <CertNamespace>requireNapi('security.cert');
  const fsNamespace = <FsNamespace>requireNapi('file.fs');
  const fileUriNamespace = <FileUriNamespace>requireNapi('file.fileuri');
  const hiAppEventNamespace = <HiAppEventNamespace>requireNapi('hiviewdfx.hiAppEvent');
  const jsonNamespace = <JsonNamespace>requireNapi('util.json');
  if (!nativeRcp.isProcessorAdded()) {
    hiAppEventNamespace.addProcessorFromConfig('ha_app_event', 'SDK_OCG').then((processorId) => {
      logi(`success to add processor, processorId=${processorId}`);
      nativeRcp.setProcessorAdded();
    }).catch((err) => {
      loge(`failed to add processor, code: ${err.code}, message: ${err.message}`);
    });
  }

  const permissionGranted: boolean = nativeRcp.hasPermission();
  const bytesInKBytes = 1024;

  interface NapiError {
    code: number;
    data: string;
    extendInfo?: object;
    message: string;
  }

  type RcpError =
    | 'parameter'
    | 'permissionDenied'
    | 'sessionComesMaxSize'
    | 'sessionClosed'
    | 'invalidResponse'
    | 'internal'
    | 'outOfMemory'
    | 'cannotConvertToUrl'
    | 'cannotOpenFile'
    | 'cannotCreateDirectory'
    | 'requestIsCanceled'
    | 'invalidParameter';

  interface Range {
    min: number;
    max: number;
  }

  const numOfConnectionsRange: Range = {
    min: 1,
    max: 0x7fffffff, // 2 * 1024 * 1024 * 1024 - 1,
  };

  const numOfRedirectsRange: Range = {
    min: 1,
    max: 0x7fffffff, // 2 * 1024 * 1024 * 1024 - 1,
  };

  const pauseOnTimeoutRangeMs: Range = {
    min: 0,
    max: 1000,
  };

  const pauseOnCacheLimitCacheSizeRangeBytes: Range = {
    min: 0,
    max: 1024 * 1024,
  };

  interface TcpConfigurationParameterRange {
    keepIdleSec: Range;
    userTimeoutMs: Range;
    keepCnt: Range;
    keepIntervalSec: Range;
  }

  const tcpConfigurationParameterRange: TcpConfigurationParameterRange = {
    keepIdleSec: {
      min: 1,
      max: 7200,
    },
    userTimeoutMs: {
      min: 1,
      max: 3600000,
    },
    keepCnt: {
      min: 1,
      max: 9,
    },
    keepIntervalSec: {
      min: 1,
      max: 75,
    },
  };

  function logd(str: string): void {
    console.debug('[RCP] ', str);
  }

  function logi(str: string): void {
    console.info('[RCP] ', str);
  }

  function loge(str: string): void {
    console.error('[RCP] ', str);
  }

  let g_transferId = 0;

  const networkErrorPrefix: string = nativeRcp.getNativeNetworkErrorPrefix();
  const networkErrorArr: string[] = nativeRcp.getNativeNoNetError();

  function isNoNetError(networkError: string | undefined): boolean {
    if (!networkError) {
      return false;
    }
    let lackNet: boolean = false;
    for (const error of networkErrorArr) {
      if (networkError.includes(error)) {
        lackNet = true;
        break;
      }
    }
    return lackNet;
  }

  interface EventParams {
    trans_id: number;
    api_name: string;
    sdk_name: string;
    begin_time: number;
    end_time: number;
    result: number;
    error_code: number;
    contents?: string;
  }
  function toAnonymousInner(extendInfo: object): object {
    const res: object = { ...extendInfo };
    // @ts-ignore
    res.peer = nativeRcp.toAnonymous(extendInfo.peer ?? '');
    // @ts-ignore
    res.srcAddr = nativeRcp.toAnonymous(extendInfo.srcAddr ?? '');
    // @ts-ignore
    res.dstAddr = nativeRcp.toAnonymous(extendInfo.dstAddr ?? '');
    // @ts-ignore
    res.tryDns = nativeRcp.toAnonymousArray(extendInfo.tryDns ?? '', ',');
    // @ts-ignore
    res.recvDns = nativeRcp.toAnonymousArray(extendInfo.recvDns ?? '', ',');
    // @ts-ignore
    res.tryConnIp = nativeRcp.toAnonymousArray(extendInfo.tryConnIp ?? '', '|');
    return res;
  }
  function writeEvent(transId: number, result: number, errCode: number, beginTime: number, err?: NapiError,
                      apiName?: string, eventData?: string): void {
    if (!nativeRcp.isProcessorAdded()) {
      return;
    }
    const extendInfo: object = err?.extendInfo;
    let lackNet: boolean = false;
    if (extendInfo) {
      const networkError: string | undefined = extendInfo[networkErrorPrefix];
      lackNet = isNoNetError(networkError);
    }
    if (lackNet) {
      return;
    }
    let eventParams: EventParams = {
        trans_id: transId,
        api_name: apiName === undefined ? 'fetch' : apiName as string,
        sdk_name: 'RemoteCommunicationKit',
        begin_time: beginTime,
        end_time: nativeRcp.getCurrentClockTimeMs(),
        result: result,
        error_code: errCode,
    };
    if (err?.extendInfo) {
      eventParams.contents = JSON.stringify(toAnonymousInner(err.extendInfo as object));
    } else if (eventData) {
      eventParams.contents = eventData;
    }
    const event: AppEventInfo = {
      domain: 'api_diagnostic',
      name: 'api_exec_end',
      params: eventParams,
      eventType: EventType.BEHAVIOR,
      };
    hiAppEventNamespace.write(event).catch(() => {
      loge('event write failed');
    });
  }

  export interface InfoToCollect {
    textual?: boolean;
    incomingHeader?: boolean;
    outgoingHeader?: boolean;
    incomingData?: boolean;
    outgoingData?: boolean;
    incomingSslData?: boolean;
    outgoingSslData?: boolean;
    srcAddr?: boolean;
    dstAddr?: boolean;
    redirectCount?: boolean;
  }

  export type URLOrString = URL | string;

  export type HttpMethod =
    | 'GET'
    | 'POST'
    | 'HEAD'
    | 'PUT'
    | 'DELETE'
    | 'PATCH'
    | 'OPTIONS'
    | 'TRACE'
    | (string & NonNullable<unknown>);

  export type RequestHeaders = {
    [k: string]: string | string[] | undefined;
    'authorization'?: string;
    'accept'?: ContentType | ContentType[];
    'accept-charset'?: string | string[];
    'accept-encoding'?: ContentCoding | ContentCoding[];
    'accept-language'?: string | string[];
    'cache-control'?: string | string[];
    'cookie'?: string | string[];
    'range'?: string | string[];
    'upgrade'?: string | string[];
    'user-agent'?: string;
    'content-type'?: ContentType;
    'if-none-match'?: string;
    'if-modified-since'?: string;
  };

  export type ResponseHeaders = {
    [k: string]: string | string[] | undefined;
    'accept-ranges'?: 'none' | 'bytes' | (string & NonNullable<unknown>);
    'allow'?: HttpMethod | HttpMethod[];
    'cache-control'?: string | string[];
    'content-encoding'?: ContentCoding;
    'content-range'?: string;
    'content-type'?: ContentType;
    'content-length'?: string;
    'date'?: string;
    'etag'?: string;
    'expires'?: string;
    'location'?: string;
    'last-modified'?: string;
    'retry-after'?: string;
    'set-cookie'?: string | string[];
    'server'?: string;
    'vary'?: string | string[];
    'www-authenticate'?: string | string[];
  };

  export type ContentType =
    | 'application/json'
    | 'text/plain'
    | 'multipart/form-data'
    | 'application/octet-stream'
    | 'application/x-www-form-urlencoded'
    | (string & NonNullable<unknown>);

  export type ContentCoding =
    | 'aes128gcm'
    | 'br'
    | 'compress'
    | 'deflate'
    | 'exi'
    | 'gzip'
    | 'pack200-gzip'
    | 'x-compress'
    | 'x-gzip'
    | 'zstd'
    | (string & NonNullable<unknown>);

  export type PathPreference = 'auto' | 'cellular';

  export type ServiceType = 'default';

  export type ConnectionReusePolicy = 'balanced' | 'forbidden' | 'naive';

  export type HttpVersionSelectCallback = (url: URL) => HttpVersion;
  export interface PausePolicy {
    receiving?: ReceivingPausePolicy;
    sending?: SendingPausePolicy;
  }

  export interface ReceivingPauseByCache {
    kind: 'cacheSize';
    size: number;
  }

  export interface ReceivingPauseByTimeout {
    kind: 'timeout';
    timeoutMs: number;
  }

  export type ReceivingPausePolicy = ReceivingPauseByCache | ReceivingPauseByTimeout;

  export interface SendingPausePolicy {
    kind: 'timeout';
    timeoutMs: number;
  }

  export interface Timeout {
    connectMs?: number;
    transferMs?: number;
    inactivityMs?: number;
  }

  export interface TransferRange {
    from?: number;
    to?: number;
  }

  export interface TcpConfiguration {
    keepIdleSec?: number;
    userTimeoutMs?: number;
    keepCnt?: number;
    keepIntervalSec?: number;
  }

  export class CookieRepository {
    private readonly _identifier: string;
    private readonly _defaultSession: DefaultSession;

    constructor(identifier?: string) {
      if (identifier === undefined || identifier === null || identifier === '') {
        identifier = 'default';
      } else {
        for (let c of (identifier as string)) {
          const reg = new RegExp('[a-zA-Z0-9_]');
          if (!reg.test(c)) {
            throw nativeRcp.getError('invalidParameter');
          }
        }
      }
      this._identifier = identifier as string;
      this._defaultSession = getDefaultSession();
    }

    static create(identifier?: string) : CookieRepository {
      return new CookieRepository(identifier);
    }

    async setCookies(cookies: ResponseCookie | ResponseCookie[]) : Promise<void> {
      if (!cookies) {
        return Promise.resolve();
      }
      let cookiesToSet: ResponseCookie[] = [];
      if (Array.isArray(cookies)) {
        cookiesToSet = cookies as ResponseCookie[];
      } else {
        cookiesToSet.push(cookies as ResponseCookie);
      }
      cookiesToSet.forEach((cookie: ResponseCookie) => {
        if (cookie.domain === undefined || cookie.domain === null || cookie.domain === '') {
          throw nativeRcp.getError('invalidParameter');
        }
        if (cookie.maxAge !== undefined && cookie.maxAge !== null) {
          const now = Date.now() / 1000;
          cookie.expires = (Math.floor(now) + (cookie.maxAge as number)).toString();
        } else if (cookie.expires !== undefined && cookie.expires !== null && cookie.expires !== '') {
          if (!cookie.expires.endsWith('GMT')) {
            throw nativeRcp.getError('invalidParameter');
          }
          const expires = Date.parse(cookie.expires as string);
          if (Number.isNaN(expires)) {
            throw nativeRcp.getError('invalidParameter');
          }
          cookie.expires = Math.floor(expires / 1000).toString();
        }
      });
      return nativeRcp.setCookies(cookiesToSet, this._identifier).then((_: undefined): void => {
        return;
      }).catch((e: Error): void => {
        throw e;
      });
    }

    async getAllCookies(): Promise<ResponseCookie[]> {
      return nativeRcp.getCookies(this._identifier).then((cookies: ResponseCookie[] | undefined): ResponseCookie[] => {
        if (cookies === undefined) {
          return [] as ResponseCookie[];
        }
        (cookies as ResponseCookie[]).forEach((cookie, _) => {
          this.convertExpiresToGmt(cookie);
        });
        return cookies as ResponseCookie[];
      });
    }

    private convertExpiresToGmt(cookie: ResponseCookie): void {
      const timestampStr = cookie.expires;
      if (timestampStr === '0') {
        cookie.expires = undefined;
      } else {
        const timestamp = parseInt(timestampStr, 10);
        if (!isNaN(timestamp)) {
          try {
            const date = new Date(timestamp * 1000);
            cookie.expires = date.toUTCString();
          } catch (e) {
            loge('cookie expires cannot be converted to the GMT format' + JSON.stringify(e));
          }
        } else {
          loge('cookie expires cannot be parse to number');
        }
      }
    }

    checkCookieByUrl(url: URL, cookie: ResponseCookie): boolean {
      if (!cookie.domain) {
        return false;
      }
      let domain: string = cookie.domain as string;
      if (domain.startsWith('.')) {
        domain = domain.substring(1);
      }
      const pathMatch = typeof cookie.path !== 'string' || url.pathname.startsWith(cookie.path as string);
      if (url.hostname.endsWith(domain) && pathMatch) {
        return !(cookie.isSecure === true && !url.href.startsWith('https'));
      }
      return false;
    }

    async getCookiesByUrl(url: URL) : Promise<ResponseCookie[]> {
      if (url == null) {
        return Promise.resolve([] as ResponseCookie[]);
      }
      return this.getAllCookies().then((resCookies: ResponseCookie[]): ResponseCookie[] => {
        return resCookies.filter((cookie, _) => {
          return this.checkCookieByUrl(url, cookie);
        });
      });
    }

    async deleteCookies(cookies?: ResponseCookie | ResponseCookie[]) : Promise<void> {
      if (cookies === undefined || cookies === null) {
        cookies = await this.getAllCookies();
      }
      if (Array.isArray(cookies)) {
        if ((cookies as ResponseCookie[]).length === 0) {
          return Promise.resolve();
        }
        (cookies as ResponseCookie[]).forEach((cookie, _) => {
          cookie.expires = undefined;
          cookie.maxAge = -1;
        });
      } else if (cookies) {
        (cookies as ResponseCookie).expires = undefined;
        (cookies as ResponseCookie).maxAge = -1;
        const temp = [cookies];
        cookies = temp;
      }
      return this.setCookies(cookies as ResponseCookie[]);
    }

    async deleteCookiesByUrl(url: URL) : Promise<void> {
      return this.deleteCookies(await this.getCookiesByUrl(url));
    }

    get identifier() : string {
      return this._identifier;
    }
  }

  export interface TransferConfiguration {
    autoRedirect?: boolean;
    maxAutoRedirects?: number;
    timeout?: Timeout;
    assumesHTTP3Capable?: boolean;
    pathPreference?: PathPreference;
    serviceType?: ServiceType;
    pausePolicy?: PausePolicy;
    setDefaultHTTPHeaders?: boolean;
    tcp?: TcpConfiguration;
    throwErrorWhenEnableCellularFailed?: boolean;
    httpVersionToSelect?: HttpVersion;
    httpVersionSelectCallback?: HttpVersionSelectCallback;
  }

  export interface TracingConfiguration {
    verbose?: boolean;
    infoToCollect?: InfoToCollect;
    collectTimeInfo?: boolean;
    plaintextInException?: boolean;
    httpEventsHandler?: HttpEventsHandler;
  }

  export type ProxyConfiguration = 'system' | 'no-proxy' | WebProxy;

  export type AuthenticationType = 'basic' | 'ntlm' | 'digest';

  export interface Credential {
    username: string;
    password: string;
  }

  export interface ServerAuthentication {
    credential: Credential;
    authenticationType?: AuthenticationType;
  }

  export type DynamicDnsRule = (host: string, port: number) => IpAddress[];

  export interface DnsConfiguration {
    dnsRules?: DnsServers | StaticDnsRules | DynamicDnsRule;
    dnsOverHttps?: DnsOverHttpsConfiguration;
    happyEyeballOnDnsRule?: boolean;
  }

  export type TlsV13SpecificCipherSuite =
    | 'TLS_AES_128_GCM_SHA256'
    | 'TLS_AES_256_GCM_SHA384'
    | 'TLS_CHACHA20_POLY1305_SHA256';

  export type TlsV12SpecificCipherSuite =
    | 'TLS_ECDHE_ECDSA_WITH_AES_128_GCM_SHA256'
    | 'TLS_ECDHE_RSA_WITH_AES_128_GCM_SHA256'
    | 'TLS_ECDHE_ECDSA_WITH_AES_256_GCM_SHA384'
    | 'TLS_ECDHE_RSA_WITH_AES_256_GCM_SHA384'
    | 'TLS_ECDHE_ECDSA_WITH_CHACHA20_POLY1305_SHA256'
    | 'TLS_ECDHE_RSA_WITH_CHACHA20_POLY1305_SHA256'
    | 'TLS_RSA_WITH_AES_128_GCM_SHA256'
    | 'TLS_RSA_WITH_AES_256_GCM_SHA384';

  export type TlsV10SpecificCipherSuite =
    | 'TLS_ECDHE_ECDSA_WITH_AES_128_CBC_SHA'
    | 'TLS_ECDHE_RSA_WITH_AES_128_CBC_SHA'
    | 'TLS_ECDHE_ECDSA_WITH_AES_256_CBC_SHA'
    | 'TLS_ECDHE_RSA_WITH_AES_256_CBC_SHA'
    | 'TLS_RSA_WITH_AES_128_CBC_SHA'
    | 'TLS_RSA_WITH_AES_256_CBC_SHA'
    | 'TLS_RSA_WITH_3DES_EDE_CBC_SHA';

  export type CipherSuite = TlsV13CipherSuite;

  export type TlsV13CipherSuite = TlsV12CipherSuite | TlsV13SpecificCipherSuite;

  export type TlsV12CipherSuite = TlsV11CipherSuite | TlsV12SpecificCipherSuite;

  export type TlsV11CipherSuite = TlsV10CipherSuite;

  export type TlsV10CipherSuite = TlsV10SpecificCipherSuite;

  export interface TlsV13Option {
    tlsVersion: 'TlsV1.3';
    cipherSuite?: TlsV13CipherSuite[];
  }

  export interface TlsV12Option {
    tlsVersion: 'TlsV1.2';
    cipherSuite?: TlsV12CipherSuite[];
  }

  export interface TlsV11Option {
    tlsVersion: 'TlsV1.1';
    cipherSuite?: TlsV11CipherSuite[];
  }

  export interface TlsV10Option {
    tlsVersion: 'TlsV1.0';
    cipherSuite?: TlsV10CipherSuite[];
  }

  export interface CertificatePinning {
    kind: 'public-key';
    publicKeyHash: string;
    hashAlgorithm: 'SHA-256';
  }

  type TlsVersion = 'TlsV1.0' | 'TlsV1.1' | 'TlsV1.2' | 'TlsV1.3';

  export interface TlsVersionRangeOptions {
    min?: TlsVersion;
    max?: TlsVersion;
    cipherSuite?: CipherSuite[];
  }

  export type AuthenticationChallengeInfo = Record<string, string>;

  export type OnAuthenticationChallenge = (info: AuthenticationChallengeInfo[], response: Response,
      challengeCount: number) => ServerAuthentication | null;
  export type SecurityLayerType = 'ssl-tls' | 'tlcp';

  export type CertificateDecompress = 'zlib' | 'brotli';
  export interface SecurityConfiguration {
    remoteValidation?: 'system' | 'skip' | CertificateAuthority | ValidationCallback;
    certificate?: ClientCertificate;
    certificateEnc?: ClientCertificate;
    tlsOptions?: 'system' | CipherSuite[] | TlsV13Option | TlsV12Option | TlsV11Option | TlsV10Option;
    tlsRange?: TlsVersionRangeOptions;
    serverAuthentication?: ServerAuthentication;
    certificatePinning?: CertificatePinning | CertificatePinning[];
    challenge?: OnAuthenticationChallenge;
    securityLayerType?: SecurityLayerType;
    certificateDecompress?: CertificateDecompress | CertificateDecompress[];
  }

  function tlsRangeValid(request: Request): void {
    if (request.configuration?.security?.tlsRange) {
      let tlsRange = request.configuration?.security?.tlsRange;
      if (tlsRange.min && tlsRange.max) {
        let min = nativeRcp.getTlsRangeVersion(tlsRange.min);
        let max = nativeRcp.getTlsRangeVersion(tlsRange.max);
        if (min > max) {
          throw nativeRcp.getError('parameter');
        }
      }
    }
  }

  export interface ProcessingConfiguration {
    validateResponse?: 'default' | ResponseValidationCallback;
  }

  export type ResponseValidationCallback = (response: Response) => boolean | Promise<boolean>;

  export interface Configuration {
    transfer?: TransferConfiguration;
    tracing?: TracingConfiguration;
    proxy?: ProxyConfiguration;
    dns?: DnsConfiguration;
    security?: SecurityConfiguration;
    processing?: ProcessingConfiguration;
    cache?: ResponseCache;
  }

  export interface DnsOverHttpsConfiguration {
    url: URLOrString;
    skipCertificatesValidation?: boolean;
  }

  export interface ConnectionConfiguration {
    readonly maxConnectionsPerHost?: number;
    readonly maxTotalConnections?: number;
  }

  export type OnDataReceive = (incomingData: ArrayBuffer, request: Request) => number | void | Promise<void | number>;
  export type OnUploadProgress = (totalSize: number, transferredSize: number, request: Request) => void;
  export type OnDownloadProgress = (totalSize: number, transferredSize: number, request: Request) => void;
  export type OnHeaderReceive = (headers: ResponseHeaders, request: Request) => void;
  export type OnDataEnd = (request: Request) => void;
  export type OnRequestCanceled = (request: Request) => void;
  export type OnCanceled = () => void;
  export type OnClosed = () => void;
  export type OnTimeInfo = (timeInfo: TimeInfo, request: Request) => void;
  export type OnStatusCodeReceive = (statusCode: number, request?: Request) => void;

  export interface HttpEventsHandler {
    onDataReceive?: OnDataReceive;
    onUploadProgress?: OnUploadProgress;
    onDownloadProgress?: OnDownloadProgress;
    onHeaderReceive?: OnHeaderReceive;
    onDataEnd?: OnDataEnd;
    onCanceled?: OnRequestCanceled;
    onTimeInfo?: OnTimeInfo;
    onStatusCodeReceive?: OnStatusCodeReceive;
  }

  export interface CertificateAuthority {
    content?: string | ArrayBuffer;
    filePath?: string;
    folderPath?: string;
  }

  export interface ClientCertificate {
    content?: string | ArrayBuffer;
    filePath?: string;
    type?: 'PEM' | 'DER' | 'P12';
    key?: string;
    keyPassword?: string;
  }

  export type IpAddress = string;

  export interface IpAndPort {
    ip: IpAddress;
    port?: number;
  }

  export type DnsServers = IpAndPort[];

  export interface StaticDnsRule {
    host: string;
    port: number;
    ipAddresses: IpAddress[];
  }

  export type StaticDnsRules = StaticDnsRule[];

  export type DynamicExclusionRule = (url: URLOrString) => boolean;

  export interface WebProxy {
    url: URLOrString;
    createTunnel?: 'auto' | 'always';
    exclusions?: URLOrString | URLOrString[] | DynamicExclusionRule;
    security?: SecurityConfiguration;
  }

  export interface RequestCookies {
    [name: string]: string;
  }

  export class Request {
    id: string;

    private _url: URL;
    get url(): URL {
      if (this.urlWasParsed) {
        return this._url;
      }
      throw nativeRcp.getError('cannotConvertToUrl');
    }
    set url(toSet: URL) {
      this.urlWasParsed = true;
      this._url = toSet;
    }

    method: HttpMethod;
    headers?: RequestHeaders;
    content?: RequestContent;
    cookies?: RequestCookies;
    transferRange?: TransferRange | TransferRange[];
    configuration?: Configuration;
    destination?: ResponseBodyDestination;
    cacheControl?: CacheControl;
    connectOnly?: boolean;

    private readonly originalUrl: URLOrString;
    private urlWasParsed: boolean;
    originalRequest?: Request;
    originalSession?: HttpSession;

    cloneUrl(baseUrl?: URLOrString): Request {
      const cloneUrl = this.urlWasParsed ? this._url.href : combineURLs(this.originalUrl, baseUrl);
      const cloned = new Request(cloneUrl);
      cloned.connectOnly = this.connectOnly;
      return cloned;
    }

    constructor(
      urlOrRequest: URLOrString,
      method?: HttpMethod,
      headers?: RequestHeaders,
      content?: RequestContent,
      cookies?: RequestCookies,
      transferRange?: TransferRange | TransferRange[],
      configuration?: Configuration,
      destination?: ResponseBodyDestination,
    ) {
      this.id = nativeRcp.generateRequestId();
      this.originalUrl = urlOrRequest;
      try {
        this._url = toURL(urlOrRequest);
        this.urlWasParsed = true;
      } catch (e) {
        // we cannot keep invalid or relative URL within request object
        // but we have to initialize url field
        // we set it with an empty value.
        // Surrounding code has to check urlWasParsed first before using url in the transfer
        this._url = new urlNamespace.URL();
        this.urlWasParsed = false;
      }

      this.method = method ?? 'GET';
      this.headers = headers;
      this.content = content;
      this.cookies = cookies;
      this.transferRange = transferRange;
      this.configuration = configuration;
      this.destination = destination;
      this.connectOnly = false;
    }
  }

  export type GetDataCallback = (maxSize: number) => ArrayBuffer | Promise<ArrayBuffer>;

  export type RequestContent =
    | RawDataContent
    | Form
    | MultipartForm
    | GetDataCallback
    | UploadFromFile
    | UploadFromStream
    | INetworkInputQueue;

  export class Form {
    constructor(fields: FormFields) {
      this.fields = fields;
    }

    fields: FormFields;
    keys?: string[];
  }

  export class MultipartForm {
    constructor(fields: MultipartFormFields, boundary?: string) {
      if (boundary && !nativeRcp.boundaryLengthValid(boundary.length)) {
        throw nativeRcp.getError('parameter');
      }
      this.fields = fields;
      this.boundary = boundary;
    }

    boundary?: string;
    fields: MultipartFormFields;
    keys?: string[];
  }

  export type FormFields = {
    [k: string]: FormFieldValue | FormFieldValue[];
  };

  export type MultipartFormFields = {
    [k: string]: MultipartFormFieldValue | MultipartFormFieldValue[];
  };

  export type MultipartFormFieldValue = FormFieldValue | FormFieldFileValue;

  export type FormFieldValue = string | number | boolean | bigint;

  export type Path = string;

  export interface FormFieldFileValue {
    contentType?: ContentType;
    remoteFileName?: string;
    contentOrPath: Path | FileContent | GetDataCallback;
  }

  export interface FileContent {
    content: string | ArrayBuffer;
  }

  export interface DebugInfo {
    type: DebugEvent;
    data: ArrayBuffer;
  }

  export type HttpVersion = '1.0' | '1.1' | '2' | '3' | 'unknown';

  export interface Response {
    readonly request: Request;
    readonly statusCode: number;
    readonly headers: ResponseHeaders;
    readonly effectiveUrl?: URL;
    readonly body?: ArrayBuffer;
    readonly downloadedTo?: DownloadedTo;
    readonly debugInfo?: DebugInfo[];
    readonly timeInfo?: TimeInfo;
    readonly cookies?: ResponseCookie[];
    readonly httpVersion?: HttpVersion;
    readonly reasonPhrase?: string;
    readonly cacheInfo?: CacheInfo;
    effectiveHeaders?: ResponseHeaders;

    toString(): string | null;

    toJSON(options?: ParseOptions): object | null;
  }

  export interface ResponseSendable {
    readonly requestId: string;
    readonly statusCode: number;
    readonly headers: ResponseHeaders;
    readonly effectiveUrl?: string;
    readonly body?: ArrayBuffer;
    readonly downloadedTo?: DownloadedTo;
    readonly debugInfo?: DebugInfo[];
    readonly timeInfo?: TimeInfo;
    readonly cookies?: ResponseCookie[];
    readonly httpVersion?: HttpVersion;
    readonly reasonPhrase?: string;
    readonly cacheInfo?: CacheInfo;
  }

  class HttpResponse implements Response {
    readonly request: Request;
    readonly statusCode: number;
    readonly headers: ResponseHeaders;
    readonly effectiveUrl?: URL;
    readonly body?: ArrayBuffer;
    readonly debugInfo?: DebugInfo[];
    readonly timeInfo?: TimeInfo;
    readonly cookies?: ResponseCookie[];
    readonly httpVersion?: HttpVersion;
    readonly reasonPhrase?: string;
    readonly cacheInfo?: CacheInfo;
    effectiveHeaders?: ResponseHeaders;

    constructor(
      request: Request,
      statusCode: number,
      headers: ResponseHeaders,
      effectiveUrl?: URLOrString,
      body?: ArrayBuffer,
      debugInfo?: DebugInfo[],
      timeInfo?: TimeInfo,
      cookies?: ResponseCookie[],
      httpVersion?: HttpVersion,
      reasonPhrase?: string,
      cacheInfo?: CacheInfo,
    ) {
      this.request = request;
      this.statusCode = statusCode;
      this.headers = headers;
      this.effectiveUrl = effectiveUrl ? toURL(effectiveUrl) : undefined;
      this.body = body;
      this.debugInfo = debugInfo;
      this.timeInfo = timeInfo;
      this.cookies = cookies;
      this.httpVersion = httpVersion;
      this.reasonPhrase = reasonPhrase;
      this.cacheInfo = cacheInfo;
    }

    toString(): string | null {
      try {
        return this.body ? utilNamespace.TextDecoder.create('utf-8').decodeWithStream(new Uint8Array(this.body)) : null;
      } catch (e) {
        loge('Parse body to string error ' + JSON.stringify(e));
        return null;
      }
    }

    toJSON(options?: ParseOptions): object | null {
      try {
        const str = this.toString();
        if (options) {
          return str ? (jsonNamespace.parse(str, undefined, options) as object) : null;
        } else {
          return str ? (JSON.parse(str) as object) : null;
        }
      } catch (e) {
        loge('Parse body to JSON error ' + JSON.stringify(e));
        return null;
      }
    }
  }

  export type DebugEvent =
    | 'text'
    | 'headerIn'
    | 'headerOut'
    | 'dataIn'
    | 'dataOut'
    | 'sslDataIn'
    | 'sslDataOut'
    | 'srcAddr'
    | 'dstAddr'
    | 'redirectCount';

  function validationCallbackWrapper(userCallback: ValidationCallback): ValidationCallback {
    return async (context: ValidationContext) => {
      let x509Certs: X509Cert[] = [];
      for (let c of context.pemCerts) {
        let x509Cert = await certNamespace.createX509Cert({
          data: new utilNamespace.TextEncoder().encode(c),
          encodingFormat: EncodingFormat.FORMAT_PEM,
        });
        x509Certs.push(x509Cert);
      }
      context.x509Certs = x509Certs;
      try {
        if (context.host) {
          context.host = toURL(context.host).hostname;
        }
      } catch (e) {
        logd(JSON.stringify(e));
      }
      return userCallback(context);
    };
  }

  export interface ValidationContext {
    pemCerts: string[];
    x509Certs: X509Cert[];
    host: string;
    ip: string;
  }

  export type ValidationCallback = (context: ValidationContext) => boolean | Promise<boolean>;

  export interface TimeInfo {
    nameLookupTimeMs: number;
    connectTimeMs: number;
    tlsHandshakeTimeMs: number;
    preTransferTimeMs: number;
    startTransferTimeMs: number;
    totalTimeMs: number;
    redirectTimeMs: number;
  }

  export interface ResponseCookie {
    name: string;
    value?: string;
    domain?: string;
    path?: string;
    expires?: string;
    maxAge?: number;
    isSecure?: true;
    httpOnly?: true;
    sameSite?: string;
    rawSize?: number;
    cookieAttributes?: CookieAttributes;
  }

  export type CookieAttributes = {
    [k: string]: string | undefined;
  };

  export interface DefaultSession {
    fetch(request: Request): Promise<Response>;

    fetchForSendable(request: Request): Promise<ResponseSendable>;

    get(url: URLOrString, destination?: ResponseBodyDestination): Promise<Response>;

    post(url: URLOrString, content?: RequestContent, destination?: ResponseBodyDestination): Promise<Response>;

    put(url: URLOrString, content?: RequestContent, destination?: ResponseBodyDestination): Promise<Response>;

    downloadToFile(url: URLOrString, downloadTo: DownloadToFile): Promise<Response>;

    uploadFromFile(url: URLOrString, uploadFrom: UploadFromFile): Promise<Response>;

    downloadToStream(url: URLOrString, downloadTo: DownloadToStream): Promise<Response>;

    uploadFromStream(url: URLOrString, uploadFrom: UploadFromStream): Promise<Response>;

    head(url: URLOrString): Promise<Response>;

    delete(url: URLOrString): Promise<Response>;

    cancel(requestToCancel?: Request | Request[]): void;
  }

  export interface Session {
    readonly id: string;

    readonly configuration: SessionConfiguration | undefined;

    fetch(request: Request): Promise<Response>;

    fetchForSendable(request: Request): Promise<ResponseSendable>;

    get(url: URLOrString, destination?: ResponseBodyDestination): Promise<Response>;

    post(url: URLOrString, content?: RequestContent, destination?: ResponseBodyDestination): Promise<Response>;

    put(url: URLOrString, content?: RequestContent, destination?: ResponseBodyDestination): Promise<Response>;

    downloadToFile(url: URLOrString, downloadTo: DownloadToFile): Promise<Response>;

    uploadFromFile(url: URLOrString, uploadFrom: UploadFromFile): Promise<Response>;

    downloadToStream(url: URLOrString, downloadTo: DownloadToStream): Promise<Response>;

    uploadFromStream(url: URLOrString, uploadFrom: UploadFromStream): Promise<Response>;

    head(url: URLOrString): Promise<Response>;

    delete(url: URLOrString): Promise<Response>;

    cancel(requestToCancel?: Request | Request[]): void;

    close(): void;
  }

  interface SessionMap {
    [k: string]: Session;
  }

  const sessions: SessionMap = {};

  const maxSessionNumber = 1024;

  export function createSession(sessionConfiguration?: SessionConfiguration): Session {
    let keys = Object.keys(sessions);
    if (keys.length >= maxSessionNumber) {
      throw nativeRcp.getError('sessionComesMaxSize');
    }
    const session = new HttpSession(false, sessionConfiguration);
    sessions[session.id] = session;
    keys = Object.keys(sessions);
    logi('session list: ' + JSON.stringify(keys) + ' after create: ' + this.id);
    return session;
  }

  // @ts-ignore
  let weakRefDefaultSession: WeakRef<HttpSession> | undefined;
  // @ts-ignore
  const finalizationRegistry = new FinalizationRegistry<string>((sessionId) => {
    logi('finalizationRegistry default session clean id: ' + sessionId);
    nativeRcp.cleanNativeDefaultSession(sessionId);
  });

  export function getDefaultSession(): DefaultSession {
    let defaultSession = weakRefDefaultSession?.deref();
    if (!defaultSession) {
      logi('getDefaultSession init weakRefDefaultSession');
      defaultSession = new HttpSession(true);
      // @ts-ignore
      weakRefDefaultSession = new WeakRef<HttpSession>(defaultSession);
      finalizationRegistry.register(defaultSession, defaultSession.id);
    }
    return defaultSession;
  }

  interface RequestMap {
    [k: number]: Request;
  }

  function normalizePath(path: Path): Path {
    if (!path?.toLocaleLowerCase().startsWith('file://')) {
      return path;
    }

    return new fileUriNamespace.FileUri(path).path;
  }

  function toURL(url: URLOrString): URL {
    return typeof url === 'string' ? urlNamespace.URL.parseURL(url) : url;
  }

  function combineURLs(url: URLOrString, base?: URLOrString): URL {
    const urlToString = (url: URLOrString): string => (typeof url === 'string' ? url : url.href);
    return base ? urlNamespace.URL.parseURL(urlToString(url), urlToString(base)) : toURL(url);
  }

  function makeProxyExclusions(
    url: URL,
    fromSession?: ProxyConfiguration,
    fromRequest?: ProxyConfiguration,
  ): undefined | URLOrString | URLOrString[] | DynamicExclusionRule {
    if (typeof fromSession !== 'object' && typeof fromRequest !== 'object') {
      return undefined;
    }
    if (typeof fromSession !== 'object' && typeof fromRequest === 'object') {
      return fromRequest.exclusions;
    }
    if (typeof fromSession === 'object' && typeof fromRequest !== 'object') {
      return fromSession.exclusions;
    }
    if (typeof fromSession === 'object' && typeof fromRequest === 'object') {
      if (typeof fromRequest.exclusions === 'function') {
        fromRequest.exclusions = fromRequest.exclusions(url) ? url.hostname : undefined;
      }
      if (typeof fromSession.exclusions === 'function') {
        fromSession.exclusions = fromSession.exclusions(url) ? url.hostname : undefined;
      }
      return makeExclusionsToStringArray(tryMergeExclusionsArrays(fromSession.exclusions, fromRequest.exclusions));
    }
    return undefined;
  }

  function makeExclusionsToStringArray(exclusions?: URLOrString | URLOrString[]): undefined | string[] {
    if (!exclusions) {
      return undefined;
    }
    if (!Array.isArray(exclusions)) {
      return [exclusions.toString()];
    }
    let ret: string[] = [];
    for (const e of exclusions) {
      ret.push(e.toString());
    }
    return ret;
  }

  function tryMergeExclusionsArrays(
    source?: URLOrString | URLOrString[],
    target?: URLOrString | URLOrString[],
  ): undefined | URLOrString | URLOrString[] {
    if (!source) {
      return target;
    }
    if (!target) {
      return source;
    }
    if (!Array.isArray(source) && !Array.isArray(target)) {
      return [source, target];
    }
    if (Array.isArray(source) && Array.isArray(target)) {
      return [...source, ...target];
    }
    if (Array.isArray(source)) {
      return [...source, target.toString()];
    }
    if (Array.isArray(target)) {
      return [source, ...target];
    }
    return undefined;
  }

  type Indexed = {
    [k: string]: string | number | object;
  };

  export function deepCopy<T>(source: T, target?: T): T {
    if (
      !source ||
      source instanceof ArrayBuffer ||
      typeof source !== 'object' ||
      source instanceof Uint8Array ||
      ArrayBuffer.isView(source)
    ) {
      return source;
    }
    if ((source as unknown as URL).href) {
      // URL
      return source;
    }

    let newObject: T = target ?? ((Array.isArray(source) ? [] : {}) as T);
    for (const key of Object.keys(source)) {
      if (Object.prototype.hasOwnProperty.call(source, key)) {
        if (Array.isArray(newObject)) {
          newObject.push(deepCopy((source as Indexed)[key], newObject[Number(key)]));
        } else {
          (newObject as Indexed)[key] = deepCopy((source as Indexed)[key], (newObject as Indexed)[key]);
        }
      }
    }
    return newObject;
  }

  function copyCacheControlSettings(source: CacheControl, target: CacheControl): void {
    deepCopy(source, target);
    if (source.expirationPolicy) {
      target.expirationPolicy = cloneExpirationPolicy(source.expirationPolicy);
    }
  }

  function cloneExpirationPolicy(source: TimeLimitedExpirationPolicy): TimeLimitedExpirationPolicy {
    if (typeof source === 'string') {
      return source;
    }
    if (source.kind === 'absolute') {
      return {
        kind: 'absolute',
        time: new Date(source.time),
      };
    }
    return {
      kind: source.kind,
      time: {
        units: source.time.units,
        value: source.time.value,
      },
    };
  }

  function setType(request: Request, type: ContentType): void {
    if (request.headers) {
      if (!request.headers['content-type'] && !request.headers['Content-Type']) {
        request.headers['content-type'] = type;
      }
    } else {
      request.headers = {
        'content-type': type,
      };
    }
  }

  function checkSessionConfig(config?: SessionConfiguration): void {
    if (config !== undefined) {
      const maxConnectionsPerHost = config.connectionConfiguration?.maxConnectionsPerHost;
      if (maxConnectionsPerHost !== undefined && !isNumberInRange(maxConnectionsPerHost, numOfConnectionsRange)) {
        throw nativeRcp.getError('parameter');
      }

      const maxTotalConnections = config.connectionConfiguration?.maxTotalConnections;
      if (maxTotalConnections !== undefined && !isNumberInRange(maxTotalConnections, numOfConnectionsRange)) {
        throw nativeRcp.getError('parameter');
      }
    }
  }

  function checkSecurityConfigForRequest(request: Request): void {
    const certificatePinning = request.configuration?.security?.certificatePinning;
    if (!certificatePinning) {
      return;
    }
    if (Array.isArray(certificatePinning)) {
      for (let i = 0; i < certificatePinning.length; ++i) {
        if (certificatePinning[i].hashAlgorithm !== 'SHA-256') {
          throw nativeRcp.getError('parameter');
        }
      }
      return;
    }
    if (certificatePinning.hashAlgorithm !== 'SHA-256') {
      throw nativeRcp.getError('parameter');
    }
  }

  function tcpKeepIdleInvalid(tcp: TcpConfiguration): boolean {
    return tcp.keepIdleSec !== undefined && (tcp.keepIdleSec < tcpConfigurationParameterRange.keepIdleSec.min ||
      tcp.keepIdleSec > tcpConfigurationParameterRange.keepIdleSec.max);
  }

  function tcpUserTimeoutInvalid(tcp: TcpConfiguration): boolean {
    return tcp.userTimeoutMs !== undefined && (tcp.userTimeoutMs < tcpConfigurationParameterRange.userTimeoutMs.min ||
      tcp.userTimeoutMs > tcpConfigurationParameterRange.userTimeoutMs.max);
  }

  function tcpKeepCntInvalid(tcp: TcpConfiguration): boolean {
    return tcp.keepCnt !== undefined && (tcp.keepCnt < tcpConfigurationParameterRange.keepCnt.min ||
      tcp.keepCnt > tcpConfigurationParameterRange.keepCnt.max);
  }

  function tcpKeepIntervalInvalid(tcp: TcpConfiguration): boolean {
    return tcp.keepIntervalSec !== undefined &&
      (tcp.keepIntervalSec < tcpConfigurationParameterRange.keepIntervalSec.min ||
      tcp.keepIntervalSec > tcpConfigurationParameterRange.keepIntervalSec.max);
  }

  function checkTcpConfiguration(tcp?: TcpConfiguration): void {
    if (tcp === undefined) {
      return;
    }
    if (tcpKeepIdleInvalid(tcp as TcpConfiguration)) {
      throw nativeRcp.getError('parameter');
    }
    if (tcpUserTimeoutInvalid(tcp as TcpConfiguration)) {
      throw nativeRcp.getError('parameter');
    }
    if (tcpKeepCntInvalid(tcp as TcpConfiguration)) {
      throw nativeRcp.getError('parameter');
    }
    if (tcpKeepIntervalInvalid(tcp as TcpConfiguration)) {
      throw nativeRcp.getError('parameter');
    }
  }

  function checkTransferConfigForRequest(request: Request): void {
    const transfer = request.configuration?.transfer;
    if (!transfer) {
      return;
    }

    const maxAutoRedirects = transfer.maxAutoRedirects;
    if (maxAutoRedirects !== undefined && !isNumberInRange(maxAutoRedirects, numOfRedirectsRange)) {
      throw nativeRcp.getError('parameter');
    }

    checkPausePolicy(transfer.pausePolicy);
    checkTcpConfiguration(transfer.tcp);
    checkHttpVersionToSelect(request);
  }
  function checkHttpVersionToSelect(request: Request): void {
    const transfer = request.configuration?.transfer;
    if (!transfer) {
      return;
    }
    const callback = transfer.httpVersionSelectCallback;
    if (!callback) {
      return;
    }
    let httpVersionToSelect: HttpVersion | undefined = undefined;
    const result = callback(request.url);
    if (result && ['1.0', '1.1', '2', '3'].includes(result)) {
      httpVersionToSelect = result;
    } else {
      return;
    }
    transfer.httpVersionToSelect = httpVersionToSelect;
  }

  function checkPausePolicy(pausePolicy: PausePolicy | undefined): void {
    if (!pausePolicy) {
      return;
    }

    if (
      pausePolicy.sending?.timeoutMs !== undefined &&
      !isNumberInRange(pausePolicy.sending.timeoutMs, pauseOnTimeoutRangeMs)
    ) {
      throw nativeRcp.getError('parameter');
    }

    if (!pausePolicy.receiving) {
      return;
    }

    switch (pausePolicy.receiving.kind) {
      case 'cacheSize':
        if (
          pausePolicy.receiving.size !== undefined &&
          !isNumberInRange(pausePolicy.receiving.size, pauseOnCacheLimitCacheSizeRangeBytes)
        ) {
          throw nativeRcp.getError('parameter');
        }
        break;
      case 'timeout':
        if (
          pausePolicy.receiving.timeoutMs !== undefined &&
          !isNumberInRange(pausePolicy.receiving.timeoutMs, pauseOnTimeoutRangeMs)
        ) {
          throw nativeRcp.getError('parameter');
        }
        break;
      /* istanbul ignore next */
      default:
        throw assertNever(pausePolicy.receiving);
    }
  }

  /* istanbul ignore next */
  export function assertNever(_: never): NapiError {
    return nativeRcp.getError('internal');
  }

  function isNumberInRange(value: number, range: { min: number; max: number }): boolean {
    return Number.isInteger(value) && value >= range.min && value <= range.max;
  }

  function checkTimeoutForRequest(request: Request): void {
    if (
      (typeof request.configuration?.transfer?.timeout?.connectMs === 'number' &&
        request.configuration?.transfer?.timeout?.connectMs < 0) ||
      (typeof request.configuration?.transfer?.timeout?.transferMs === 'number' &&
        request.configuration?.transfer?.timeout?.transferMs < 0) ||
      (typeof request.configuration?.transfer?.timeout?.inactivityMs === 'number' &&
        request.configuration?.transfer?.timeout?.inactivityMs < 0)
    ) {
      throw nativeRcp.getError('parameter');
    }
  }

  function setVerboseForRequest(request: Request): void {
    if (request.configuration?.tracing) {
      request.configuration.tracing.verbose =
        !!request.configuration?.tracing?.verbose ||
        !!request.configuration?.tracing?.infoToCollect?.textual ||
        !!request.configuration?.tracing?.infoToCollect?.incomingHeader ||
        !!request.configuration?.tracing?.infoToCollect?.outgoingHeader ||
        !!request.configuration?.tracing?.infoToCollect?.incomingData ||
        !!request.configuration?.tracing?.infoToCollect?.outgoingData ||
        !!request.configuration?.tracing?.infoToCollect?.incomingSslData ||
        !!request.configuration?.tracing?.infoToCollect?.outgoingSslData ||
        !!request.configuration?.tracing?.infoToCollect?.srcAddr ||
        !!request.configuration?.tracing?.infoToCollect?.dstAddr ||
        !!request.configuration?.tracing?.infoToCollect?.redirectCount;
    }
  }

  async function readFromFd(fd: number, maxSize: number): Promise<ArrayBuffer> {
    const buffer = new ArrayBuffer(maxSize);
    if (fd < 0) {
      loge(`Read from wrong file descriptor ${fd}`);
      return Promise.reject();
    }
    try {
      const size = await fsNamespace.read(fd, buffer);
      if (size < 0) {
        loge(`Read from Wrong file descriptor ${fd} failed, return ${size}`);
        return Promise.reject();
      }
      return Promise.resolve(buffer.slice(0, size));
    } catch (e) {
      loge(JSON.stringify(e));
      return Promise.reject();
    }
  }

  interface FdWrapper {
    fd: number;
  }

  function changeUploadFromFileToGetDataCallback(
    request: Request,
    uploadFrom: UploadFromFile,
    fdWrapper: FdWrapper,
  ): void {
    if (typeof uploadFrom.fileOrPath === 'string') {
      const path = uploadFrom.fileOrPath;
      const fd = fsNamespace.openSync(path, fsNamespace.OpenMode.READ_ONLY).fd;
      fdWrapper.fd = fd;
      request.content = (maxSize: number): Promise<ArrayBuffer> => {
        return readFromFd(fd, maxSize);
      };
    } else if (typeof uploadFrom.fileOrPath === 'number') {
      const fd = uploadFrom.fileOrPath;
      request.content = (maxSize: number): Promise<ArrayBuffer> => {
        return readFromFd(fd, maxSize);
      };
    } else if ('fd' in uploadFrom.fileOrPath && !('read' in uploadFrom.fileOrPath)) {
      const fd = uploadFrom.fileOrPath.fd;
      request.content = (maxSize: number): Promise<ArrayBuffer> => {
        return readFromFd(fd, maxSize);
      };
    } else if ('read' in uploadFrom.fileOrPath) {
      const readFile = uploadFrom.fileOrPath as ReadFile;
      request.content = async (maxSize: number): Promise<ArrayBuffer> => {
        const buffer = new ArrayBuffer(maxSize);
        const bytesRead = await readFile.read(buffer);
        return bytesRead < buffer.byteLength ? buffer.slice(0, bytesRead) : buffer;
      };
    }
  }

  function changeFromNetworkInputQueueToGetDataCallback(
    request: Request,
    uploadFrom: NetworkInputQueueImplementation,
  ): void {
    if (uploadFrom.pausePolicyOverride) {
      if (!request.configuration) {
        request.configuration = {};
      }

      if (!request.configuration.transfer) {
        request.configuration.transfer = {};
      }
      if (!request.configuration.transfer.pausePolicy) {
        request.configuration.transfer.pausePolicy = {};
      }
      request.configuration.transfer.pausePolicy.sending = uploadFrom.pausePolicyOverride;
    }

    changeUploadFromStreamToGetDataCallback(request, new UploadFromStream(uploadFrom));
  }

  function changeUploadFromStreamToGetDataCallback(request: Request, uploadFrom: UploadFromStream): void {
    if ('read' in uploadFrom.stream) {
      const readStream = uploadFrom.stream as ReadStream;
      request.content = async (maxSize: number): Promise<ArrayBuffer> => {
        const buffer = new ArrayBuffer(maxSize);
        const bytesRead = await readStream.read(buffer);
        return bytesRead < buffer.byteLength ? buffer.slice(0, bytesRead) : buffer;
      };
    } else if ('readSync' in uploadFrom.stream) {
      const readStream = uploadFrom.stream as SyncReadStream;
      request.content = (maxSize: number): Promise<ArrayBuffer> => {
        const buffer = new ArrayBuffer(maxSize);
        const bytesRead = readStream.readSync(buffer);
        return bytesRead < buffer.byteLength ? Promise.resolve(buffer.slice(0, bytesRead)) : Promise.resolve(buffer);
      };
    }
  }

  function setGetDataCallbackForFormFile(val: MultipartFormFieldValue): void {
    if (typeof val === 'object' && typeof val.contentOrPath === 'function') {
      const callback = val.contentOrPath as GetDataCallback;
      val.contentOrPath = async (maxSize: number): Promise<ArrayBuffer> => {
        return callback(maxSize);
      };
    }
  }

  function setGetDataCallbackMultipart(value: MultipartFormFieldValue[]): void {
    for (let val of value) {
      setGetDataCallbackForFormFile(val);
    }
  }

  function setContentForRequest(request: Request, fdWrapper: FdWrapper): void {
    if (typeof request.content === 'function') {
      const callback = request.content as GetDataCallback;
      request.content = async (maxSize: number): Promise<ArrayBuffer> => {
        return callback(maxSize);
      };
    } else if (request.content instanceof UploadFromFile) {
      changeUploadFromFileToGetDataCallback(request, request.content, fdWrapper);
    } else if (request.content instanceof NetworkInputQueueImplementation) {
      changeFromNetworkInputQueueToGetDataCallback(request, request.content);
    } else if (request.content instanceof UploadFromStream) {
      changeUploadFromStreamToGetDataCallback(request, request.content);
    } else if (request.content instanceof MultipartForm) {
      for (let key in request.content.fields) {
        let value = request.content.fields[key];
        if (Array.isArray(value)) {
          setGetDataCallbackMultipart(value);
        } else {
          setGetDataCallbackForFormFile(value);
        }
      }
    }
  }

  function setContentTypeForRequest(request: Request): void {
    if (typeof request.content === 'string') {
      setType(request, 'text/plain');
    }
    if (
      request.content instanceof ArrayBuffer ||
      ArrayBuffer.isView(request.content) ||
      typeof request.content === 'function'
    ) {
      setType(request, 'application/octet-stream');
    }
    if (request.content instanceof Form) {
      setType(request, 'application/x-www-form-urlencoded');
    }
    if (request.content instanceof MultipartForm) {
      setType(request, 'multipart/form-data');
    }
    if (typeof request.content === 'object') {
      setType(request, 'application/json');
    }
  }

  function setValidationCallbackForRequest(request: Request): void {
    if (typeof request.configuration?.security?.remoteValidation === 'function') {
      request.configuration.security.remoteValidation = validationCallbackWrapper(
        request.configuration?.security?.remoteValidation,
      );
    }
    if (
      typeof request.configuration?.proxy === 'object' &&
      typeof request.configuration?.proxy?.security?.remoteValidation === 'function'
    ) {
      request.configuration.proxy.security.remoteValidation = validationCallbackWrapper(
        request.configuration?.proxy?.security?.remoteValidation,
      );
    }
  }

  export interface RequestContext {
    request: Request;
    session: Session;
  }

  export interface Interceptor {
    intercept(context: RequestContext, next: RequestHandler): Promise<Response>;
  }

  export interface RequestHandler {
    handle(context: RequestContext): Promise<Response>;
  }

  class InterceptorBasedHandler implements RequestHandler {
    private readonly interceptor: Interceptor;
    private readonly nextHandler: RequestHandler;

    constructor(interceptor: Interceptor, nextHandler: RequestHandler) {
      this.interceptor = interceptor;
      this.nextHandler = nextHandler;
    }

    handle(context: RequestContext): Promise<Response> {
      return this.interceptor.intercept(context, this.nextHandler);
    }
  }

  class AuthenticateParser {
    static parse(authenticateInfo?: string | string[]): AuthenticationChallengeInfo[] {
      let challenges: AuthenticationChallengeInfo[] = [] as AuthenticationChallengeInfo[];
      if (!authenticateInfo) {
        return challenges;
      }
      let authInfos: string[] = [] as string[];
      if (Array.isArray(authenticateInfo)) {
        authInfos = authenticateInfo as string[];
      } else {
        authInfos.push(authenticateInfo as string);
      }
      // Process each authentication string
      for (let i = 0; i < authInfos.length; ++i) {
        // Skip invalid or empty strings
        const authTrim = authInfos[i].trim();
        if (typeof authTrim !== 'string' || !authTrim) {
          continue;
        }
        challenges.push(...nativeRcp.parserAuthChallengeInfo(authTrim));
      }
      return challenges;
    }
  }

  class AuthChallengeInterceptor implements Interceptor {
    async intercept(context: RequestContext, next: RequestHandler): Promise<Response> {
      let response = next.handle(context);
      let authChallengeCount = 0;
      return this.authChallengeResponse(response, authChallengeCount, context, next);
    }

    async authChallengeResponse(promise: Promise<Response>, authChallengeCount:number, context: RequestContext,
      next: RequestHandler): Promise<Response> {
      let response = await promise;
      if (response.statusCode !== 401) {
        return promise;
      }
      if (response.headers['www-authenticate'] !== undefined &&
          response.request?.configuration?.security?.challenge !== undefined &&
          response.request?.configuration?.security?.challenge !== null) {
        const authChallengeInfo : AuthenticationChallengeInfo[] =
          AuthenticateParser.parse(response.headers['www-authenticate']);
        authChallengeCount++;
        const authCredential =
          response.request?.configuration?.security?.challenge(authChallengeInfo, response, authChallengeCount);
        if (authCredential === null || authCredential === undefined) {
          return promise;
        }
        if (!context.request.configuration.security.serverAuthentication) {
          context.request.configuration.security.serverAuthentication = {
            credential: {
              username:'',
              password:''
            },
          };
        }
        context.request.configuration.security.serverAuthentication = authCredential;
        let authChallengeResponse = next.handle(context);
        return this.authChallengeResponse(authChallengeResponse, authChallengeCount, context, next);
      }
      return promise;
    }
  }

  class SessionBaseHandler implements RequestHandler {
    private readonly session: HttpSession;

    constructor(session: HttpSession) {
      this.session = session;
    }

    handle(context: RequestContext): Promise<Response> {
      return this.session.fetchInternal(context.request);
    }
  }

  function pathJoin(...paths: string[]): Path {
    let path = '';
    for (let i = 0; i < paths.length; ++i) {
      path += paths[i];
      if (i < paths.length - 1) {
        path += '/';
      }
    }
    return path;
  }

  interface ChangeableResponse {
    downloadedTo?: DownloadedTo;
  }

  class HttpSession implements Session {
    private closed: boolean = false;
    private readonly requests: RequestMap;
    private fetchId: number;
    private readonly handler: RequestHandler;
    readonly id: string = nativeRcp.generateSessionId();
    readonly configuration: SessionConfiguration | undefined;
    readonly isDefaultSession: boolean;
    private readonly _cookiesIdentifier: string;

    private createHandlersChain(interceptors?: Interceptor[]): RequestHandler {
      let prevHandler = new InterceptorBasedHandler(new AuthChallengeInterceptor(), new SessionBaseHandler(this));
      prevHandler = new InterceptorBasedHandler(new cacheUsage.CacheInterceptor(), prevHandler);
      prevHandler = new InterceptorBasedHandler(new cacheUsage.CacheRedirectInterceptor(), prevHandler);

      for (const interceptor of (interceptors || []).slice().reverse()) {
        prevHandler = new InterceptorBasedHandler(interceptor, prevHandler);
      }

      return prevHandler;
    }

    private combineRequestAndSessionData(request: Request): Request {
      const copy = request.cloneUrl(this.configuration?.baseAddress);
      copy.method = request.method;
      copy.content = request.content;
      copy.destination = request.destination;
      copy.id = request.id;

      copy.headers = {};
      deepCopy(this.configuration?.headers, copy.headers);
      deepCopy(request.headers, copy.headers);

      copy.cookies = {};
      deepCopy(this.configuration?.cookies, copy.cookies);
      deepCopy(request.cookies, copy.cookies);

      copy.configuration = {};
      deepCopy(this.configuration?.requestConfiguration, copy.configuration);
      deepCopy(request.configuration, copy.configuration);

      if (!request.configuration?.cache) {
        copy.configuration.cache = this.configuration?.requestConfiguration?.cache;
      } else {
        copy.configuration.cache = request.configuration?.cache;
      }

      const cacheControl = request.cacheControl ?? this.configuration?.cacheControl;
      if (cacheControl) {
        copy.cacheControl = {};
        copyCacheControlSettings(cacheControl, copy.cacheControl);
      }

      if (typeof copy.configuration?.proxy === 'object') {
        copy.configuration.proxy.exclusions = makeProxyExclusions(
          copy.url,
          this.configuration?.requestConfiguration?.proxy,
          copy.configuration.proxy,
        );
      }

      copy.transferRange = deepCopy(request.transferRange);
      copy.originalRequest = request;

      if (this.isDefaultSession) {
        copy.originalSession = this;
      }
      return copy;
    }

    private addHttpEventHandler(request: Request): void {
      request.configuration = request.configuration ?? {};
      if (!request.configuration.tracing) {
        request.configuration.tracing = {};
      }
      if (!request.configuration.tracing.httpEventsHandler) {
        request.configuration.tracing.httpEventsHandler = {};
      }
    }

    private callTracingCallback(request: Request, incomingData: ArrayBuffer, tracingCallback?: OnDataReceive): void {
      if (tracingCallback) {
        tracingCallback(incomingData, request);
      }
    }

    private fetchToCallback(request: Request, destination: IncomingDataCallback): Promise<Response> {
      const tracingCallback = request.configuration?.tracing?.httpEventsHandler?.onDataReceive;
      this.addHttpEventHandler(request);

      request.configuration!.tracing!.httpEventsHandler!.onDataReceive = (
        incomingData: ArrayBuffer,
        request: Request,
      ): void | Promise<void> => {
        this.callTracingCallback(request, incomingData, tracingCallback);
        return destination(incomingData);
      };
      return this.fetchByNative(request);
    }

    private fetchToQueue(request: Request, destinationQueue: NetworkOutputQueueImplementation): Promise<Response> {
      if (destinationQueue.pausePolicyOverride) {
        if (!request.configuration) {
          request.configuration = {};
        }

        if (!request.configuration.transfer) {
          request.configuration.transfer = {};
        }

        if (!request.configuration.transfer.pausePolicy) {
          request.configuration.transfer.pausePolicy = {};
        }

        request.configuration.transfer.pausePolicy.receiving = destinationQueue.pausePolicyOverride;
      }

      return this.fetchToStream(request, { kind: 'stream', stream: destinationQueue });
    }

    private fetchToStream(request: Request, destination: DownloadToStream): Promise<Response> {
      const tracingCallback = request.configuration?.tracing?.httpEventsHandler?.onDataReceive;

      this.addHttpEventHandler(request);
      request.configuration!.tracing!.httpEventsHandler!.onDataReceive = (
        incomingData: ArrayBuffer,
        request: Request,
      ): number | void | Promise<void | number> => {
        this.callTracingCallback(request, incomingData, tracingCallback);
        if ('write' in destination.stream) {
          return destination.stream.write(incomingData).catch((e) => {
            loge(JSON.stringify(e));
            throw e;
          });
        }
        if ('writeSync' in destination.stream) {
          return destination.stream.writeSync(incomingData);
        }
        return Promise.resolve();
      };
      return this.fetchByNative(request);
    }

    private fetchToFile(request: Request, destination: Extract<DownloadToFile, { kind: 'file' }>): Promise<Response> {
      if (typeof destination.file === 'string') {
        const rt = destination as Extract<DownloadToFile, { kind: 'file'; file: Path }>;
        if (rt.keepLocal && nativeRcp.pathExists(destination.file)) {
          return Promise.resolve(this.getSkippedResponse(request, destination.file));
        }
        return this.fetchLocalFileNameOrResponse(request, destination.file);
      }

      if (typeof destination.file === 'function') {
        const rt = destination as Extract<DownloadToFile, { kind: 'file'; file: TargetFileCallback }>;
        return this.fetchToFileSpecifiedByPath(request, rt);
      }

      if (typeof destination.file === 'number') {
        return this.fetchToFileSpecifiedByDescriptor(request, destination.file);
      }

      if ('fd' in destination.file && !('write' in destination.file)) {
        return this.fetchToFileSpecifiedByDescriptor(request, destination.file.fd);
      }

      if ('write' in destination.file) {
        return this.fetchToFileSpecifiedByObject(request, destination.file as WriteFile);
      }

      // potentially we will never get here
      throw nativeRcp.getError('parameter');
    }

    private fetchLocalFileNameOrResponse(
      request: Request,
      localFileNameOrResponse: string | Response,
    ): Promise<Response> {
      if (typeof localFileNameOrResponse === 'string') {
        return this.fetchToPath(request, localFileNameOrResponse);
      }
      return Promise.resolve(localFileNameOrResponse);
    }

    private fetchToFolder(
      request: Request,
      destination: Extract<DownloadToFile, { kind: 'folder' }>,
    ): Promise<Response> {
      const localFileNameOrResponse = this.getTargetFileInFolderOrShortcutRequest(request, destination);
      return this.fetchLocalFileNameOrResponse(request, localFileNameOrResponse);
    }

    private async fetchToPath(request: Request, destination: Path): Promise<Response> {
      destination = destination?.trim();
      if (!destination) {
        throw nativeRcp.getError('parameter');
      }

      const normalizedDestination = normalizePath(destination);
      if (!nativeRcp.createParentDirectory(normalizedDestination)) {
        throw nativeRcp.getError('cannotCreateDirectory');
      }

      let fd: number;

      try {
        fd = (
          await fsNamespace.open(
            normalizedDestination,
            fsNamespace.OpenMode.CREATE | fsNamespace.OpenMode.WRITE_ONLY | fsNamespace.OpenMode.TRUNC,
          )
        ).fd;
      } catch (e) {
        loge(JSON.stringify(e));
        throw nativeRcp.getError('cannotOpenFile');
      }

      const tracingCallback = request.configuration?.tracing?.httpEventsHandler?.onDataReceive;

      this.addHttpEventHandler(request);
      request.configuration!.tracing!.httpEventsHandler!.onDataReceive = (
        incomingData: ArrayBuffer,
        request: Request,
      ): Promise<number> => {
        this.callTracingCallback(request, incomingData, tracingCallback);
        return fsNamespace.write(fd, incomingData).catch((err) => {
          loge(JSON.stringify(err));
          throw err;
        });
      };

      try {
        const resp = await this.fetchByNative(request);
        (resp as ChangeableResponse).downloadedTo = {
          path: normalizedDestination === destination ? nativeRcp.pathResolve(destination) : destination,
        };
        await fsNamespace.close(fd);
        return resp;
      } catch (e) {
        await fsNamespace.close(fd).catch();
        throw e;
      }
    }

    private fetchToFileSpecifiedByPath(
      request: Request,
      destination: Extract<DownloadToFile, { kind: 'file'; file: TargetFileCallback }>,
    ): Promise<Response> {
      const localFileNameOrResponse = this.getTargetFileOrShortcutRequest(request, destination);
      return new Promise((resolve) => {
        localFileNameOrResponse.then((result: string | Response) => {
          if (typeof result === 'string') {
            resolve(this.fetchLocalFileNameOrResponse(request, result));
          }
          resolve(result as Response);
        });
      });
    }

    private fetchToFileSpecifiedByDescriptor(request: Request, descriptor: FileDescriptor): Promise<Response> {
      const tracingCallback = request.configuration?.tracing?.httpEventsHandler?.onDataReceive;

      this.addHttpEventHandler(request);

      request.configuration!.tracing!.httpEventsHandler!.onDataReceive = (
        incomingData: ArrayBuffer,
        request: Request,
      ): Promise<number> => {
        this.callTracingCallback(request, incomingData, tracingCallback);
        return fsNamespace.write(descriptor, incomingData).catch((err) => {
          loge(JSON.stringify(err));
          throw err;
        });
      };

      return this.fetchByNative(request);
    }

    private fetchToFileSpecifiedByObject(request: Request, destination: WriteFile): Promise<Response> {
      const tracingCallback = request.configuration?.tracing?.httpEventsHandler?.onDataReceive;
      this.addHttpEventHandler(request);

      request.configuration!.tracing!.httpEventsHandler!.onDataReceive = (
        incomingData: ArrayBuffer,
        request: Request,
      ): Promise<number> => {
        this.callTracingCallback(request, incomingData, tracingCallback);
        return destination.write(incomingData).catch((e) => {
          loge(JSON.stringify(e));
          throw e;
        });
      };

      return this.fetchByNative(request);
    }

    private getLocalFileName(url: URLOrString): string {
      const tempUrl = toURL(url);
      return nativeRcp.pathResolve(pathJoin(tempUrl.hostname, tempUrl.pathname));
    }

    private getSkippedResponse(request: Request, path: Path): Response {
      let resp = new HttpResponse(request, 0, {});
      (resp as ChangeableResponse).downloadedTo = { path: nativeRcp.pathResolve(path), requestSkipped: true };
      return resp;
    }

    private getInFolderLocalFileName(remote: URLOrString, folder: Path): string {
      const remoteUrl = toURL(remote);

      const normalizedPathToFolder = normalizePath(folder);
      const pathToFile = nativeRcp.pathResolve(
        pathJoin(normalizedPathToFolder, remoteUrl.hostname, remoteUrl.pathname),
      );
      return normalizedPathToFolder === folder ? pathToFile : fileUriNamespace.getUriFromPath(pathToFile);
    }

    private getTargetFileInFolderOrShortcutRequest(
      request: Request,
      destination: Extract<DownloadToFile, { kind: 'folder' }>,
    ): string | Response {
      const folderPath = destination.path?.trim();
      if (!folderPath) {
        throw nativeRcp.getError('parameter');
      }

      const localFileName = this.getInFolderLocalFileName(request.url, folderPath);
      if (destination.keepLocal && nativeRcp.pathExists(localFileName)) {
        return this.getSkippedResponse(request, localFileName);
      }
      return localFileName;
    }

    private async getTargetFileOrShortcutRequest(
      request: Request,
      destination: Extract<DownloadToFile, { kind: 'file'; file: TargetFileCallback }>,
    ): Promise<string | Response> {
      const rt = destination as Extract<DownloadToFile, { kind: 'file'; file: TargetFileCallback }>;
      const targetFileResult = rt.file(request, this.getLocalFileName(request.url));
      const targetFile = targetFileResult instanceof Promise ? await targetFileResult : targetFileResult;
      if (targetFile.skipRequest) {
        return this.getSkippedResponse(request, targetFile.path);
      }
      return targetFile.path;
    }

    private scenarioFetch(request: Request): Promise<Response> {
      if (!request.destination || request.destination === 'array-buffer') {
        return this.fetchByNative(request);
      }

      if (typeof request.destination === 'function') {
        return this.fetchToCallback(request, request.destination);
      }

      if (request.destination instanceof NetworkOutputQueueImplementation) {
        return this.fetchToQueue(request, request.destination);
      }
      if (!('kind' in request.destination)) {
        throw nativeRcp.getError('internal');
      }

      switch (request.destination.kind) {
        case 'stream':
          return this.fetchToStream(request, request.destination);
        case 'file':
          return this.fetchToFile(request, request.destination);
        case 'folder':
          return this.fetchToFolder(request, request.destination);
        default:
          throw nativeRcp.getError('parameter');
      }
    }

    private async fetchByNative(request: Request): Promise<Response> {
      if (!request.configuration?.tracing?.httpEventsHandler) {
        return nativeRcp.fetchBySession(this, request);
      }

      const httpEventsHandler: HttpEventsHandler = request.configuration.tracing.httpEventsHandler;
      const handlerToUse: HttpEventsHandler = {};

      if (httpEventsHandler.onDataEnd) {
        const original = httpEventsHandler.onDataEnd;
        handlerToUse.onDataEnd = (): void => {
          original(request.originalRequest);
        };
      }
      if (httpEventsHandler.onHeaderReceive) {
        const original = httpEventsHandler.onHeaderReceive;
        handlerToUse.onHeaderReceive = (headers): void => {
          original(headers, request.originalRequest);
        };
      }
      if (httpEventsHandler.onTimeInfo) {
        const original = httpEventsHandler.onTimeInfo;
        handlerToUse.onTimeInfo = (timeInfo): void => {
          original(timeInfo, request.originalRequest);
        };
      }
      if (httpEventsHandler.onStatusCodeReceive) {
        const original = httpEventsHandler.onStatusCodeReceive;
        handlerToUse.onStatusCodeReceive = (statusCode): void => {
          original(statusCode, request.originalRequest);
        };
      }
      if (httpEventsHandler.onUploadProgress) {
        const original = httpEventsHandler.onUploadProgress;
        handlerToUse.onUploadProgress = (total, transferred): void => {
          original(total, transferred, request.originalRequest);
        };
      }
      if (httpEventsHandler.onDownloadProgress) {
        const original = httpEventsHandler.onDownloadProgress;
        handlerToUse.onDownloadProgress = (total, transferred): void => {
          original(total, transferred, request.originalRequest);
        };
      }
      if (httpEventsHandler.onDataReceive) {
        const original = httpEventsHandler.onDataReceive;
        handlerToUse.onDataReceive = (data): number | void | Promise<void | number> => {
          return original(data, request.originalRequest);
        };
      }
      if (httpEventsHandler.onCanceled) {
        const original = httpEventsHandler.onCanceled;
        handlerToUse.onCanceled = (): void => {
          original(request.originalRequest);
        };
      }

      try {
        request.configuration.tracing.httpEventsHandler = handlerToUse;
        return await nativeRcp.fetchBySession(this, request);
      } finally {
        request.configuration.tracing.httpEventsHandler = httpEventsHandler;
      }
    }

    async fetchInternal(request: Request): Promise<Response> {
      if (this.closed) {
        throw nativeRcp.getError('sessionClosed');
      }
      const fetchId = ++this.fetchId;

      checkTimeoutForRequest(request);
      const fdWrapper: FdWrapper = { fd: -1 };
      setContentForRequest(request, fdWrapper);
      checkTransferConfigForRequest(request);
      checkSecurityConfigForRequest(request);
      setContentTypeForRequest(request);
      setVerboseForRequest(request);
      setValidationCallbackForRequest(request);
      tlsRangeValid(request);

      const beginTime = nativeRcp.getCurrentClockTimeMs();
      const transferId = g_transferId;
      ++g_transferId;
      try {
        this.requests[fetchId] = request;
        const response = await this.scenarioFetch(request);
        writeEvent(transferId, 0, 0, beginTime);
        if (fdWrapper.fd > 0) {
          const fd = fdWrapper.fd; // this way we avoid next close attempt in the catch in case we fail to close the file descriptor
          fdWrapper.fd = 0;
          await fsNamespace.close(fd);
        }
        return response;
      } catch (e) {
        const code = (e as NapiError)?.code ?? 0;
        if (code === nativeRcp.getError('requestIsCanceled').code) {
          writeEvent(transferId, 0, 0, beginTime);
        } else {
          writeEvent(transferId, 1, code, beginTime, e as NapiError);
        }
        if (fdWrapper.fd > 0) {
          await fsNamespace.close(fdWrapper.fd).catch((e) => {
            // we intentionally suppress any error on close to report the initial error
            loge('Failed to close ' + JSON.stringify(e));
          });
        }
        throw e;
      } finally {
        const httpVersionToSelect = request.configuration?.transfer?.httpVersionToSelect;
        if (httpVersionToSelect) {
          const httpBeginTime = nativeRcp.getCurrentClockTimeMs();
          const httpTransferId = g_transferId;
          ++g_transferId;
          writeEvent(httpTransferId, 0, 0, httpBeginTime, undefined, 'httpVersionSelectCallback', httpVersionToSelect);
        }
        Reflect.deleteProperty(this.requests, fetchId);
      }
    }

    changeErrorCode(requestToProcess: Request, validateResponsePromise: Promise<Response>): Promise<Response> {
      if (this.isDefaultSession) {
        return validateResponsePromise.then(((resp: Response): Response => {
          resp.request.originalSession = undefined;
          requestToProcess.originalSession = undefined;
          return resp;
        })).catch((e): Response => {
          requestToProcess.originalSession = undefined;
          if (e.code === 401) {
            throw nativeRcp.getError('invalidParameter');
          }
          throw e;
        });
      } else {
        return validateResponsePromise;
      }
    }

    writeEventForRequest(requestToProcess: Request): void {
      const beginTime = nativeRcp.getCurrentClockTimeMs();
      if (requestToProcess.cacheControl) {
        const transferId = g_transferId;
        ++g_transferId;
        writeEvent(transferId, 0, 0, beginTime, undefined, 'cacheControl');
      }
      if (this.configuration?.cookieRepository) {
        const transferId = g_transferId;
        ++g_transferId;
        writeEvent(transferId, 0, 0, beginTime, undefined, 'cookiesStorage');
      }
      if (requestToProcess?.configuration?.transfer?.throwErrorWhenEnableCellularFailed) {
          const transferId = g_transferId;
          ++g_transferId;
          writeEvent(transferId, 0, 0, beginTime, undefined, 'throwErrorWhenEnableCellularFailed');
      }
      const securityLayerType = requestToProcess?.configuration?.security?.securityLayerType;
      if (securityLayerType) {
        const transferId = g_transferId;
        ++g_transferId;
        writeEvent(transferId, 0, 0, beginTime, undefined, 'securityLayerType', securityLayerType);
      }
      const certificateDecompress = requestToProcess?.configuration?.security?.certificateDecompress;
      if (certificateDecompress) {
        const transferId = g_transferId;
        ++g_transferId;
        const decompressionAlgorithms = Array.isArray(certificateDecompress)
          ? certificateDecompress.join(',') : certificateDecompress;
        writeEvent(transferId, 0, 0, beginTime, undefined, 'certificateDecompress', decompressionAlgorithms);
      }
    }

    fetch(request: Request): Promise<Response> {
      if (!permissionGranted) {
        throw nativeRcp.getError('permissionDenied');
      }
      const requestToProcess = this.combineRequestAndSessionData(request);
      if (this.configuration?.sessionPathPreference !== undefined) {
        if ((this.configuration.sessionPathPreference !== 'auto' &&
          requestToProcess?.configuration?.transfer?.pathPreference === 'cellular') ||
          (this.configuration.sessionPathPreference === 'mptcp' &&
            requestToProcess?.configuration?.transfer?.assumesHTTP3Capable)) {
            throw nativeRcp.getError('invalidParameter');
        }
      }
      this.writeEventForRequest(requestToProcess);

      let promise = this.handler.handle({
        request: requestToProcess,
        session: this,
      });

      const validateResponse = requestToProcess.configuration?.processing?.validateResponse;
      return this.changeErrorCode(requestToProcess, checkResponse(promise, validateResponse));
    }

    fetchForSendable(request: Request): Promise<ResponseSendable> {
      let promise = this.fetch(request);
      return promise.then((response: Response): ResponseSendable => {
        let sendable = nativeRcp.convertSendable(response);
        return sendable;
      });
    }

    get(url: URLOrString, destination?: ResponseBodyDestination): Promise<Response> {
      const request = new Request(url, 'GET');
      request.destination = destination;
      return this.fetch(request);
    }

    post(url: URLOrString, content?: RequestContent, destination?: ResponseBodyDestination): Promise<Response> {
      const request = new Request(url, 'POST');
      request.content = content;
      request.destination = destination;
      return this.fetch(request);
    }

    put(url: URLOrString, content?: RequestContent, destination?: ResponseBodyDestination): Promise<Response> {
      const request = new Request(url, 'PUT');
      request.content = content;
      request.destination = destination;
      return this.fetch(request);
    }

    uploadFromFile(url: URLOrString, uploadFrom?: UploadFromFile): Promise<Response> {
      return this.post(url, uploadFrom);
    }

    downloadToFile(url: URLOrString, downloadTo?: DownloadToFile): Promise<Response> {
      return this.get(url, downloadTo);
    }

    uploadFromStream(url: URLOrString, uploadFrom?: UploadFromStream): Promise<Response> {
      return this.post(url, uploadFrom);
    }

    downloadToStream(url: URLOrString, downloadTo?: DownloadToStream): Promise<Response> {
      return this.get(url, downloadTo);
    }

    head(url: URLOrString): Promise<Response> {
      const request = new Request(url, 'HEAD');
      return this.fetch(request);
    }

    delete(url: URLOrString): Promise<Response> {
      const request = new Request(url, 'DELETE');
      return this.fetch(request);
    }

    private cancelSingleRequest(requestToCancel: Request): void {
      for (let k in this.requests) {
        if (requestToCancel.id === this.requests[k].id) {
          nativeRcp.cancelRequestForSession(this, requestToCancel);
          Reflect.deleteProperty(this.requests, k);
          const onCanceled =
            requestToCancel.configuration?.tracing?.httpEventsHandler?.onCanceled ??
            this.configuration?.requestConfiguration?.tracing?.httpEventsHandler?.onCanceled;
          if (onCanceled) {
            onCanceled(requestToCancel);
          }
        }
      }
    }

    private cancelAllRequest(): void {
      if (this.cookiesIdentifier) {
        for (let k in this.requests) {
          this.cancelSingleRequest(this.requests[k]);
        }
      } else {
        nativeRcp.cancelSession(this);
      }
      let onCanceled = this.configuration?.sessionListener?.onCanceled;
      if (onCanceled) {
        onCanceled();
      }
      for (let k in this.requests) {
        const onCanceled =
          this.requests[k]?.configuration?.tracing?.httpEventsHandler?.onCanceled ??
          this.configuration?.requestConfiguration?.tracing?.httpEventsHandler?.onCanceled;

        if (onCanceled) {
          onCanceled(this.requests[k]);
        }
        Reflect.deleteProperty(this.requests, k);
      }
    }

    cancel(requestToCancel?: Request | Request[]): void {
      try {
        if (!requestToCancel) {
          this.cancelAllRequest();
          return;
        }
        if (requestToCancel instanceof Request) {
          this.cancelSingleRequest(requestToCancel);
          return;
        }
        if (Array.isArray(requestToCancel)) {
          requestToCancel.forEach((requestToCancel) => this.cancelSingleRequest(requestToCancel));
        }
      } catch (e) {
        let err = e as NapiError;
        if (this.isDefaultSession && err.code === 401) {
          throw nativeRcp.getError('invalidParameter');
        }
        throw err;
      }
    }

    close(): void {
      if (this.closed) {
        return;
      }
      Reflect.deleteProperty(sessions, this.id);
      const keys = Object.keys(sessions);
      logi('session list: ' + JSON.stringify(keys) + ' after close: ' + this.id);
      this.cancelAllRequest();
      nativeRcp.closeSession(this);
      this.closed = true;
      if (this.configuration && this.configuration.sessionListener && this.configuration.sessionListener.onClosed) {
        this.configuration.sessionListener.onClosed();
      }
    }

    get cookiesIdentifier(): string {
      return this._cookiesIdentifier;
    }

    constructor(isDefault: boolean, configuration?: SessionConfiguration) {
      checkSessionConfig(configuration);
      this.requests = {};
      this.fetchId = 0;
      this.configuration = configuration;
      this.handler = this.createHandlersChain(configuration?.interceptors);
      this.isDefaultSession = isDefault;
      if (typeof configuration?.cookieRepository?.identifier === 'string') {
        this._cookiesIdentifier = configuration?.cookieRepository?.identifier as string;
      }
      nativeRcp.bindToNativeSession(this);
    }
  }

  function checkResponse(
    promise: Promise<Response>,
    validateResponse?: 'default' | ResponseValidationCallback,
  ): Promise<Response> {
    if (!validateResponse) {
      return promise;
    }
    if (typeof validateResponse === 'string' && validateResponse === 'default') {
      return promise.then((response) => {
        if (!isResponseValid(response.statusCode)) {
          throw nativeRcp.getError('invalidResponse');
        }
        return response;
      });
    }
    if (typeof validateResponse !== 'function') {
      return promise;
    }
    return promise.then((response: Response) => {
      const validationResultFromCallback = validateResponse(response);
      if (typeof validationResultFromCallback === 'boolean') {
        if (!validationResultFromCallback) {
          throw nativeRcp.getError('invalidResponse');
        }
        return response;
      }
      return validationResultFromCallback
        .then((validationResult: boolean) => {
          if (!validationResult) {
            throw nativeRcp.getError('invalidResponse');
          }
          return response;
        })
        .catch((e) => {
          loge(JSON.stringify(e));
          throw nativeRcp.getError('invalidResponse');
        });
    });
  }

  function isResponseValid(statusCode: number): boolean {
    return statusCode >= 200 && statusCode < 400;
  }

  export interface SessionListener {
    onCanceled?: OnCanceled;
    onClosed?: OnClosed;
  }

  export type SessionPathPreference = 'auto' | 'cellular-if-could' | 'mptcp';
  export interface SessionConfiguration {
    interceptors?: Interceptor[];
    requestConfiguration?: Configuration;
    baseAddress?: URLOrString;
    headers?: RequestHeaders;
    cookies?: RequestCookies;
    cacheControl?: CacheControl;

    sessionListener?: SessionListener;
    connectionConfiguration?: ConnectionConfiguration;
    cookieRepository?: CookieRepository;
    sessionPathPreference?: SessionPathPreference;
  }

  // Ts can register a constructor to native Napi
  nativeRcp.registerConstructor(Request, Request.name);
  nativeRcp.registerConstructor(HttpResponse, HttpResponse.name);
  nativeRcp.registerConstructor(Form, Form.name);
  nativeRcp.registerConstructor(MultipartForm, MultipartForm.name);
  nativeRcp.registerConstructor(HttpSession, HttpSession.name);

  class NetworkQueueImplementation {
    protected readonly buffer: CircularBuffer;
    private readonly maxSize: number;

    constructor(maxSize?: number) {
      const initialBufferSize = bytesInKBytes;
      this.maxSize = maxSize ?? 1024 * bytesInKBytes;
      if (initialBufferSize > this.maxSize) {
        this.maxSize = initialBufferSize;
      }

      this.buffer = new CircularBuffer(initialBufferSize);
    }

    getFreeSpace(): number {
      return this.maxSize - this.buffer.getStoredBytes();
    }

    protected writeToBuffer(input: ArrayBuffer): WriteOk {
      if (this.maxSize < input.byteLength) {
        return 'impossible';
      }

      if (this.buffer.getFreeSpace() >= input.byteLength) {
        this.buffer.write(input);
        return 'written';
      }

      if (this.buffer.size() >= this.maxSize) {
        // impossible to grow
        return 'no-free-space';
      }

      let sizeIncrement = input.byteLength - this.buffer.getFreeSpace();
      if (sizeIncrement < bytesInKBytes) {
        sizeIncrement = bytesInKBytes;
      }
      let newSize = this.buffer.size() + sizeIncrement;
      if (newSize > this.maxSize) {
        newSize = this.maxSize;
      }

      this.buffer.resize(newSize);

      if (this.buffer.getFreeSpace() >= input.byteLength) {
        this.buffer.write(input);
        return 'written';
      }

      return 'no-free-space';
    }
  }

  type WriteOk = 'written' | 'impossible' | 'no-free-space';

  export class CircularBuffer {
    private buffer: Uint8Array;
    private writeOffset: number = 0;
    private readOffset: number = 0;
    private freeSize: number;

    constructor(bufferSize: number) {
      this.buffer = new Uint8Array(bufferSize);
      this.freeSize = this.buffer.length;
    }

    write(input: ArrayBuffer): void {
      if (input.byteLength > this.freeSize) {
        throw nativeRcp.getError('outOfMemory');
      }

      const source = new Uint8Array(input);

      for (let i = 0; i < source.byteLength; i++) {
        this.buffer[this.writeOffset] = source[i];
        if (++this.writeOffset === this.buffer.length) {
          this.writeOffset = 0;
        }
      }
      this.freeSize -= source.byteLength;
    }

    readInto(destinationBuffer: ArrayBuffer): number {
      const bytesInBuffer = this.getStoredBytes();

      const toCopy = Math.min(destinationBuffer.byteLength, bytesInBuffer);
      if (toCopy === 0) {
        return 0;
      }

      const dest = new Uint8Array(destinationBuffer);
      for (let i = 0; i < toCopy; i++) {
        dest[i] = this.buffer[this.readOffset];
        if (++this.readOffset === this.buffer.length) {
          this.readOffset = 0;
        }
      }

      this.freeSize += toCopy;

      return toCopy;
    }

    getStoredBytes(): number {
      return this.buffer.byteLength - this.freeSize;
    }

    getFreeSpace(): number {
      return this.freeSize;
    }

    size(): number {
      return this.buffer.byteLength;
    }

    resize(newSize: number): void {
      if (this.freeSize === this.buffer.length) {
        this.buffer = new Uint8Array(newSize);
        this.freeSize = this.buffer.byteLength;
        return;
      }

      newSize = Math.max(newSize, this.getStoredBytes());

      const newBuffer = new ArrayBuffer(newSize);
      const stored = this.readInto(newBuffer);
      this.buffer = new Uint8Array(newBuffer);
      this.freeSize = this.buffer.byteLength - stored;
      this.readOffset = 0;
      this.writeOffset = stored;
    }
  }

  class NetworkInputQueueImplementation extends NetworkQueueImplementation implements ReadStream, INetworkInputQueue {
    private textEncoder: TextEncoderInterface | null = null;
    private deferredState: {
      resolve: (value: number | PromiseLike<number>) => void;
      reject: (reason: string) => void;
      networkBuffer: ArrayBuffer;
    } | null = null;
    private isClosed: boolean = false;
    private closeWithError: string | null = null;

    constructor(
      maxSize?: number,
      public readonly pausePolicyOverride?: SendingPausePolicy,
    ) {
      super(maxSize);
    }

    write(input: string | ArrayBuffer): void {
      if (this.isClosed) {
        return;
      }

      if (typeof input === 'string') {
        if (!this.textEncoder) {
          this.textEncoder = new utilNamespace.TextEncoder();
        }
        input = this.textEncoder.encode(input).buffer;
      }

      const writeStatus = this.writeToBuffer(input);
      switch (writeStatus) {
        case 'impossible':
        case 'no-free-space':
          this.isClosed = true;
          this.closeWithError = nativeRcp.getError('outOfMemory').data;

          if (this.deferredState) {
            const reject = this.deferredState.reject;
            this.deferredState = null;
            reject(this.closeWithError);
          }

          throw nativeRcp.getError('outOfMemory');
        case 'written':
          break;
        /* istanbul ignore next */
        default:
          throw assertNever(writeStatus);
      }

      if (this.deferredState) {
        const copied = this.buffer.readInto(this.deferredState.networkBuffer);
        const resolve = this.deferredState.resolve;
        this.deferredState = null;
        resolve(copied);
      }
    }

    close(): void {
      this.isClosed = true;
      if (this.deferredState) {
        const resolve = this.deferredState.resolve;
        this.deferredState = null;
        resolve(0);
      }
    }

    // to be called by Session methods
    read(buffer: ArrayBuffer): Promise<number> {
      const bytesInBuffer = this.buffer.getStoredBytes();

      if (bytesInBuffer === 0) {
        return this.isClosed
          ? this.closeWithError
            ? Promise.reject(this.closeWithError)
            : Promise.resolve(0)
          : new Promise((resolve, reject) => {
              this.deferredState = {
                resolve: resolve,
                reject: reject,
                networkBuffer: buffer,
              };
            });
      }

      const copied = this.buffer.readInto(buffer);
      return Promise.resolve(copied);
    }
  }

  class NetworkOutputQueueImplementation
    extends NetworkQueueImplementation
    implements WriteStream, INetworkOutputQueue
  {
    private deferredState: {
      resolve: () => void;
      networkBuffer: ArrayBuffer;
    } | null = null;

    constructor(
      maxSize?: number,
      public readonly pausePolicyOverride?: ReceivingPausePolicy,
    ) {
      super(maxSize);
    }

    getStoredBytes(): number {
      return this.buffer.getStoredBytes();
    }

    read(maxBytesToRead: number): ArrayBuffer {
      const toRead = Math.min(maxBytesToRead, this.buffer.getStoredBytes());
      const toReturn = new ArrayBuffer(toRead);
      if (toRead === 0) {
        return toReturn;
      }

      this.buffer.readInto(toReturn);

      this.handleDeferred();
      return toReturn;
    }

    private handleDeferred(): void {
      if (!this.deferredState) {
        return;
      }
      const resolve = this.deferredState.resolve;
      this.buffer.write(this.deferredState.networkBuffer);
      this.deferredState = null;
      resolve();
    }

    readInto(buffer: ArrayBuffer): number {
      const toReturn = this.buffer.readInto(buffer);
      this.handleDeferred();
      return toReturn;
    }

    // to be called by session methods
    write(networkData: ArrayBuffer): Promise<void> {
      const writeStatus = this.writeToBuffer(networkData);
      switch (writeStatus) {
        case 'written':
          return Promise.resolve();
        case 'no-free-space':
          return new Promise((resolve) => {
            this.deferredState = {
              resolve: resolve,
              networkBuffer: networkData,
            };
          });
        case 'impossible':
          return Promise.reject(nativeRcp.getError('outOfMemory').data);
        /* istanbul ignore next */
        default:
          return Promise.reject(assertNever(writeStatus));
      }
    }
  }

  export const NetworkInputQueue: NetworkInputQueueConstructor = NetworkInputQueueImplementation;

  export const NetworkOutputQueue: NetworkOutputQueueConstructor = NetworkOutputQueueImplementation;

  export interface CacheControl {
    expirationPolicy?: TimeLimitedExpirationPolicy;
    keepCache?: boolean;
    noCache?: boolean;
    noStore?: boolean;
    maxAge?: TimeInterval;
    maxStale?: TimeInterval;
    minFresh?: TimeInterval;
    noTransform?: boolean;
    onlyIfCached?: boolean;
  }

  export interface CacheInfo {
    originalRequestId: string;
    age: TimeInterval;
  }

  export type CacheExpirationPolicy = RelativeTimeExpirationPolicy | SlidingTimeExpirationPolicy;

  export type TimeLimitedExpirationPolicy =
    | AbsoluteTimeExpirationPolicy
    | RelativeTimeExpirationPolicy
    | SlidingTimeExpirationPolicy;

  export type ExpirationPolicy = NeverExpirationPolicy | TimeLimitedExpirationPolicy;

  export interface NeverExpirationPolicy {
    kind: 'never';
  }

  export interface AbsoluteTimeExpirationPolicy {
    kind: 'absolute';
    time: Date;
  }

  export interface RelativeTimeExpirationPolicy {
    kind: 'relative';
    time: TimeInterval;
  }

  export interface SlidingTimeExpirationPolicy {
    kind: 'sliding';
    time: TimeInterval;
  }

  export interface TimeInterval {
    units: TimeIntervalUnits;
    value: number;
  }

  export type TimeIntervalUnits = 'seconds' | 'hours' | 'minutes' | 'days';

  export type DefaultExpirationPolicy = 'default';
  export interface CachedResponse {
    timeStamp: Date;
    originalRequestId: string;
    statusCode: number;
    headers: ResponseHeaders;
    body?: ArrayBuffer;
    effectiveUrl?: string;
    httpVersion?: HttpVersion;
    reasonPhrase?: string;
    extra?: ArrayBuffer;
  }

  export interface ILogger {
    debug(message: string): void;
    info(message: string): void;
    warn(message: string): void;
  }

  export interface CacheConfiguration {
    persistent: PersistentCacheConfiguration;
    inMemory?: InMemoryCacheConfiguration;
    maxItems?: number;
    maxSize?: number;

    defaultExpirationPolicy?: CacheExpirationPolicy;
    logger?: ILogger;
  }

  export type PersistentCacheConfiguration = FileSystemCacheConfiguration;

  export interface FileSystemCacheConfiguration {
    kind: 'file-system';
    pathToFolder: string;
  }

  export interface InMemoryCacheConfiguration {
    maxItems?: number;
    maxSize?: number;
  }

  export interface CacheState {
    size: number;
    count: number;
    hitCount: number;
    internalDetails?: string; // not for d.ts
  }

  export function createResponse(request: Request, cachedResponse: CachedResponse, currentTime: Date): HttpResponse {
    const age = currentTime.valueOf() - cachedResponse.timeStamp.valueOf();
    const response = new HttpResponse(
      request,
      cachedResponse.statusCode,
      cachedResponse.headers,
      cachedResponse.effectiveUrl,
      cachedResponse.body,
      undefined,
      undefined,
      nativeRcp.extractCookies(cachedResponse.headers),
      cachedResponse.httpVersion,
      cachedResponse.reasonPhrase,
      {
        originalRequestId: cachedResponse.originalRequestId,
        age: {
          units: 'seconds',
          value: age / 1000,
        },
      },
    );
    response.effectiveHeaders = cachedResponse.headers;
    return response;
  }

  export function createCachedResponse(rcpResponse: Response, timeStamp?: Date): CachedResponse {
    const cached = {
      timeStamp: timeStamp ?? new Date(),
      statusCode: rcpResponse.statusCode,
      headers: rcpResponse.effectiveHeaders ?? rcpResponse.headers,
      body: rcpResponse.body,
      reasonPhrase: rcpResponse.reasonPhrase,
      originalRequestId: rcpResponse.request.id,
      httpVersion: rcpResponse.httpVersion,
      effectiveUrl: rcpResponse.effectiveUrl?.toString(),
    };
    delete cached.headers.connection;
    return cached;
  }

  export interface ResponseCacheKey {
    url: URLOrString;
    method: HttpMethod;
    extra?: string;
  }

  export interface ResponseCacheRecord {
    expirationPolicy: ExpirationPolicy;
    key: ResponseCacheKey;
    response: CachedResponse;
  }

  function doLimitCacheConfiguration(toLimit?: { maxItems?: number; maxSize?: number }): void {
    if (!toLimit) {
      return;
    }
    if (toLimit.maxSize !== undefined) {
      toLimit.maxSize = Math.min(toLimit.maxSize, Number.MAX_SAFE_INTEGER);
    }
    if (toLimit.maxItems !== undefined) {
      toLimit.maxItems = Math.min(toLimit.maxItems, Number.MAX_SAFE_INTEGER);
    }
  }

  export class ResponseCache {
    private readonly internalStorage: NativeResponseCache;
    constructor(configuration: CacheConfiguration) {
      doLimitCacheConfiguration(configuration);
      doLimitCacheConfiguration(configuration.inMemory);
      this.internalStorage = nativeRcp.createResponseCache(configuration);
    }

    static get ResponseCacheCount(): number {
      return nativeRcp.getResponseCacheCount();
    }

    getState(): Promise<CacheState> {
      return this.internalStorage.getState();
    }

    close(): Promise<void> {
      return this.internalStorage.close();
    }

    set(key: ResponseCacheKey, response: CachedResponse, expirationPolicy?: ExpirationPolicy): Promise<void> {
      return this.internalStorage.set(key, response, expirationPolicy);
    }

    get(key: ResponseCacheKey): Promise<ResponseCacheRecord> {
      return this.internalStorage.get(key);
    }

    clear(): Promise<void> {
      return this.internalStorage.clear();
    }

    remove(key: ResponseCacheKey): Promise<boolean> {
      return this.internalStorage.remove(key);
    }

    removeMultiple(url: URLOrString, matchKind: URLMatchKind, method?: HttpMethod): Promise<boolean> {
      return this.internalStorage.removeMultiple(url, matchKind, method);
    }

    dump(): Promise<ResponseCacheRecord[]> {
      return this.internalStorage.dump();
    }
  }

  type URLMatchKind = 'exact' | 'as-substring';

  export interface NativeResponseCache {
    getState(): Promise<CacheState>;
    close(): Promise<void>;
    set(key: ResponseCacheKey, response: CachedResponse, expirationPolicy?: ExpirationPolicy): Promise<void>;
    get(key: ResponseCacheKey): Promise<ResponseCacheRecord>;
    clear(): Promise<void>;
    remove(key: ResponseCacheKey): Promise<boolean>;
    removeMultiple(url: URLOrString, matchKind: URLMatchKind, method?: HttpMethod): Promise<boolean>;
    dump(): Promise<ResponseCacheRecord[]>;
  }

  namespace cacheUsage {
    class NextRequestHandler implements RequestHandler {
      constructor(private next: RequestHandler) {}

      private responseInternal: Response | undefined;

      private errorInternal: unknown;

      get error(): unknown {
        return this.errorInternal;
      }

      get response(): Response | undefined {
        return this.responseInternal;
      }

      async handle(context: RequestContext): Promise<Response> {
        try {
          this.responseInternal = await this.next.handle(context);
          return this.responseInternal;
        } catch (e) {
          this.errorInternal = e;
          throw e;
        }
      }
    }

    const redirectStatusCodes = new Set([300, 301, 302, 303, 307, 308]);
    const MAX_HOPES = nativeRcp.getMaxAutoRedirects();

    export class CacheRedirectInterceptor implements Interceptor {
      async intercept(context: RequestContext, next: RequestHandler): Promise<Response> {
        if (skipCacheProcessing(context)) {
          return next.handle(context);
        }

        if (context.request.method !== 'GET' && context.request.method !== 'HEAD') {
          return next.handle(context);
        }

        if (context.request.configuration?.transfer?.autoRedirect === false) {
          return next.handle(context);
        }

        // GET/HEAD and auto redirect enabled
        if (!context.request.configuration) {
          context.request.configuration = {};
        }
        if (!context.request.configuration.transfer) {
          context.request.configuration.transfer = {};
        }
        context.request.configuration.transfer.autoRedirect = false;

        let response = await next.handle(context);
        let hopCounter = MAX_HOPES;
        const originalUri = context.request.url;

        try {
          while (
            --hopCounter > 0 &&
            redirectStatusCodes.has(response.statusCode) &&
            response.effectiveHeaders!.location
          ) {
            const target = getRedirectUrl(context.request.url, response.effectiveHeaders!.location);
            if (!target) {
              break;
            }

            context.request.url = target;
            response = await next.handle(context);
          }
        } finally {
          context.request.url = originalUri;
        }

        return response;
      }
    }

    function getRedirectUrl(requestUrl: URL, location: string): URL | undefined {
      try {
        return urlNamespace.URL.parseURL(location);
      } catch (e) {
        loge(JSON.stringify(e));
      }

      try {
        return combineURLs(location, requestUrl);
      } catch (e) {
        loge(JSON.stringify(e));
      }
      return undefined;
    }

    function skipCacheProcessing(context: RequestContext): boolean {
      if (!context.request.configuration?.cache || context.request.cacheControl?.keepCache) {
        return true;
      }
      return !(context.request.destination === undefined || context.request.destination === 'array-buffer');
    }

    export class CacheInterceptor implements Interceptor {
      async intercept(context: RequestContext, next: RequestHandler): Promise<Response> {
        const nextRequestHandler = new NextRequestHandler(next);
        try {
          return await this.interceptI(context, nextRequestHandler);
        } catch (e) {
          if (nextRequestHandler.error) {
            throw nextRequestHandler.error;
          }

          if (nextRequestHandler.response) {
            return nextRequestHandler.response;
          }
          return next.handle(context);
        }
      }

      private async interceptI(context: RequestContext, next: RequestHandler): Promise<Response> {
        addCacheControlHeaders(context.request);

        if (skipCacheProcessing(context)) {
          return next.handle(context);
        }

        // eslint-disable-next-line @typescript-eslint/no-non-null-asserted-optional-chain
        const cache = context.request.configuration?.cache!;

        if (!safeHttpMethods.has(context.request.method)) {
          await invalidateRecords(context.request.url, cache);
          return next.handle(context);
        }

        let recordInCache = await getRecordInCache(context.request, cache);
        const reuseStatus = getCachedResponseUsageStatusForSafeRequest(recordInCache?.response, context.request);

        switch (reuseStatus) {
          case 'fresh':
            return createResponse(context.request, recordInCache!.response, new Date());
          case 'to-be-validated':
            setValidationHeaders(recordInCache!.response, context.request);
            break;
          case 'to-remove':
            await cache.removeMultiple(context.request.url, 'exact');
            break;
          case 'to-504':
            return new HttpResponse(context.request, 504, {});
          case 'to-recheck-for-get':
            recordInCache = await cache.get({
              url: context.request.url,
              method: 'GET',
            });
            if (getCachedResponseUsageStatusForSafeRequest(recordInCache?.response, context.request) === 'fresh') {
              recordInCache.response.body = undefined;
              return createResponse(context.request, recordInCache.response, new Date());
            }
            break;
          case 'to-skip':
            break;
          default:
            throw assertNever(reuseStatus);
        }

        const timeStamp = new Date();
        const response = await next.handle(context);
        return this.newResponseProcessing(timeStamp, response, cache, recordInCache);
      }

      private async newResponseProcessing(
        timeStamp: Date,
        response: Response,
        cache: ResponseCache,
        recordInCache: ResponseCacheRecord | undefined,
      ): Promise<Response> {
        const request = response.request;
        const key = recordInCache?.key ?? { url: request.url, method: request.method };

        const responseStatus = getReceivedResponseUsageStatus(response, recordInCache);
        switch (responseStatus) {
          case 'update': {
            const toStore = updateCachedResponse(recordInCache!.response, response);
            await cache.set(key, toStore, recordInCache!.expirationPolicy);
            return createResponse(request, toStore, timeStamp);
          }
          case 'skip':
            return response;
          case 'not-to-cache-and-remove-stored':
            await cache.removeMultiple(request.url, 'exact');
            return response;
          case 'to-cache':
            await handleSimpleResponse(response, cache, timeStamp);
            return response;
          case 'vary-to-cache':
            await handleVaryResponse(response, cache, timeStamp);
            return response;
        }
        throw assertNever(responseStatus);
      }
    }

    async function getRecordInCache(request: Request, cache: ResponseCache): Promise<ResponseCacheRecord | undefined> {
      const key: ResponseCacheKey = {
        url: request.url,
        method: request.method,
      };
      const recordInCache = await cache.get(key);
      if (!recordInCache) {
        return undefined;
      }

      const varyHeader = recordInCache.response.headers.vary;
      if (!varyHeader) {
        return recordInCache;
      }

      if (!recordInCache.response.extra) {
        return recordInCache;
      }

      const extension = deserializeExtension(recordInCache.response.extra);

      const varyHeaders = joinHeaders(varyHeader).split(',');
      const requestVaryHash = getRequestVaryHash(varyHeaders, request.headers);
      if (requestVaryHash === extension.requestVaryHash) {
        return recordInCache;
      }
      return undefined;
    }

    async function invalidateRecords(url: URLOrString, cache: ResponseCache): Promise<void> {
      const record = await cache.get({ url, method: 'GET' });
      if (!record) {
        return;
      }

      if (!record.response.extra) {
        record.response.extra = serializeExtension({
          enforceValidation: true,
        });
        await cache.set(record.key, record.response, record.expirationPolicy);
        return;
      }

      const extension = deserializeExtension(record.response.extra);
      if (extension.enforceValidation) {
        return;
      }
      extension.enforceValidation = true;
      record.response.extra = serializeExtension(extension);
      await cache.set(record.key, record.response, record.expirationPolicy);
    }

    function getRequestVaryHash(varyHeaders: string[], requestHeaders: RequestHeaders | undefined): string {
      const headers: HeaderValue[] = [];

      const normalizedHeaders = new Map<string, string | string[]>();
      if (requestHeaders) {
        for (const key in requestHeaders) {
          const value = requestHeaders[key];
          if (value) {
            normalizedHeaders.set(key.toLowerCase(), value);
          }
        }
      }

      varyHeaders.forEach((vh) => {
        const normalizedVaryHeader = vh.toLowerCase();
        const requestHeader = normalizedHeaders.get(normalizedVaryHeader);
        if (requestHeader) {
          headers.push({
            header: normalizedVaryHeader,
            value: Array.isArray(requestHeader) ? requestHeader.sort().join(' ') : requestHeader,
          });
        } else {
          headers.push({
            header: normalizedVaryHeader,
            value: '',
          });
        }
      });

      return headers.map((hv) => `${hv.header}:${hv.value}`).join('#');
    }

    async function handleSimpleResponse(response: Response, cache: ResponseCache, timeStamp: Date): Promise<void> {
      const request = response.request;
      const key = {
        url: request.url,
        method: request.method,
      };

      await cache.set(key, createCachedResponse(response, timeStamp), request.cacheControl?.expirationPolicy);
    }

    async function handleVaryResponse(response: Response, cache: ResponseCache, timeStamp: Date): Promise<void> {
      const request = response.request;
      const key = {
        url: request.url,
        method: request.method,
      };

      const responseToCache = createCachedResponse(response, timeStamp);

      const responseVary = joinHeaders(response.effectiveHeaders!.vary);
      const varyHeaders = responseVary.split(',').map((h) => h.toLowerCase().trim());

      const requestVaryHash = getRequestVaryHash(varyHeaders, request.headers);
      responseToCache.extra = serializeExtension({ enforceValidation: false, requestVaryHash: requestVaryHash });

      await cache.set(key, responseToCache, request.cacheControl?.expirationPolicy);
    }

    function addCacheControlHeaders(request: Request): void {
      if (!request.cacheControl || request.headers?.['cache-control']) {
        return;
      }

      const cacheDirectives: string[] = [];
      if (request.cacheControl.noStore) {
        cacheDirectives.push('no-store');
      }
      if (request.cacheControl.noCache) {
        cacheDirectives.push('no-cache');
      }
      if (request.cacheControl.maxAge) {
        cacheDirectives.push(`max-age=${getCacheControlTimeInterval(request.cacheControl.maxAge)}`);
      }
      if (request.cacheControl.maxStale) {
        cacheDirectives.push(`max-stale=${getCacheControlTimeInterval(request.cacheControl.maxStale)}`);
      }
      if (request.cacheControl.minFresh) {
        cacheDirectives.push(`min-fresh=${getCacheControlTimeInterval(request.cacheControl.minFresh)}`);
      }
      if (request.cacheControl.noTransform) {
        cacheDirectives.push('no-transform');
      }
      if (request.cacheControl.onlyIfCached) {
        cacheDirectives.push('only-if-cached');
      }

      const cacheControlHeader = cacheDirectives.join(', ');
      if (!request.headers) {
        request.headers = {
          'cache-control': cacheControlHeader,
        };
      } else {
        request.headers['cache-control'] = cacheControlHeader;
      }
    }

    function getCacheControlTimeInterval(timeInterval: rcp.TimeInterval): number {
      const age = Math.floor(TimeInterval.fromRcpTimeInterval(timeInterval).milliseconds / 1000);
      return Math.max(age, 0);
    }

    interface HeaderValue {
      header: string;
      value: string;
    }

    const infiniteMaxStaleRegex = /\bmax-stale=?\b/;
    const maxStaleRegex = /\bmax-stale=(\d+)\b/;
    const maxAgeRegex = /\bmax-age=(\d+)\b/;
    const minFreshRegex = /\bmin-fresh=(\d+)\b/;
    const noStoreRegex = /\bno-store\b/;

    const NOT_MODIFIED_STATUS_CODE = 304;

    function updateCachedResponse(responseToUpdate: CachedResponse, updateResponse: Response): CachedResponse {
      const cached: CachedResponse = {
        timeStamp: new Date(),
        statusCode: responseToUpdate.statusCode,
        headers: {},
        body: responseToUpdate.body,
        reasonPhrase: responseToUpdate.reasonPhrase,
        originalRequestId: responseToUpdate.originalRequestId,
      };
      const contentLength = responseToUpdate.headers['content-length'];
      deepCopy(responseToUpdate.headers, cached.headers);
      deepCopy(updateResponse.effectiveHeaders, cached.headers);
      cached.headers['content-length'] = contentLength;
      delete cached.headers.connection;

      if (responseToUpdate.extra) {
        const extension = deserializeExtension(responseToUpdate.extra);
        if (extension.requestVaryHash) {
          cached.extra = serializeExtension({
            enforceValidation: false,
            requestVaryHash: extension.requestVaryHash,
          });
        }
      }

      return cached;
    }

    const allowSaveToCacheStatusCodes = new Set([200, 300, 301, 302, 307, 308, 404, 405, 410, 414, 501]);

    const safeHttpMethods = new Set<HttpMethod>(['GET', 'HEAD', 'OPTIONS', 'TRACE']);

    function joinHeaders(header?: string | string[]): string {
      if (header === undefined) {
        return '';
      }
      return Array.isArray(header) ? header.join(',') : header;
    }

    const noCacheRegex = /\bno-cache\b/;
    const onlyIfCachedRegex = /\bonly-if-cached\b/;
    const varyToAnyRegex = /\x2A/;

    type ReceivedResponseUseStatus =
      | 'to-cache'
      | 'skip'
      | 'not-to-cache-and-remove-stored'
      | 'vary-to-cache'
      | 'update';

    function getReceivedResponseUsageStatus(
      response: Response,
      recordInCache: ResponseCacheRecord | undefined,
    ): ReceivedResponseUseStatus {
      if (response.request.method !== 'GET') {
        return 'skip';
      }

      const requestCacheControlHeader = joinHeaders(response.request.headers?.['cache-control']);
      if (requestCacheControlHeader && requestCacheControlHeader.match(noStoreRegex)) {
        return 'skip';
      }

      if (response.statusCode === NOT_MODIFIED_STATUS_CODE && recordInCache) {
        return 'update';
      }

      if (!allowSaveToCacheStatusCodes.has(response.statusCode)) {
        return 'skip';
      }

      const varyHeader = joinHeaders(response.effectiveHeaders!.vary);
      if (varyHeader?.match(varyToAnyRegex)) {
        return 'skip';
      }

      const cacheControlHeader = joinHeaders(response.effectiveHeaders!['cache-control']);
      if (cacheControlHeader && cacheControlHeader.match(noStoreRegex)) {
        return 'not-to-cache-and-remove-stored';
      }
      if (response.effectiveHeaders!['last-modified'] || response.effectiveHeaders!.etag) {
        // has validation support headers
        return varyHeader ? 'vary-to-cache' : 'to-cache';
      }
      const responseFreshnessTime = getResponseFreshnessTime(cacheControlHeader, response.effectiveHeaders!);
      if (responseFreshnessTime.isEmpty) {
        return 'skip';
      }
      return varyHeader ? 'vary-to-cache' : 'to-cache';
    }

    function getResponseFreshnessTime(cacheControlHeader: string, responseHeaders: ResponseHeaders): TimeInterval {
      if (cacheControlHeader) {
        const match = cacheControlHeader?.match(maxAgeRegex);
        if (match) {
          return TimeInterval.fromSeconds(+match[1]);
        }
      }

      if (!responseHeaders.expires) {
        return TimeInterval.empty();
      }

      const expiresAfterInMs = Date.parse(responseHeaders.expires);
      if (!Number.isSafeInteger(expiresAfterInMs)) {
        return TimeInterval.empty();
      }

      const now = Date.now();
      if (expiresAfterInMs < now) {
        // already expired (we assume that local clock is synced with the server clock )
        return TimeInterval.empty();
      }

      return TimeInterval.fromMilliseconds(now - expiresAfterInMs);
    }

    type CacheResponseUsageStatus =
      | 'fresh'
      | 'to-be-validated'
      | 'to-remove'
      | 'to-504'
      | 'to-skip'
      | 'to-recheck-for-get';

    function getCachedResponseUsageStatusForSafeRequest(
      response: CachedResponse | undefined,
      request: Request,
    ): CacheResponseUsageStatus {
      const requestCacheControlHeader = joinHeaders(request?.headers?.['cache-control']);
      if (requestCacheControlHeader?.match(onlyIfCachedRegex)) {
        return response ? 'fresh' : 'to-504';
      }

      if (!response) {
        return request.method === 'HEAD' ? 'to-recheck-for-get' : 'to-skip';
      }

      if (requestCacheControlHeader?.match(noStoreRegex)) {
        return 'to-remove';
      }

      const reuseStatus = getCachedResponseUsageStatusForAnyResponse(response, requestCacheControlHeader);
      if (reuseStatus !== 'to-be-validated') {
        return reuseStatus;
      }
      return response!.statusCode >= 200 && response!.statusCode < 300 ? 'to-be-validated' : 'to-skip';
    }

    function getCachedResponseUsageStatusForAnyResponse(
      response: CachedResponse,
      requestCacheControlHeader: string,
    ): CacheResponseUsageStatus {
      if (isValidationEnforced(response)) {
        return 'to-be-validated';
      }

      const responseCacheControlHeader = joinHeaders(response.headers['cache-control']);
      if (responseCacheControlHeader?.match(noCacheRegex) || requestCacheControlHeader?.match(noCacheRegex)) {
        return 'to-be-validated';
      }

      const finiteMaxStale = requestCacheControlHeader?.match(maxStaleRegex);
      if (!finiteMaxStale && requestCacheControlHeader.match(infiniteMaxStaleRegex)) {
        return 'fresh';
      }

      // get expired time
      const now = Date.now();
      const responseExpiresAfter = getResponseExpiresAfter(responseCacheControlHeader, response);

      let requestExpiresAfter: Date | undefined;
      let match = requestCacheControlHeader?.match(maxAgeRegex);
      if (match) {
        const maxAge = TimeInterval.fromSeconds(+match[1]);
        requestExpiresAfter = maxAge.shiftDate(response.timeStamp);
      }

      if (!responseExpiresAfter) {
        return 'to-be-validated';
      }

      if (requestExpiresAfter) {
        return Math.min(requestExpiresAfter!.valueOf(), responseExpiresAfter!.valueOf()) > now
          ? 'fresh'
          : 'to-be-validated';
      }

      let responseFreshTime = responseExpiresAfter.valueOf() - now;
      if (responseFreshTime > 0) {
        // fresh response
        let requestMinFresh = 0;
        match = requestCacheControlHeader?.match(minFreshRegex);
        if (match) {
          requestMinFresh = TimeInterval.fromSeconds(+match[1]).milliseconds;
        }

        return responseFreshTime > requestMinFresh ? 'fresh' : 'to-be-validated';
      }

      // stale response
      if (finiteMaxStale) {
        const value = TimeInterval.fromSeconds(+finiteMaxStale[1]);
        responseFreshTime += value.milliseconds;
      }

      return responseFreshTime > 0 ? 'fresh' : 'to-be-validated';
    }

    function getResponseExpiresAfter(responseCacheControlHeader: string, response: CachedResponse): Date | undefined {
      let match = responseCacheControlHeader?.match(maxAgeRegex);
      if (match) {
        const maxAge = TimeInterval.fromSeconds(+match[1]);
        return maxAge.shiftDate(response.timeStamp);
      }

      if (response.headers.expires) {
        const parsedExpires = Date.parse(response.headers.expires);
        if (!Number.isNaN(parsedExpires)) {
          return new Date(parsedExpires);
        }
      }

      // heuristic
      if (response.headers['last-modified']) {
        const parsedLastModified = Date.parse(response.headers['last-modified']);
        if (!Number.isNaN(parsedLastModified)) {
          const ageInCache = TimeInterval.fromMilliseconds(response.timeStamp.valueOf() - parsedLastModified);
          if (ageInCache.milliseconds > 0) {
            const heuristicMaxAge = TimeInterval.fromMilliseconds(Math.floor(ageInCache.milliseconds * 0.1));
            const responseExpiresAfter = heuristicMaxAge.shiftDate(response.timeStamp);
            logd('get heuristically expires after ' + responseExpiresAfter);
            return responseExpiresAfter;
          }
        }
      }
      return undefined;
    }

    function setValidationHeaders(response: CachedResponse, request: Request): void {
      if (response.headers.etag) {
        const etag = response.headers.etag;
        if (Array.isArray(etag) && etag.length > 0) {
          request.headers!['if-none-match'] = etag.join(',');
        } else {
          request.headers!['if-none-match'] = etag;
        }
      }
      if (response.headers['last-modified']) {
        request.headers!['if-modified-since'] = response.headers['last-modified'];
      }
    }

    interface RcpCachedResponseExtension {
      enforceValidation: boolean;
      requestVaryHash?: string;
    }

    function serializeExtension(extension: RcpCachedResponseExtension): ArrayBuffer {
      const asString = `${extension.enforceValidation ? 'T' : 'F'}${extension.requestVaryHash ?? ''}`;

      const serializedExtension = new ArrayBuffer(asString.length);
      const view = new Uint8Array(serializedExtension);
      for (let i = 0; i < asString.length; i++) {
        view[i] = asString.charCodeAt(i);
      }

      return serializedExtension;
    }

    function deserializeExtension(serializedExtension: ArrayBuffer): RcpCachedResponseExtension {
      if (serializedExtension?.byteLength === 0) {
        return {
          enforceValidation: false,
        };
      }

      const enforceValidation = new Uint8Array(serializedExtension)[0] === 'T'.charCodeAt(0);

      if (serializedExtension.byteLength === 1) {
        return {
          enforceValidation,
        };
      }

      const view = new Uint8Array(serializedExtension, 1, serializedExtension.byteLength - 1);
      return {
        enforceValidation,
        requestVaryHash: String.fromCharCode(...view),
      };
    }

    function isValidationEnforced(response: CachedResponse): boolean {
      return !!(response.extra && deserializeExtension(response.extra).enforceValidation);
    }

    class TimeInterval {
      private constructor(public readonly milliseconds: number) {}

      static fromMilliseconds(milliseconds: number): TimeInterval {
        return new TimeInterval(milliseconds);
      }

      static empty(): TimeInterval {
        return new TimeInterval(0);
      }

      static fromSeconds(seconds: number): TimeInterval {
        return new TimeInterval(seconds * 1000);
      }

      static fromMinutes(minutes: number): TimeInterval {
        return TimeInterval.fromSeconds(minutes * 60);
      }

      static fromHours(hours: number): TimeInterval {
        return TimeInterval.fromMinutes(hours * 60);
      }

      static fromRcpTimeInterval(source: rcp.TimeInterval): TimeInterval {
        switch (source.units) {
          case 'hours':
            return TimeInterval.fromHours(source.value);
          case 'minutes':
            return TimeInterval.fromMinutes(source.value);
          case 'seconds':
            return TimeInterval.fromSeconds(source.value);
          case 'days':
            return TimeInterval.fromHours(source.value * 24);
        }
        throw assertNever(source.units);
      }

      clone(): TimeInterval {
        return TimeInterval.fromMilliseconds(this.milliseconds);
      }

      shiftDate(date: Date | number): Date {
        return new Date((typeof date === 'number' ? date : date.getTime()) + this.milliseconds);
      }

      get isEmpty(): boolean {
        return this.milliseconds === 0;
      }
    }
  }
}
