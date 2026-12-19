#pragma once

#include <chrono>
#include <condition_variable>
#include <exception>
#include <functional>
#include <future>
#include <memory>
#include <mutex>
#include <queue>
#include <thread>
#include <type_traits>
#include <utility>
#include <vector>

namespace rp::core {

/// Bridges background I/O worker threads with the open.mp main tick thread.
/// Workers never touch game entities; all callbacks run on the main thread via drain().
class AsyncDispatcher {
public:
    explicit AsyncDispatcher(std::size_t workerCount = 4) : stopping_(false) {
        workers_.reserve(workerCount);
        for (std::size_t i = 0; i < workerCount; ++i) {
            workers_.emplace_back([this]() { workerLoop(); });
        }
    }

    /// Receives any exception thrown by a job or callback. Called on the main thread.
    void onError(std::function<void(const char*)> handler) {
        errorHandler_ = std::move(handler);
    }

    ~AsyncDispatcher() {
        stop();
    }

    AsyncDispatcher(const AsyncDispatcher&) = delete;
    AsyncDispatcher& operator=(const AsyncDispatcher&) = delete;

    void stop() {
        {
            std::lock_guard<std::mutex> lock(workMutex_);
            if (stopping_) return;
            stopping_ = true;
        }
        workCv_.notify_all();
        for (auto& t : workers_) {
            if (t.joinable()) t.join();
        }
        workers_.clear();
    }

    /// Runs `work` on a background thread and schedules `onMainTick(result)`
    /// to execute during the next `drain()` call on the game main thread.
    template <typename WorkFn, typename CallbackFn>
    void dispatch(WorkFn&& work, CallbackFn&& onMainTick) {
        using ResultT = std::invoke_result_t<WorkFn>;

        auto task = [w = std::forward<WorkFn>(work),
                     cb = std::forward<CallbackFn>(onMainTick),
                     this]() mutable {
            if constexpr (std::is_void_v<ResultT>) {
                w();
                enqueueMain(std::move(cb));
            } else {
                auto result = w();
                enqueueMain([cb = std::move(cb), res = std::move(result)]() mutable {
                    cb(std::move(res));
                });
            }
        };

        {
            std::lock_guard<std::mutex> lock(workMutex_);
            if (stopping_) return;
            workQueue_.push(std::move(task));
        }
        workCv_.notify_one();
    }

    /// Must be called from the open.mp main tick thread.
    std::size_t drain(std::size_t maxPerTick = 128) {
        std::queue<std::function<void()>> local;
        {
            std::lock_guard<std::mutex> lock(mainMutex_);
            std::size_t count = 0;
            while (!mainQueue_.empty() && count < maxPerTick) {
                local.push(std::move(mainQueue_.front()));
                mainQueue_.pop();
                ++count;
            }
        }

        const std::size_t executed = local.size();
        while (!local.empty()) {
            try {
                local.front()();
            } catch (const std::exception& e) {
                report(e.what());
            } catch (...) {
                report("unknown error");
            }
            local.pop();
        }
        return executed;
    }

private:
    void report(const char* what) {
        if (errorHandler_) errorHandler_(what);
    }

    void enqueueMain(std::function<void()> fn) {
        std::lock_guard<std::mutex> lock(mainMutex_);
        mainQueue_.push(std::move(fn));
    }

    void workerLoop() {
        while (true) {
            std::function<void()> task;
            {
                std::unique_lock<std::mutex> lock(workMutex_);
                workCv_.wait(lock, [this]() { return stopping_ || !workQueue_.empty(); });
                if (stopping_ && workQueue_.empty()) return;
                task = std::move(workQueue_.front());
                workQueue_.pop();
            }
            // An exception escaping a worker thread would terminate the whole server.
            try {
                task();
            } catch (...) {
                enqueueMain([error = std::current_exception()]() { std::rethrow_exception(error); });
            }
        }
    }

    std::function<void(const char*)> errorHandler_;
    std::vector<std::thread> workers_;
    std::queue<std::function<void()>> workQueue_;
    std::mutex workMutex_;
    std::condition_variable workCv_;
    bool stopping_;

    std::queue<std::function<void()>> mainQueue_;
    std::mutex mainMutex_;
};

}  // namespace rp::core
