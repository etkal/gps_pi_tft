/*
 * Async task interface - replacement for boost::asio
 *
 * Provides a common interface for asynchronous operations without boost dependency
 * (c) 2026 Erik Tkal
 */

#pragma once

#include <memory>
#include <functional>

// Interface for asynchronous tasks that need periodic DoWork() calls
class IAsyncTask
{
public:
    typedef std::shared_ptr<IAsyncTask> Shared;
    
    virtual ~IAsyncTask() = default;
    
    // Called to initialize the task
    virtual void Start() = 0;
    
    // Called to stop the task
    virtual void Stop() = 0;
    
    // Called periodically from main loop for non-blocking work
    virtual void DoWork() = 0;
    
    // Get whether the task is still running
    virtual bool IsRunning() const = 0;
};
