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

#ifndef REMOTE_COMMUNICATION_PROGRESS_REPORTER_H
#define REMOTE_COMMUNICATION_PROGRESS_REPORTER_H

#include "rcp/configuration.h"
#include "rcp/request_content.h"
#include <string>

namespace OHOS::NetStackExt::Rcp {

class ProgressReporter {
public:
    ProgressReporter() = default;
    ProgressReporter(const HttpEventsHandler &eventsHandler, const std::string &requestMethod,
                     const std::shared_ptr<RequestContent> &requestContent);

    ProgressReporter(const ProgressReporter &) = delete;
    ProgressReporter(ProgressReporter &&) = delete;
    ProgressReporter &operator=(const ProgressReporter &) = delete;
    ProgressReporter &operator=(ProgressReporter &&) = delete;

    void ReportProgress(long downloadTotal, long downloadNow, long uploadTotal, long uploadNow);
    void ReportProgress(long downloadNow);

private:
    bool firstCall_ = true;

    long downloadTotal_ = -1;
    long downloadNow_ = -1;
    long uploadTotal_ = -1;
    long uploadNow_ = -1;

    OnProgressCallback onUploadProgress_ = nullptr;
    OnProgressCallback onDownloadProgress_ = nullptr;
};

} // namespace OHOS::NetStackExt::Rcp

#endif // REMOTE_COMMUNICATION_PROGRESS_REPORTER_H