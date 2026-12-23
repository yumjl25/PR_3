#include "eventqueue.hpp"
#include <cassert>
#include <iostream>
#include <thread>
using namespace std::chrono;
int main() {
    Event a,b,c,t;
    a.process="A"; b.process="B"; c.process="C";
    EventQueue q(3,2,10);
    RingBuffer<Event> batch(2), retry(2);
    std::thread sender([&]{
        assert(q.waitBatch(batch));
        assert(batch.getSize()==2);
    });
    assert(q.push(a)); assert(q.push(b));
    sender.join();
    assert(q.push(c)); assert(!q.push(c));
    // Имитируем потерянный ответ сервера.
    assert(q.waitBatch(retry));
    assert(retry.pop(t) && t.process=="A");
    assert(retry.pop(t) && t.process=="B");
    q.confirm();
    q.close();
    assert(q.waitBatch(retry) && retry.pop(t) && t.process=="C");
    q.confirm();
    assert(!q.waitBatch(retry));
    std::cout << "Batch, retry, overflow, close OK\n";
    EventQueue timer(3,2,1);
    auto start=steady_clock::now();
    assert(timer.push(a));
    assert(timer.waitBatch(retry) && retry.getSize()==1);
    auto elapsed=steady_clock::now()-start;
    assert(elapsed>=seconds(1));
    std::cout<<"Timer OK "<<duration_cast<milliseconds>(elapsed).count()<<" ms\n";
}