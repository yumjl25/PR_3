#include "server.hpp"
#include "protocol.hpp"
#include "requesthandler.hpp"
#include <iostream>
#include <string>
#include <cerrno>
#include <sys/socket.h>
#include <netinet/in.h>
#include <unistd.h>
#include <chrono>
#include <exception>
#include <csignal>
#include <poll.h>

using namespace std;

static volatile sig_atomic_t stopRequested = 0;

static void signalHandler(int signal){
    if (signal == SIGINT || signal == SIGTERM){
        stopRequested = 1;
    }
}

Server::Server(uint16_t port, Schema* schema, Storage* storage) : serverSocket(-1), port(port), schema(schema), storage(storage), running(false), writeRunning(false) {
    for (int i = 0; i < WORKER_COUNT; i++){
        activeSocket[i] = -1;
    }
}

Server::~Server(){
    stopWorkers();

    if (serverSocket != -1){
        close(serverSocket);
    }
}

bool Server::start(){
    serverSocket = socket(AF_INET, SOCK_STREAM, 0);
    if (serverSocket == -1){
        cerr << "Socket creation failed" << endl;
        return false;
    }

    int opt = 1;

    if (setsockopt(serverSocket, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt)) == -1){
        cerr << "Setsockopt failed" << endl;
        return false;
    }

    sockaddr_in address{};

    address.sin_family = AF_INET;
    address.sin_addr.s_addr = htonl(INADDR_ANY);
    address.sin_port = htons(port);

    if (bind(serverSocket, reinterpret_cast<sockaddr*>(&address), sizeof(address)) == -1){
        cerr << "Bind failed" << endl;
        return false;
    }

    if (listen(serverSocket, 10) == -1){
        cerr << "Listen failed" << endl;
        return false;
    }

    cout << "Server started on port " << port << endl;
    return true;
}

void Server::run(){
    struct sigaction action{};

    action.sa_handler = signalHandler;
    sigemptyset(&action.sa_mask);
    action.sa_flags = 0;

    if (sigaction(SIGINT, &action, nullptr) == -1 || sigaction(SIGTERM, &action, nullptr) == -1){
        cerr << "Failed to register signal handlers" << endl;
        return;
    }

    {
        lock_guard<mutex> lock(queueMutex);
        running = true;
    }

    {
        lock_guard<mutex> lock(writeQueueMutex);
        writeRunning = true;
    }

    writeWorkers = thread(&Server::writeWorkerLoop, this);

    for (int i = 0; i < WORKER_COUNT; i++){
        workers[i] = thread(&Server::workerLoop, this, i);
    }

    cout << "Worker pool started" << endl;
    cout << "Write worker started" << endl;

    while(!stopRequested){
        pollfd descriptor{};

        descriptor.fd = serverSocket;
        descriptor.events = POLLIN;

        int result = poll(&descriptor, 1, 500);

        if (result == -1){
            if (errno == EINTR) continue;

            cerr << "Poll failed" << endl;
            break;
        }

        if (stopRequested) break;

        if (result == 0) continue;

        if (descriptor.revents & (POLLERR | POLLHUP | POLLNVAL)){
            cerr << "Server socket error" << endl;
            break;
        }

        if (!(descriptor.revents & POLLIN)) continue;
        int clientSocket = accept(serverSocket, nullptr, nullptr);

        if (clientSocket == -1){
            if (errno == EINTR){
                continue;
            }
            cerr << "Accepted failed" << endl;
            break;
        }

        cout << "Client connected. Socket ID: " << clientSocket << endl;


        {
            lock_guard<mutex> lock(queueMutex);
            connectionQueue.push(clientSocket);
        }


        queueCondition.notify_one();
    }
    cout << "Server stopping" << endl;

    stopWorkers();

    cout << "Server stopped" << endl;
}

