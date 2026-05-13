#include "Server.h"
#include "Logger.h"

#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/epoll.h>
#include <cstring>
#include <errno.h>

Server::Server(int port, int num_workers)
    : port_(port), num_workers_(num_workers), listen_fd_(-1), running_(false), session_pool_(1000000) { // Large pool for 500k TPS burst
}

Server::~Server() {
    stop();
    for (size_t i = 0; i < workers_.size(); ++i) {
        delete workers_[i];
        delete connection_queues_[i];
    }
}

bool Server::start() {
    listen_fd_ = socket(AF_INET, SOCK_STREAM, 0);
    if (listen_fd_ < 0) {
        LOG_ERROR("Failed to create listen socket");
        return false;
    }

    int opt = 1;
    setsockopt(listen_fd_, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));

    struct sockaddr_in addr;
    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = INADDR_ANY;
    addr.sin_port = htons(port_);

    if (bind(listen_fd_, (struct sockaddr*)&addr, sizeof(addr)) < 0) {
        LOG_ERROR("Failed to bind listen socket");
        return false;
    }

    // Set non-blocking
    int flags = fcntl(listen_fd_, F_GETFL, 0);
    fcntl(listen_fd_, F_SETFL, flags | O_NONBLOCK);

    if (listen(listen_fd_, SOMAXCONN) < 0) {
        LOG_ERROR("Failed to listen");
        return false;
    }

    for (int i = 0; i < num_workers_; ++i) {
        ThreadSafeQueue<int>* queue = new ThreadSafeQueue<int>();
        Worker* worker = new Worker(*queue, session_pool_);
        connection_queues_.push_back(queue);
        workers_.push_back(worker);
        worker->start();
    }

    running_ = true;
    return true;
}

void Server::run() {
    int epoll_fd = epoll_create(1);
    struct epoll_event ev, events[10];
    ev.events = EPOLLIN;
    ev.data.fd = listen_fd_;
    epoll_ctl(epoll_fd, EPOLL_CTL_ADD, listen_fd_, &ev);

    int current_worker = 0;

    LOG_INFO("Server started accepting connections");

    while (running_) {
        int nfds = epoll_wait(epoll_fd, events, 10, -1);
        for (int i = 0; i < nfds; ++i) {
            if (events[i].data.fd == listen_fd_) {
                while (true) {
                    struct sockaddr_in client_addr;
                    socklen_t client_len = sizeof(client_addr);
                    int client_fd = accept(listen_fd_, (struct sockaddr*)&client_addr, &client_len);
                    if (client_fd < 0) {
                        if (errno == EAGAIN || errno == EWOULDBLOCK) {
                            break; // All connections accepted
                        } else {
                            LOG_ERROR("Accept error");
                            break;
                        }
                    }

                    // Round-robin distribution
                    connection_queues_[current_worker]->push(client_fd);
                    current_worker = (current_worker + 1) % num_workers_;
                }
            }
        }
    }
    close(epoll_fd);
}

void Server::stop() {
    running_ = false;
    if (listen_fd_ >= 0) {
        close(listen_fd_);
        listen_fd_ = -1;
    }
    for (size_t i = 0; i < workers_.size(); ++i) {
        workers_[i]->stop();
    }
    for (size_t i = 0; i < workers_.size(); ++i) {
        workers_[i]->join();
    }
}
