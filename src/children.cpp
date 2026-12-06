#include "app.h"

#include <ctime>
#include <mutex>

namespace
{
std::vector<ChildProcessEntry> children;
std::mutex children_mutex;

std::string now_text()
{
    std::time_t value = std::time(nullptr);
    std::tm local = *std::localtime(&value);
    char buffer[32] = {0};
    std::strftime(buffer, sizeof(buffer), "%d.%m.%Y %H:%M:%S", &local);
    return buffer;
}
}

void child_process_start(unsigned long pid, const std::string& name)
{
    std::lock_guard<std::mutex> lock(children_mutex);
    ChildProcessEntry entry;
    entry.pid = pid;
    entry.name = name;
    entry.started = now_text();
    entry.state = "работает";
    children.push_back(entry);
}

void child_process_finish(unsigned long pid, bool unexpected)
{
    std::lock_guard<std::mutex> lock(children_mutex);
    for (auto& entry : children)
    {
        if (entry.pid == pid && entry.state == "работает")
        {
            entry.state = unexpected ? "завершён аварийно" : "завершён";
        }
    }
}

std::vector<ChildProcessEntry> child_process_list()
{
    std::lock_guard<std::mutex> lock(children_mutex);
    std::vector<ChildProcessEntry> result = children;
    for (auto& entry : result)
    {
        if (entry.state != "работает")
        {
            continue;
        }
        std::string name;
        unsigned long long memory = 0;
        unsigned long long cpu = 0;
        bool alive = false;
        if (!platform_process_info(entry.pid, name, memory, cpu, alive) || !alive)
        {
            entry.state = "завершён";
            continue;
        }
        entry.memory_bytes = memory;
        entry.cpu_ms = cpu;
    }
    return result;
}
