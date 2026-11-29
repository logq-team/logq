#include "lq_grep.h"

// Keep the Go CLI linkable until the C++ grep implementation is ready
int32_t lq_grep(const lq_grep_request* request, lq_grep_result* result)
{
    if (result != nullptr)
    {
        *result = {};
    }
    if (request == nullptr || result == nullptr)
    {
        return LQ_CALL_INVALID_ARGUMENT;
    }
    return LQ_CALL_UNSUPPORTED;
}

void lq_grep_free(lq_grep_result* result)
{
    if (result != nullptr)
    {
        *result = {};
    }
}
