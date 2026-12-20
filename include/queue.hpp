#ifndef QUEUE_H
#define QUEUE_H

template <typename T>
class Queue{
private:
    struct QNode{
        T data;
        QNode* next;

        explicit QNode(const T& val) : data(val), next(nullptr) {}
    };

    QNode* head;
    QNode* tail;
    int size;

public:
    Queue() : head(nullptr), tail(nullptr), size(0) {}

    ~Queue(){
        while (head != nullptr){
            QNode* temp = head;
            head = temp->next;
            delete temp;
        }
    }

    Queue(const Queue&) = delete;
    Queue& operator=(const Queue&) = delete;

    void push(const T& value){
        QNode* node = new QNode(value);

        if (tail != nullptr){
            tail->next = node;
        }else{
            head = node;
        }

        tail = node;
        size++;
    }

    bool pop(T& out){
        if (head == nullptr) return false;

        QNode* old = head;
        out = old->data;
        head = old->next;

        if (head == nullptr){
            tail = nullptr;
        }

        delete old;
        size--;
        return true;
    }

    bool get(T& out) const{
        if (head == nullptr) return false;

        out = head->data;
        return true;
    }

    bool isEmpty() const{
        return head == nullptr;
    }

    int getSize() const{
        return size;
    }
};

#endif