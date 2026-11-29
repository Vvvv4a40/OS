#include <chrono>
#include <condition_variable>
#include <iostream>
#include <memory>
#include <mutex>
#include <thread>
#include <utility>

struct Event {
    int id;
};

class EventMonitor {
public:
    void send(std::unique_ptr<Event> event) {
        std::unique_lock lock(mutex_);
        changed_.wait(lock, [this] { return !pending_; });

        pending_ = std::move(event);
        std::cout << "Sent event " << pending_->id << std::endl;

        lock.unlock();
        changed_.notify_one();
    }

    bool processNext() {
        std::unique_lock lock(mutex_);
        changed_.wait(lock, [this] { return pending_ || closed_; });
        if (!pending_) {
            return false;
        }

        // Keep the lock through processing so the next send cannot be logged first.
        auto event = std::move(pending_);
        std::cout << "Processed event " << event->id << std::endl;

        lock.unlock();
        changed_.notify_one();
        return true;
    }

    void close() {
        std::unique_lock lock(mutex_);
        closed_ = true;
        lock.unlock();
        changed_.notify_one();
    }

private:
    std::mutex mutex_;
    std::condition_variable changed_;
    std::unique_ptr<Event> pending_;
    bool closed_ = false;
};

int main() {
    constexpr int eventCount = 5;
    EventMonitor monitor;

    std::thread producer([&monitor] {
        for (int id = 1; id <= eventCount; ++id) {
            std::this_thread::sleep_for(std::chrono::seconds(1));
            monitor.send(std::make_unique<Event>(Event{id}));
        }
        monitor.close();
    });

    std::thread consumer([&monitor] {
        while (monitor.processNext()) {
        }
    });

    producer.join();
    consumer.join();
}
