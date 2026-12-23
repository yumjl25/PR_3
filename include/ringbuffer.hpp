#ifndef RINGBUFFER_HPP
#define RINGBUFFER_HPP

#include <stdexcept>

template <typename T>
class RingBuffer{
private:
    T* data;
    int capacity;
    int head;
    int tail;
    int size;
    
public:
    explicit RingBuffer(int capacity) : data(nullptr), capacity(capacity), head(0), tail(0), size(0){
        if (capacity <= 0){
            throw std::invalid_argument("RingBuffer capacity must be positive");
        }
        data = new T[capacity];
    }

    ~RingBuffer(){
        delete[] data;
    }

    RingBuffer(const RingBuffer&) = delete;
    RingBuffer& operator=(const RingBuffer&) = delete;

    bool push(const T& value){
        if (isFull()) return false;

        data[tail] = value;
        tail = (tail + 1) % capacity;
        size++;
        return true;
    }

    bool get(T& out) const {
        if (isEmpty()) return false;
        out = data[head];
        return true;
    }

    bool pop(T& out){
        if (!get(out)) return false;

        head = (head + 1) % capacity;
        size--;
        return true;
    }

    bool isEmpty() const {
        return size == 0;
    }

    bool isFull() const {
        return size == capacity;
    }

    int getSize() const {
        return size;
    }

    int getCapacity() const {
        return capacity;
    }

    bool peek(int offset, T& out) const{
    if (offset < 0 || offset >= size){
        return false;
    }

    out = data[(head + static_cast<unsigned>(offset)) % capacity];

    return true;
}
};

#endif