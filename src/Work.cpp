#include "Work.h"

#include <mutex>
#include <vector>

namespace EAT::Work
{
    namespace
    {
        std::mutex                         g_lock;
        std::vector<std::function<void()>> g_queue;
    }

    void Push(std::function<void()> a_work)
    {
        std::scoped_lock l(g_lock);
        g_queue.push_back(std::move(a_work));
    }

    void Drain()
    {
        std::vector<std::function<void()>> work;
        {
            std::scoped_lock l(g_lock);
            work.swap(g_queue);
        }
        for (auto& item : work)
            item();
    }

    void Clear()
    {
        std::scoped_lock l(g_lock);
        g_queue.clear();
    }
}
