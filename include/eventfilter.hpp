#ifndef EVENTFILTER_HPP
#define EVENTFILTER_HPP

#include "agentconfig.hpp"
#include "event.hpp"

class EventFilter{
public:
    static bool accepts(const Event& event, const AgentConfig& config);
};

#endif