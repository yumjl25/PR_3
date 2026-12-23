#pragma once

#include "agentconfig.hpp"
#include "eventqueue.hpp"

#include <atomic>

bool runSender(EventQueue& queue, const AgentConfig& cfg, const std::atomic<bool>& stopping);