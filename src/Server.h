#ifndef SERVER_H
#define SERVER_H

#include "Worker.h"
#include "ThreadSafeQueue.h"
#include "MemoryPool.h"
#include "ProxySession.h"
#include <vector>
#include <string>

class Server {
public:
    Server(int port, int num_workers);
    ~Server();

    bool start();
    void run();
    void stop();

private:
    int port_;
    int num_workers_;
    int listen_fd_;
    bool running_;

    std::vector<Worker*> workers_;
    std::vector<ThreadSafeQueue<int>*> connection_queues_;
    MemoryPool<ProxySession> session_pool_;
};

#endif // SERVER_H
