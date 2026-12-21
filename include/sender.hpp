#ifndef SENDER_HPP
#define SENDER_HPP

#include "agentconfig.hpp"
#include "client.hpp"
#include "ringbuffer.hpp"
#include "event.hpp"

class Sender{
private:
    Client client;
    std::string agentId;
    int batchSize;
    int reconnectInterval;

    std::string buildPacket(const RingBuffer<Event>& buffer, int count) const;
    bool checkResponse(const std::string& response, int count, std::string& error) const;
public:
    explicit Sender(const AgentConfig& config);
    bool sendBatch(RingBuffer<Event>& buffer, std::string& error);
};

#endif