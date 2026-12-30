// A thread joined when it's destroyed, as std::jthread does but without a stop token (the older
// libc++ of macOS 15 has no std::jthread).
#pragma once

#include <thread>
#include <utility>

namespace nox {

class JoiningThread {
public:
    template <class Fn>
    explicit JoiningThread(Fn&& fn) : thread_(std::forward<Fn>(fn)) {}

    ~JoiningThread()
    {
        if (thread_.joinable()) {
            thread_.join();
        }
    }

    JoiningThread(const JoiningThread&) = delete;
    JoiningThread& operator=(const JoiningThread&) = delete;
    JoiningThread(JoiningThread&&) noexcept = default;
    JoiningThread& operator=(JoiningThread&&) = delete;

private:
    std::thread thread_;
};

} // namespace nox
