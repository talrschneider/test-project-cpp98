#ifndef WORKER_H
#define WORKER_H

#include "ThreadSafeQueue.h"
#include "ProxySession.h"
#include "MemoryPool.h"
#include <pthread.h>

class Worker {
public:
    Worker(ThreadSafeQueue<int>& new_connections, MemoryPool<ProxySession>& session_pool);
    ~Worker();

    void start();
    void join();
    void stop();

private:
    static void* runStatic(void* arg);
    void run();

    ThreadSafeQueue<int>& new_connections_;
    MemoryPool<ProxySession>& session_pool_;
    
    pthread_t thread_id_;
    int epoll_fd_;
    bool running_;
};

#endif // WORKER_H
