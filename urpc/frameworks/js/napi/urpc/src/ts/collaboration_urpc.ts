const ERROR_CODES = {
  PARAMETER_ERROR: 401,
  STUB_NOT_FOUND: 10079100999n,
  STUB_NOT_FOUND_CANCEL: 1007910099n
} as const;

class BusinessError extends Error {
  code: number | bigint;

  constructor(code: number | bigint, message: string) {
    super(message);
    this.code = code;
    this.name = 'BusinessError';
  }
}

class UrpcStub {
  readonly id: number;

  constructor(id: number = -1) {
    console.log('======= TS UrpcStubConstructor =======');
    this.id = id;
  }

  call(): { promise: Promise<any>; callingId: number } {
    console.log('======= TS UrpcStubCall =======');
    throw new BusinessError(ERROR_CODES.STUB_NOT_FOUND, 'Urpc stub not found.');
  }

  cancel(): void {
    console.log('======= TS UrpcStubCancel =======');
    throw new BusinessError(ERROR_CODES.STUB_NOT_FOUND_CANCEL, 'Urpc stub not found.');
  }

  destroy(): void {
    console.log('======= TS UrpcStubDestroy =======');
    throw new BusinessError(ERROR_CODES.STUB_NOT_FOUND, 'Urpc stub not found.');
  }
}

function urpcStubCreate(): UrpcStub {
  console.log('======= TS UrpcStubCreate =======');
  throw new BusinessError(ERROR_CODES.PARAMETER_ERROR, 'Parameter error.');
}

export {
  UrpcStub,
  urpcStubCreate,
  BusinessError
};

export default {
  UrpcStub,
  urpcStubCreate,
  BusinessError
};