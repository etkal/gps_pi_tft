/*
 * Simple thread pool - replacement for boost::asio thread pools
 *
 * (c) 2026 Erik Tkal
 */

#pragma once

#include <thread>
#include <queue>
#include <mutex>
#include <condition_variable>
#include <functional>
#include <vector>
#include <memory>

class ThreadPool
{
public:
    typedef std::shared_ptr<ThreadPool> Shared;
    
    // Create a thread pool with numWorkers threads
    ThreadPool(size_t numWorkers = 2);
    ~ThreadPool();
    
    // Enqueue a task to be executed by a worker thread
    void Enqueue(std::function<void()> task);
    
    // Shutdown the thread pool (wait for all tasks to complete)
    void Shutdown();
    
    // Check if the pool is still running
    bool IsRunning() const;

private:
    void WorkerLoop();
    
    std::vector<std::thread> m_workers;
    std::queue<std::function<void()>> m_taskQueue;
    std::mutex m_queueMutex;
    std::condition_variable m_cv;
    bool m_bShutdown {false};
};
