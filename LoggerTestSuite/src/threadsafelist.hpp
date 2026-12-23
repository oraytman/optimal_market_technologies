#pragma once

#include <cstddef>
#include <list>
#include <mutex>
#include <utility>

template <typename T>
class ThreadSafeList {
    std::list<T> list_;
    mutable std::mutex mtx_;

public:
    template <typename... Args>
    bool try_emplace_back(Args&&... args) {
        std::list<T> node;
        node.emplace_back(std::forward<Args>(args)...);
        std::lock_guard<std::mutex> lock(mtx_);
        list_.splice(list_.end(), node);
        return true;
    }

    void push_back(const T& value) { try_emplace_back(value); }
    void push_back(T&& value) { try_emplace_back(std::move(value)); }

    bool try_pop_front(T& value) {
        std::lock_guard<std::mutex> lock(mtx_);
        if (list_.empty()) return false;
        value = std::move(list_.front());
        list_.pop_front();
        return true;
    }

    void pop_front() {
        std::lock_guard<std::mutex> lock(mtx_);
        if (!list_.empty()) list_.pop_front();
    }

    // Test and remove a matching prefix under one lock.
    template <typename Predicate>
    void pop_front_while(Predicate matches) {
        std::lock_guard<std::mutex> lock(mtx_);
        while (!list_.empty() && matches(list_.front())) list_.pop_front();
    }

    std::size_t size() const {
        std::lock_guard<std::mutex> lock(mtx_);
        return list_.size();
    }
};
