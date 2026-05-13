#ifndef PROXY_SESSION_H
#define PROXY_SESSION_H

#include <openssl/ssl.h>
#include <sys/epoll.h>

enum SessionState {
    STATE_TLS_HANDSHAKE,
    STATE_CONNECTING_UPSTREAM,
    STATE_FORWARDING,
    STATE_CLOSED
};

class ProxySession {
public:
    ProxySession();
    ~ProxySession();

    void reset();
    bool initialize(int client_fd, int epoll_fd);

    void handleEvent(uint32_t events, int fd);

    bool isClosed() const { return state_ == STATE_CLOSED; }
    int getClientFd() const { return client_fd_; }

private:
    void doHandshake();
    void connectUpstream();
    void forwardData(int source_fd, int dest_fd, SSL* source_ssl, SSL* dest_ssl);
    void closeSession();

    int client_fd_;
    int upstream_fd_;
    int epoll_fd_;
    SSL* ssl_;
    SessionState state_;

    char client_buffer_[8192];
    char upstream_buffer_[8192];
    int client_buf_len_;
    int upstream_buf_len_;
};

#endif // PROXY_SESSION_H
