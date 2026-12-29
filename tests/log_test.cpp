#ifdef NDEBUG
constexpr bool debugEnabled = false;
#undef NDEBUG
#else
constexpr bool debugEnabled = true;
#endif

#include "log.h"

#include <cassert>
#include <cstdio>
#include <regex>
#include <set>
#include <sstream>
#include <string>
#include <thread>
#include <unistd.h>
#include <vector>

int main()
{
    FILE* capture = std::tmpfile();
    assert(capture);
    std::fflush(stdout);
    int savedStdout = dup(fileno(stdout));
    assert(savedStdout >= 0);
    assert(dup2(fileno(capture), fileno(stdout)) >= 0);

    std::vector<std::thread> threads;
    for (int worker = 0; worker < 4; ++worker)
    {
        threads.emplace_back([worker]() {
            for (int i = 0; i < 50; ++i)
                LogInfo("worker-" + std::to_string(worker) + "-" + std::to_string(i));
        });
    }
    for (auto& thread : threads)
        thread.join();
    LogInfoD("debug-message");

    assert(std::fflush(stdout) == 0);
    assert(dup2(savedStdout, fileno(stdout)) >= 0);
    close(savedStdout);
    std::rewind(capture);
    std::string output;
    char buffer[1024];
    size_t count;
    while ((count = std::fread(buffer, 1, sizeof(buffer), capture)) != 0)
        output.append(buffer, count);
    assert(!std::ferror(capture));
    std::fclose(capture);

    const std::regex prefix(R"(^<[^>]+>\[(UP )?[0-9]{2,}:[0-9]{2}:[0-9]{2}\.[0-9]{3}\] )");
    std::istringstream lines(output);
    std::set<std::string> messages;
    std::string line;
    while (std::getline(lines, line))
    {
        std::smatch match;
        assert(std::regex_search(line, match, prefix));
        assert(messages.insert(line.substr(match.length())).second);
    }
    assert(messages.size() == 200 + (debugEnabled ? 1 : 0));
    for (int worker = 0; worker < 4; ++worker)
        for (int i = 0; i < 50; ++i)
            assert(messages.count("worker-" + std::to_string(worker) + "-" + std::to_string(i)) == 1);
    assert(messages.count("debug-message") == (debugEnabled ? 1 : 0));
}
