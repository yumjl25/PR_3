#pragma once
#include <unistd.h>
#include "event.hpp"
#include "ringbuffer.hpp"
#include <chrono>
#include <condition_variable>
#include <mutex>
#include <stdexcept>

class EventQueue {
    using Clock = std::chrono::steady_clock;

    struct Item {
        Event event;
        Clock::time_point added;
        std::string removeAfterAck;
    };

    RingBuffer<Item> queue;
    int limit;
    std::chrono::seconds interval;
    std::mutex mutex;
    std::condition_variable changed;

    bool closed = false;
    int pending = 0;

public:
    EventQueue(int capacity, int batchSize, int sendInterval) : queue(capacity), limit(batchSize), interval(sendInterval){
        if (limit < 1 || limit > 100 || sendInterval <= 0)
            throw std::invalid_argument("Invalid batch settings");

        if (capacity < limit) limit = capacity;
    }

    bool push(const Event& event, const std::string& path = ""){
        std::lock_guard<std::mutex> lock(mutex);

        if (closed || !queue.push(Item{event, Clock::now(), path})) return false;
        changed.notify_one();

        return true;
    }

    bool waitBatch(RingBuffer<Event>& out){
        std::unique_lock<std::mutex> lock(mutex);

        if (!out.isEmpty() || out.getCapacity() < limit)
            throw std::invalid_argument("Invalid output buffer");

        changed.wait(lock, [&]{ return closed || !queue.isEmpty(); });
        if (queue.isEmpty()) return false;

        Item item;
        if (!pending){
            queue.get(item);

            changed.wait_until(lock, item.added + interval, [&]{
                return closed || queue.getSize() >= limit;
            });

            pending = queue.getSize() < limit ? queue.getSize() : limit;
        }

        for (int i = 0; i < pending; ++i) {
            queue.peek(i, item);
            out.push(item.event);
        }

        return true;
    }

    bool confirm(){
        std::lock_guard<std::mutex> lock(mutex);
        Item item;

        while (pending > 0){
            queue.get(item);

            if (!item.removeAfterAck.empty() && unlink(item.removeAfterAck.c_str()) != 0) return false;
            queue.pop(item);
            --pending;
        }
        return true;
    }

    void close(){
        std::lock_guard<std::mutex> lock(mutex);
        closed = true;
        changed.notify_all();
    }
};
