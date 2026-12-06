#ifndef LOGQ_FILE_TASKS_H
#define LOGQ_FILE_TASKS_H

#include <cstddef>
#include <cstdint>
#include <fstream>
#include <functional>
#include <span>
#include <vector>

struct file_task {
    std::size_t file_index;
    std::streamoff begin;
    std::streamoff end;
    bool whole_file;
};

using file_task_handler = std::function<void(std::size_t, const file_task&)>;

std::vector<file_task> make_file_tasks(std::span<const char* const> paths);
void run_file_tasks(std::span<const file_task> tasks, std::uint32_t workers, const file_task_handler& handler);

#endif
