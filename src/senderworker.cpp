#include <cstdio>
#include "senderworker.hpp"
#include "sender.hpp"
#include <chrono>
#include <iostream>
#include <thread>

bool runSender(EventQueue& queue, const AgentConfig& cfg, const std::atomic<bool>& stopping){
    Sender sender(cfg);
    RingBuffer<Event> batch(cfg.batchSize);
    std::string error;

    while (queue.waitBatch(batch)){
        int count = batch.getSize();

        while (!sender.sendBatch(batch, error)){
            std::cerr << error << ", pending: " << count << std::endl;

            if (stopping.load()) return false;
            std::this_thread::sleep_for(std::chrono::seconds(cfg.reconnectInterval));

            if (stopping.load()) return false;
        }
        
        if (!queue.confirm()){ std::perror("pending"); return false; }
        std::cout << "Confirmed: " << count << std::endl;
    }
    return true;
}
