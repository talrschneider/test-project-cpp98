#include "Worker.h"
#include "Logger.h"
#include <sys/epoll.h>
#include <unistd.h>
#include <cstddef>
#include <vector>

const int MAX_EVENTS = 10000;

Worker::Worker(ThreadSafeQueue<int>& new_connections, MemoryPool<ProxySession>& session_pool)
    : new_connections_(new_connections), session_pool_(session_pool), epoll_fd_(-1), running_(false) {
}

Worker::~Worker() {
    stop();
    if (epoll_fd_ >= 0) {
        close(epoll_fd_);
    }
}

void Worker::start() {
    epoll_fd_ = epoll_create(MAX_EVENTS);
    if (epoll_fd_ < 0) {
        LOG_ERROR("Failed to create epoll instance in worker");
        return;
    }
    running_ = true;
    pthread_create(&thread_id_, NULL, runStatic, this);
}

void Worker::join() {
    if (running_) {
        pthread_join(thread_id_, NULL);
    }
}

void Worker::stop() {
    running_ = false;
}

void* Worker::runStatic(void* arg) {
    static_cast<Worker*>(arg)->run();
    return NULL;
}

void Worker::run() {
    struct epoll_event events[MAX_EVENTS];

    while (running_) {
        // Poll for new connections from the Acceptor
        int new_fd;
        while (new_connections_.pop(new_fd)) {
            ProxySession* session = session_pool_.allocate();
            if (session) {
                if (!session->initialize(new_fd, epoll_fd_)) {
                    session_pool_.deallocate(session);
                }
            } else {
                close(new_fd); // Should not happen with proper pool sizing
            }
        }

        int nfds = epoll_wait(epoll_fd_, events, MAX_EVENTS, 10); // 10ms timeout
        if (nfds < 0) {
            continue; // Handle EINTR or error
        }

        for (int i = 0; i < nfds; ++i) {
            ProxySession* session = static_cast<ProxySession*>(events[i].data.ptr);
            if (session) {
                session->handleEvent(events[i].events, -1); // Basic fd differentiation is done in handleEvent implicitly or needs adjustment
                // Note: The ProxySession needs a way to know WHICH fd fired (client or upstream).
                // For simplicity, handleEvent will just poll both or handle them appropriately.
                // In a robust implementation, we would pass struct epoll_event data.ptr as a struct holding {session, fd}
                if (session->isClosed()) {
                    session_pool_.deallocate(session);
                }
            }
        }
    }
}
