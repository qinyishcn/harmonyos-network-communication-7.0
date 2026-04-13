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

#include "rcp/curl/progress_reporter.h"

#include "rcp_native_log.h"
#include "rcp/http_options.h"
#include <string>

namespace OHOS::NetStackExt::Rcp {

static inline bool HasToCallDownloadCallback(const std::string &requestMethod)
{
    return requestMethod != HttpMethod::HEAD;
}

static inline bool HasToCallUploadCallback(const std::shared_ptr<RequestContent> &requestContent)
{
    return requestContent != nullptr;
}

ProgressReporter::ProgressReporter(const HttpEventsHandler &eventsHandler, const std::string &requestMethod,
                                   const std::shared_ptr<RequestContent> &requestContent)
    : onUploadProgress_(HasToCallUploadCallback(requestContent) ? eventsHandler.onUploadProgress : nullptr),
      onDownloadProgress_(HasToCallDownloadCallback(requestMethod) ? eventsHandler.onDownloadProgress : nullptr)
{
}

void ProgressReporter::ReportProgress(long downloadTotal, long downloadNow, long uploadTotal, long uploadNow)
{
    if (!onDownloadProgress_ && !onUploadProgress_) {
        return;
    }

    bool reportUploadProgress = false;
    bool reportDownloadProgress = false;
    if (firstCall_) {
        firstCall_ = false;
        reportDownloadProgress = true;
        reportUploadProgress = true;
    } else {
        reportDownloadProgress = downloadNow != downloadNow_ || downloadTotal != downloadTotal_;
        reportUploadProgress = uploadNow != uploadNow_ || uploadTotal != uploadTotal_;
    }

    if (reportDownloadProgress) {
        downloadTotal_ = downloadTotal;
        downloadNow_ = downloadNow;
    }
    if (reportUploadProgress) {
        uploadTotal_ = uploadTotal;
        uploadNow_ = uploadNow;
    }

    reportDownloadProgress = reportDownloadProgress && downloadTotal != 0 && downloadNow != 0;
    if (onDownloadProgress_ && reportDownloadProgress) {
        RCP_LOGD("Report Download Progress %{public}ld %{public}ld", downloadTotal, downloadNow);
        onDownloadProgress_(downloadTotal, downloadNow);
    }

    reportUploadProgress = reportUploadProgress && uploadTotal != 0 && uploadNow != 0;
    if (onUploadProgress_ && reportUploadProgress) {
        RCP_LOGD("Report Upload Progress %{public}ld %{public}ld", uploadTotal, uploadNow);
        onUploadProgress_(uploadTotal, uploadNow);
    }
}

void ProgressReporter::ReportProgress(long downloadNow)
{
    ReportProgress(downloadTotal_, downloadNow, uploadTotal_, uploadNow_);
}

} // namespace OHOS::NetStackExt::Rcp