void Server::handleClient(int clientSocket){
    if (!Protocol::setTimeout(clientSocket, 120)){
        cerr << "Failed to set socket timeout" << endl;
        return;
    }
    string message;

    while(Protocol::receiveMessage(clientSocket, message)){
        cout << "Message received: " << message << endl;

        string response;

        if (isWriteRequest(message)){
            response = executeWriteRequest(message);
        }
        else{
            response = executeRequest(message);
        }

        if (!Protocol::sendMessage(clientSocket, response)){
            cerr << "Send failed" << endl;
            break;
        }
    }

    cout << "Client disconnected" << endl;
}

void Server::workerLoop(int workerIndex){
    while(true){
        int clientSocket;
        {
            unique_lock<mutex> lock(queueMutex);
            queueCondition.wait(lock, [this](){
                return !connectionQueue.isEmpty() || !running;
            });

            if (!running){
                return;
            }

            if (!connectionQueue.pop(clientSocket)){
                continue;
            }
            activeSocket[workerIndex] = clientSocket;
        }

        handleClient(clientSocket);

        {
            lock_guard<mutex> lock(queueMutex);
            close(clientSocket);
            activeSocket[workerIndex] = -1;
        }
    }
    
}

void Server::stopWorkers(){
    {
        lock_guard<mutex> lock(queueMutex);
        running = false;
        int clientSocket;
        while(connectionQueue.pop(clientSocket)){
            close(clientSocket);
        }

        for (int i = 0; i < WORKER_COUNT; i++){
            if (activeSocket[i] != -1){
                shutdown(activeSocket[i], SHUT_RDWR);
            }
        }
    }
    queueCondition.notify_all();

    for (int i = 0; i < WORKER_COUNT; i++){
        if (workers[i].joinable()){
            workers[i].join();
        }
    }
    stopWriteWorker();
}

bool Server::isWriteRequest(const string& message){
    JsonValue* root = JsonParser::parse(message);
    if (root == nullptr) return false;

    JsonValue* operation = root->find("operation");
    bool result = !operation && root->find("events");

    if (operation != nullptr && operation->getType() == JSON_STRING){
        string op = operation->getValue();
        result = op == "insert" || op == "delete" || op == "update";
    }

    delete root;
    return result;
}

string Server::executeWriteRequest(const string& message){
    WriteRequest request(message);

    {
        lock_guard<mutex> lock(writeQueueMutex);

        if (!writeRunning){
            RequestHandler handler(schema, storage);
            return handler.createResponse(false, "Write worker stopped");
        }

        writeQueue.push(&request);
    }

    writeQueueCondition.notify_one();
    unique_lock<mutex> lock(request.mutex);
    request.condition.wait(lock, [&request](){
        return request.completed;
    });
    return request.response;
}

void Server::writeWorkerLoop(){
    RequestHandler handler(schema, storage);

    while(true){
        WriteRequest* request = nullptr;

        {
            unique_lock<mutex> lock(writeQueueMutex);
            writeQueueCondition.wait(lock, [this](){
                return !writeQueue.isEmpty() || !writeRunning;
            });

            if (!writeRunning && writeQueue.isEmpty()){
                return;
            }
            if (!writeQueue.pop(request)){
                continue;
            }
        }


        string response = executeRequest(request->request);

        {
            lock_guard<mutex> lock(request->mutex);
            request->response = response;
            request->completed = true;
            request->condition.notify_one();
        }
    }
}

void Server::stopWriteWorker(){
    {
        lock_guard<mutex> lock(writeQueueMutex);
        writeRunning = false;
    }

    writeQueueCondition.notify_all();

    if (writeWorkers.joinable()){
        writeWorkers.join();
    }
}

string Server::executeRequest(const string& message){
    RequestHandler handler(schema, storage);

    try{
        unique_lock<timed_mutex> lock(databaseMutex, defer_lock);

        if (!lock.try_lock_for(chrono::seconds(5))){
            return handler.createResponse(false, "Database lock timeout");
        }

        return handler.handleRequest(message);
    }
    catch (const exception& e){
        return handler.createResponse(false, e.what());
    }
    catch (...){
        return handler.createResponse(false, "Unknown server error");
    }
}



