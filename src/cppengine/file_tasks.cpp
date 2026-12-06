#include "file_tasks.h"

#include <algorithm>
#include <exception>
#include <filesystem>
#include <limits>
#include <system_error>

using std::current_exception;
using std::error_code;
using std::exception_ptr;
using std::filesystem::file_size;
using std::min;
using std::rethrow_exception;
using std::size_t;
using std::span;
using std::streamoff;
using std::uint32_t;
using std::vector;
using int_limits = std::numeric_limits<int>;
using stream_limits = std::numeric_limits<streamoff>;

namespace {
constexpr streamoff range_size = 8 * 1024 * 1024;
}

vector<file_task> make_file_tasks(span<const char* const> paths)
{
    vector<file_task> tasks;
    for (size_t i = 0; i < paths.size(); ++i)
    {
        error_code error;
        const auto size = file_size(paths[i], error);
        // Leave small files and paths with unknown sizes to the whole file reader
        if (error || size <= range_size || size > stream_limits::max())
        {
            tasks.push_back({i, 0, 0, true});
            continue;
        }
        const streamoff length = static_cast<streamoff>(size);
        for (streamoff begin = 0; begin < length;)
        {
            const streamoff end = begin + min(range_size, length - begin);
            tasks.push_back({i, begin, end, false});
            begin = end;
        }
    }
    return tasks;
}

void run_file_tasks(span<const file_task> tasks, uint32_t workers, const file_task_handler& handler)
{
    if (tasks.empty())
    {
        return;
    }
    // Limit requested threads to the task count and the OpenMP int range
    const int worker_count = static_cast<int>(min<size_t>({workers, tasks.size(), int_limits::max()}));
    exception_ptr failure;
    #pragma omp parallel for num_threads(worker_count) schedule(dynamic, 1)
    for (size_t i = 0; i < tasks.size(); ++i)
    {
        try
        {
            handler(i, tasks[i]);
        }
        catch (...)
        {
            // Rethrow on the calling thread instead of unwinding through OpenMP
            #pragma omp critical(logq_task_failure)
            {
                if (!failure)
                {
                    failure = current_exception();
                }
            }
        }
    }
    if (failure)
    {
        rethrow_exception(failure);
    }
}
