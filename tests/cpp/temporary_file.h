#ifndef LOGQ_TEST_TEMPORARY_FILE_H
#define LOGQ_TEST_TEMPORARY_FILE_H

#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <stdexcept>
#include <string>
#include <unistd.h>

class temporary_file {
public:
    temporary_file()
    {
        char name[]{"/tmp/logq-test-XXXXXX"};
        const int fd = mkstemp(name);
        if (fd == -1)
        {
            throw std::runtime_error("can't create temporary file");
        }
        close(fd);
        path = name;
    }

    ~temporary_file()
    {
        std::remove(path.c_str());
    }

    void write(const std::string& content)
    {
        std::ofstream file(path, std::ios::binary | std::ios::trunc);
        file.write(content.data(), content.size());
        file.close();
        if (!file)
        {
            throw std::runtime_error("can't write temporary file");
        }
    }

    std::string path;
};

#endif
