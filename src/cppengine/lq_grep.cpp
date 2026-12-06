#include "lq_grep.h"
#include "grep.h"
#include "file_tasks.h"

#include <algorithm>
#include <cstring>
#include <memory>
#include <stdexcept>
#include <utility>

using logq::literal_matcher;
using std::ifstream;
using std::ios;
using std::make_unique;
using std::memchr;
using std::min;
using std::move;
using std::runtime_error;
using std::size_t;
using std::span;
using std::string;
using std::uint64_t;
using std::vector;

namespace {

struct grep_storage {
    vector<lq_grep_file_stats> files;
    vector<grep_file_result> file_results;
    vector<lq_grep_match> matches;
};

int32_t validate_request(const lq_grep_request* request)
{
    if (request == nullptr || request->workers == 0
        || request->pattern_count == 0 || request->patterns == nullptr
        || (request->count_only != 0 && request->count_only != 1)
        || (!request->count_only && request->max_matches == 0)
        || (request->file_count > 0 && request->paths == nullptr))
    {
        return LQ_CALL_INVALID_ARGUMENT;
    }
    for (size_t i = 0; i < request->file_count; ++i)
    {
        if (request->paths[i] == nullptr)
        {
            return LQ_CALL_INVALID_ARGUMENT;
        }
    }
    for (size_t i = 0; i < request->pattern_count; ++i)
    {
        const lq_pattern& pattern = request->patterns[i];
        if (pattern.length > 0
            && (pattern.data == nullptr || memchr(pattern.data, '\n', pattern.length) != nullptr))
        {
            return LQ_CALL_INVALID_ARGUMENT;
        }
    }
    return LQ_CALL_OK;
}

grep_file_result process_file(
    const char* path,
    const literal_matcher& matcher,
    bool count_only,
    uint64_t match_limit,
    lq_grep_file_stats& stats,
    const file_task* task = nullptr
)
{
    ifstream file(path, ios::binary);
    if (!file.is_open())
    {
        stats = {0, 0, LQ_FILE_OPEN_ERROR};
        return {};
    }
    try
    {
        grep_file_result result = task == nullptr || task->whole_file
            ? grep_file(file, matcher, count_only, match_limit)
            : grep_file_range(file, task->begin, task->end, matcher, count_only, match_limit);
        stats = {result.lines, result.matching_lines, LQ_FILE_OK};
        return result;
    }
    catch (const runtime_error&)
    {
        stats = {0, 0, LQ_FILE_READ_ERROR};
        return {};
    }
}

void process_sequential(const lq_grep_request& request, const literal_matcher& matcher, grep_storage& storage)
{
    uint64_t remaining = request.max_matches;
    for (size_t i = 0; i < request.file_count; ++i)
    {
        grep_file_result& part = storage.file_results[i];
        part = process_file(request.paths[i], matcher, request.count_only, remaining, storage.files[i]);
        remaining -= part.matches.size();
    }
}

void process_parallel(const lq_grep_request& request, const literal_matcher& matcher, grep_storage& storage)
{
    const vector<file_task> tasks = make_file_tasks({request.paths, request.file_count});
    vector<lq_grep_file_stats> counts(tasks.size());
    // Count first so text quotas can follow input order rather than thread completion order
    run_file_tasks(tasks, request.workers, [&](size_t i, const file_task& task)
    {
        process_file(request.paths[task.file_index], matcher, true, 0, counts[i], &task);
    });

    uint64_t remaining = request.max_matches;
    size_t first = 0;
    for (size_t file_index = 0; file_index < request.file_count; ++file_index)
    {
        size_t end = first;
        while (end < tasks.size() && tasks[end].file_index == file_index)
        {
            ++end;
        }
        lq_grep_file_stats& total = storage.files[file_index];
        for (size_t i = first; i < end; ++i)
        {
            if (counts[i].status != LQ_FILE_OK)
            {
                total = {0, 0, counts[i].status};
                break;
            }
            total.lines += counts[i].lines;
            total.matching_lines += counts[i].matching_lines;
        }
        if (total.status == LQ_FILE_OK && !request.count_only && remaining > 0 && total.matching_lines > 0)
        {
            vector<grep_file_result> parts(end - first);
            vector<uint64_t> quotas(end - first);
            uint64_t budget = remaining;
            for (size_t i = first; i < end; ++i)
            {
                quotas[i - first] = min(budget, counts[i].matching_lines);
                budget -= quotas[i - first];
            }
            const span<const file_task> file_tasks = span<const file_task>(tasks).subspan(first, end - first);
            // A failed collection must not consume the budget of later files
            run_file_tasks(file_tasks, request.workers, [&](size_t local, const file_task& task)
            {
                if (quotas[local] > 0)
                {
                    parts[local] = process_file(request.paths[file_index], matcher, false,
                        quotas[local], counts[first + local], &task);
                }
            });
            for (size_t i = first; i < end; ++i)
            {
                if (counts[i].status != LQ_FILE_OK)
                {
                    total = {0, 0, counts[i].status};
                    break;
                }
            }
            if (total.status == LQ_FILE_OK)
            {
                uint64_t line_offset = 0;
                auto& matches = storage.file_results[file_index].matches;
                for (size_t i = first; i < end; ++i)
                {
                    for (grep_match& match : parts[i - first].matches)
                    {
                        match.line_number += line_offset;
                        matches.push_back(move(match));
                    }
                    line_offset += counts[i].lines;
                }
                remaining -= matches.size();
            }
        }
        first = end;
    }
}

}

int32_t lq_grep(const lq_grep_request* request, lq_grep_result* result)
{
    if (result == nullptr)
    {
        return LQ_CALL_INVALID_ARGUMENT;
    }
    *result = {};
    const int32_t status = validate_request(request);
    if (status != LQ_CALL_OK)
    {
        return status;
    }
    try
    {
        vector<string> patterns;
        patterns.reserve(request->pattern_count);
        for (size_t i = 0; i < request->pattern_count; ++i)
        {
            const lq_pattern& pattern = request->patterns[i];
            patterns.emplace_back(pattern.length == 0 ? "" : pattern.data, pattern.length);
        }
        // The scalar substring search was faster on the measured grep workload
        const literal_matcher matcher(move(patterns));
        auto storage = make_unique<grep_storage>();
        storage->files.resize(request->file_count);
        storage->file_results.resize(request->file_count);
        if (request->workers == 1)
        {
            process_sequential(*request, matcher, *storage);
        }
        else
        {
            process_parallel(*request, matcher, *storage);
        }
        bool truncated = false;
        // Build views only after all owning strings have reached their final locations
        for (size_t i = 0; i < request->file_count; ++i)
        {
            truncated = truncated || (!request->count_only
                && storage->file_results[i].matches.size() < storage->files[i].matching_lines);
            for (const grep_match& match : storage->file_results[i].matches)
            {
                storage->matches.push_back({i, match.line_number, match.text.data(), match.text.size()});
            }
        }
        result->files = storage->files.data();
        result->file_count = storage->files.size();
        result->matches = storage->matches.data();
        result->match_count = storage->matches.size();
        result->truncated = truncated;
        result->internal = storage.release();
        return LQ_CALL_OK;
    }
    catch (...)
    {
        return LQ_CALL_INTERNAL_ERROR;
    }
}

void lq_grep_free(lq_grep_result* result)
{
    if (result != nullptr)
    {
        delete static_cast<grep_storage*>(result->internal);
        *result = {};
    }
}
