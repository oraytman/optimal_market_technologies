#pragma once

#include <atomic>
#include <cstddef>
#include <list>
#include <mutex>
#include <utility>

template <typename T>
class ThreadSafeList {
    std::list<T> list_;
    std::mutex mtx_;
    // Writers hold mtx_. Readers only need the count, never access to nodes.
    std::atomic<std::size_t> count_{0};

    void remove_front_locked() {
        list_.pop_front();
        count_.store(list_.size(), std::memory_order_relaxed);
    }

public:
    template <typename... Args>
    bool try_emplace_back(Args&&... args) {
        std::list<T> node;
        node.emplace_back(std::forward<Args>(args)...);
        std::lock_guard<std::mutex> lock(mtx_);
        list_.splice(list_.end(), node);
        count_.store(list_.size(), std::memory_order_relaxed);
        return true;
    }

    void push_back(const T& value) { try_emplace_back(value); }
    void push_back(T&& value) { try_emplace_back(std::move(value)); }

    bool try_pop_front(T& value) {
        std::lock_guard<std::mutex> lock(mtx_);
        if (list_.empty()) return false;
        value = std::move(list_.front());
        remove_front_locked();
        return true;
    }

    void pop_front() {
        std::lock_guard<std::mutex> lock(mtx_);
        if (!list_.empty()) remove_front_locked();
    }

    // Test and remove a matching prefix under one lock.
    template <typename Predicate>
    void pop_front_while(Predicate matches) {
        std::lock_guard<std::mutex> lock(mtx_);
        while (!list_.empty() && matches(list_.front())) remove_front_locked();
    }

    std::size_t size() const noexcept {
        return count_.load(std::memory_order_relaxed);
    }
};
