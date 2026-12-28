#pragma once

#include <algorithm>
#include <chrono>
#include <functional>
#include <optional>

namespace diag {

// Whom to ask, and when again. One who answers is asked every `every`. One who does not is asked ever more rarely, each time after
// twice as long, up to `most`: in the car there may be nobody at that address. The first answer brings `every` back.
// `told` hears the first outcome and then each change, not each question.
template <class T> class Asker {
public:
    using Ms = std::chrono::milliseconds;
    Asker(std::function<std::optional<T>()> ask, Ms every, Ms most, std::function<void(bool answers)> told = {})
        : ask_(std::move(ask)), told_(std::move(told)), every_(every), most_(std::max(every, most)), next_(every) {}

    struct Asked { std::optional<T> answer; Ms again; };  // and when to ask again
    Asked ask() {
        auto is = ask_();
        const bool answers = is.has_value();
        if (answers_ != answers && told_) told_(answers);
        answers_ = answers;
        const Ms again = answers ? every_ : next_;
        next_ = answers ? every_ : std::min(next_ * 2, most_);
        return {std::move(is), again};
    }

private:
    const std::function<std::optional<T>()> ask_;
    const std::function<void(bool)> told_;
    const Ms every_, most_;
    Ms next_;
    std::optional<bool> answers_;
};

}  // namespace diag
