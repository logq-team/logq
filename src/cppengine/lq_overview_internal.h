#ifndef LOGQ_LQ_OVERVIEW_INTERNAL_H
#define LOGQ_LQ_OVERVIEW_INTERNAL_H

#include "lq_overview.h"
#include "overview.h"

namespace logq
{
// Internal C++ entry for comparing analyzers without changing the C ABI
int32_t overview_with_analyzer(
    const lq_overview_request* request,
    lq_file_stats* results,
    size_t result_capacity,
    overview_analyzer analyzer
);
}

#endif
