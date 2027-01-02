#include "engine/core/side_work.hpp"

#include <algorithm>
#include <atomic>
#include <future>
#include <thread>
#include <vector>

namespace engine
{

void shareWork(std::size_t count, const std::function<void(std::size_t)>& job)
{
    std::atomic<std::size_t> next = 0;
    const auto help = [&]
    {
        for (std::size_t i = next++; i < count; i = next++)
        {
            job(i);
        }
    };
    const unsigned int threads = std::clamp(std::thread::hardware_concurrency() / 2, 1u, 6u);
    std::vector<std::future<void>> helpers;
    for (unsigned int i = 1; i < threads; ++i)
    {
        helpers.push_back(std::async(std::launch::async, help));
    }
    help();
    for (std::future<void>& helper : helpers)
    {
        helper.get();
    }
}

} // namespace engine
