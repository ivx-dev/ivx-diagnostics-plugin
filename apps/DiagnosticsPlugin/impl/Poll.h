#pragma once

#include "Asker.h"

#include <chrono>
#include <condition_variable>
#include <functional>
#include <mutex>
#include <optional>
#include <thread>

namespace system_diagnostics {

// Asks somebody again and again on a thread of its own: one who hangs holds up neither the node nor the other sources.
// `most`: one who does not answer is asked ever more rarely, up to this (core/Asker.h); none: evenly. `told` is called on that thread.
template <class T> class Poll {
public:
    explicit Poll(std::function<std::optional<T>()> ask, std::chrono::milliseconds every = std::chrono::seconds(1),
                  std::chrono::milliseconds most = {}, std::function<void(bool answers)> told = {})
        : asker_(std::move(ask), every, most, std::move(told)), every_(every), thread_([this] { run(); }) {}
    ~Poll() {
        {
            const std::lock_guard lock(mutex_);
            over_ = true;
        }
        wake_.notify_all();
        thread_.join();
    }
    // The last answer. None: the last question had none, or it is still waiting for one after three seconds.
    std::optional<T> now() const {
        const std::lock_guard lock(mutex_);
        return std::chrono::steady_clock::now() - at_ < every_ + std::chrono::seconds(3) ? last_ : std::nullopt;
    }

private:
    void run() {
        std::unique_lock lock(mutex_);
        while (!over_) {
            lock.unlock();
            auto is = asker_.ask();
            lock.lock();
            last_ = std::move(is.answer);
            at_ = std::chrono::steady_clock::now();
            wake_.wait_for(lock, is.again, [this] { return over_; });
        }
    }
    diag::Asker<T> asker_;              // of the thread alone
    const std::chrono::milliseconds every_;
    mutable std::mutex mutex_;
    std::condition_variable wake_;
    std::optional<T> last_;
    std::chrono::steady_clock::time_point at_{};
    bool over_ = false;
    std::thread thread_;
};

}  // namespace system_diagnostics
