#include "senderworker.hpp"
#include "protocol.hpp"
#include <arpa/inet.h>
#include <unistd.h>
#include <thread>
#include <cassert>
#include <iostream>

int main(){
    int server = socket(AF_INET, SOCK_STREAM, 0);
    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    socklen_t len = sizeof(addr);
    assert(bind(server, (sockaddr*)&addr, len) == 0);
    assert(getsockname(server, (sockaddr*)&addr, &len) == 0);
    assert(listen(server, 2) == 0);

    AgentConfig cfg;
    cfg.agentId = "test";
    cfg.port = ntohs(addr.sin_port);
    cfg.batchSize = 2;
    cfg.sendInterval = 1;
    cfg.reconnectInterval = 1;
    EventQueue queue(3, cfg.batchSize, cfg.sendInterval);
    std::atomic<bool> stopping{false};
    bool ok = false;
    std::thread worker([&]{
        ok = runSender(queue, cfg, stopping);
    });

    Event event;
    event.rawLog = "marker-A";
    assert(queue.push(event));
    event.rawLog = "marker-B";
    assert(queue.push(event));
    auto receive = [](int fd){
        std::string packet;
        assert(Protocol::receiveMessage(fd, packet));
        return packet.substr(packet.find("\"events\""));
    };
    int fd = accept(server, nullptr, nullptr);
    auto first = receive(fd);
    assert(first.find("marker-A") < first.find("marker-B"));
    assert(first.find("marker-B") != std::string::npos);
    close(fd); // Потеряли ответ сервера
    event.rawLog = "marker-C";
    assert(queue.push(event));
    fd = accept(server, nullptr, nullptr);
    assert(receive(fd) == first);
    assert(Protocol::sendMessage(fd, R"({"status":"success","count":2})"));
    auto last = receive(fd);
    assert(last.find("marker-C") != std::string::npos);
    assert(last.find("marker-A") == std::string::npos);
    assert(Protocol::sendMessage(fd, R"({"status":"success","count":1})"));
    queue.close();
    worker.join();
    assert(ok);
    close(fd);
    close(server);
    std::cout << "Worker retry OK\n";
}