#include <chrono>
#include <condition_variable>
#include <iostream>
#include <memory>
#include <mutex>
#include <thread>
#include <utility>

using namespace std;

struct Event {
    int id;
};

class EventMonitor {
public:
    void send(unique_ptr<Event> event) {
        unique_lock lock(mutex_);
        changed_.wait(lock, [this] { return !pending_; });

        pending_ = move(event);
        cout << "Sent event " << pending_->id << endl;

        lock.unlock();
        changed_.notify_one();
    }

    bool processNext() {
        unique_lock lock(mutex_);
        changed_.wait(lock, [this] { return pending_ || closed_; });
        if (!pending_) {
            return false;
        }

        // Keep the lock through processing so the next send cannot be logged first.
        auto event = move(pending_);
        cout << "Processed event " << event->id << endl;

        lock.unlock();
        changed_.notify_one();
        return true;
    }

    void close() {
        unique_lock lock(mutex_);
        closed_ = true;
        lock.unlock();
        changed_.notify_one();
    }

private:
    mutex mutex_;
    condition_variable changed_;
    unique_ptr<Event> pending_;
    bool closed_ = false;
};

int main() {
    constexpr int eventCount = 5;
    EventMonitor monitor;

    thread producer([&monitor] {
        for (int id = 1; id <= eventCount; ++id) {
            this_thread::sleep_for(chrono::seconds(1));
            monitor.send(make_unique<Event>(Event{id}));
        }
        monitor.close();
    });

    thread consumer([&monitor] {
        while (monitor.processNext()) {
        }
    });

    producer.join();
    consumer.join();
}
