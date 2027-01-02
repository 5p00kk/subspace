#pragma once

#include <chrono>
#include <cstddef>
#include <functional>
#include <future>

namespace engine
{

// Does a number of independent jobs on a few threads, and returns once all are done. Leaves some of the processor for drawing.
// "job" gets the number of the job, from 0. It is called from several threads at once.
void shareWork(std::size_t count, const std::function<void(std::size_t)>& job);

// Whether another thread is done with something, or was never asked for it.
template <typename T>
bool isMade(const std::future<T>& thing)
{
    return !thing.valid() || thing.wait_for(std::chrono::seconds(0)) == std::future_status::ready;
}

} // namespace engine
