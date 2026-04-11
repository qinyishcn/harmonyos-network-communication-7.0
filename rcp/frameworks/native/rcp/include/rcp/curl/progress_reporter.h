/*
 * Copyright (c) Huawei Technologies Co., Ltd. 2024-2025. All rights reserved.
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