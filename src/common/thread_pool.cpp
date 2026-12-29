/*
 * Thread pool implementation
 *
 * (c) 2026 Erik Tkal
 */

#include "thread_pool.h"
#include <iostream>

ThreadPool::ThreadPool(size_t numWorkers)
{
    for (size_t i = 0; i < numWorkers; ++i)
    {
        m_workers.emplace_back([this]() { WorkerLoop(); });
    }
}

ThreadPool::~ThreadPool()
{
    Shutdown();
}

void ThreadPool::Enqueue(std::function<void()> task)
{
    {
        std::unique_lock<std::mutex> lock(m_queueMutex);
        if (m_bShutdown)
        {
            throw std::runtime_error("ThreadPool is shut down");
        }
        m_taskQueue.push(task);
    }
    m_cv.notify_one();
}

void ThreadPool::Shutdown()
{
    {
        std::unique_lock<std::mutex> lock(m_queueMutex);
        m_bShutdown = true;
    }
    m_cv.notify_all();
    
    for (auto& worker : m_workers)
    {
        if (worker.joinable())
        {
            worker.join();
        }
    }
}

bool ThreadPool::IsRunning() const
{
    std::lock_guard<std::mutex> lock(const_cast<std::mutex&>(m_queueMutex));
    return !m_bShutdown;
}

void ThreadPool::WorkerLoop()
{
    while (true)
    {
        std::unique_lock<std::mutex> lock(m_queueMutex);
        m_cv.wait(lock, [this]() { return !m_taskQueue.empty() || m_bShutdown; });
        
        if (m_bShutdown && m_taskQueue.empty())
        {
            break;
        }
        
        if (!m_taskQueue.empty())
        {
            auto task = m_taskQueue.front();
            m_taskQueue.pop();
            lock.unlock();
            
            try
            {
                task();
            }
            catch (const std::exception& e)
            {
                // Log exception but continue processing
                std::cerr << "Exception in thread pool task: " << e.what() << std::endl;
            }
        }
    }
}
