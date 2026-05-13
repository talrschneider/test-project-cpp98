#include "ProxySession.h"
#include "TlsContext.h"
#include "ConfigManager.h"
#include "Logger.h"

#include <unistd.h>
#include <fcntl.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <errno.h>

static void setNonBlocking(int fd) {
    int flags = fcntl(fd, F_GETFL, 0);
    fcntl(fd, F_SETFL, flags | O_NONBLOCK);
}

ProxySession::ProxySession() : client_fd_(-1), upstream_fd_(-1), epoll_fd_(-1), ssl_(NULL), state_(STATE_CLOSED), client_buf_len_(0), upstream_buf_len_(0) {
}

ProxySession::~ProxySession() {
    closeSession();
}

void ProxySession::reset() {
    closeSession();
    state_ = STATE_CLOSED;
    client_buf_len_ = 0;
    upstream_buf_len_ = 0;
}

bool ProxySession::initialize(int client_fd, int epoll_fd) {
    client_fd_ = client_fd;
    epoll_fd_ = epoll_fd;
    setNonBlocking(client_fd_);

    ssl_ = SSL_new(TlsContext::getInstance().getContext());
    if (!ssl_) return false;
    
    SSL_set_fd(ssl_, client_fd_);
    SSL_set_accept_state(ssl_); // Set to server mode

    struct epoll_event ev;
    ev.events = EPOLLIN | EPOLLOUT | EPOLLET;
    ev.data.ptr = this;
    if (epoll_ctl(epoll_fd_, EPOLL_CTL_ADD, client_fd_, &ev) < 0) {
        LOG_ERROR("Failed to add client fd to epoll");
        return false;
    }

    state_ = STATE_TLS_HANDSHAKE;
    doHandshake();
    return true;
}

void ProxySession::closeSession() {
    if (ssl_) {
        SSL_shutdown(ssl_);
        SSL_free(ssl_);
        ssl_ = NULL;
    }
    if (client_fd_ != -1) {
        close(client_fd_);
        client_fd_ = -1;
    }
    if (upstream_fd_ != -1) {
        close(upstream_fd_);
        upstream_fd_ = -1;
    }
    state_ = STATE_CLOSED;
}

void ProxySession::handleEvent(uint32_t events, int fd) {
    if (state_ == STATE_TLS_HANDSHAKE) {
        doHandshake();
    } else if (state_ == STATE_CONNECTING_UPSTREAM) {
        if (fd == upstream_fd_) {
            state_ = STATE_FORWARDING;
            // Proceed to read/write
        }
    } else if (state_ == STATE_FORWARDING) {
        if (fd == client_fd_) {
            forwardData(client_fd_, upstream_fd_, ssl_, NULL);
        } else if (fd == upstream_fd_) {
            forwardData(upstream_fd_, client_fd_, NULL, ssl_);
        }
    }
    
    if (events & (EPOLLERR | EPOLLHUP | EPOLLRDHUP)) {
        closeSession();
    }
}

void ProxySession::doHandshake() {
    int ret = SSL_do_handshake(ssl_);
    if (ret == 1) {
        // Handshake successful
        connectUpstream();
    } else {
        int err = SSL_get_error(ssl_, ret);
        if (err == SSL_ERROR_WANT_READ || err == SSL_ERROR_WANT_WRITE) {
            // Wait for next epoll event
            return;
        } else {
            LOG_ERROR("TLS handshake failed");
            closeSession();
        }
    }
}

void ProxySession::connectUpstream() {
    TargetServer target = ConfigManager::getInstance().getNextTarget();
    if (target.ip.empty()) {
        LOG_ERROR("No upstream target available");
        closeSession();
        return;
    }

    upstream_fd_ = socket(AF_INET, SOCK_STREAM, 0);
    if (upstream_fd_ < 0) {
        closeSession();
        return;
    }
    setNonBlocking(upstream_fd_);

    struct sockaddr_in addr;
    addr.sin_family = AF_INET;
    addr.sin_port = htons(target.port);
    inet_pton(AF_INET, target.ip.c_str(), &addr.sin_addr);

    if (connect(upstream_fd_, (struct sockaddr*)&addr, sizeof(addr)) < 0) {
        if (errno != EINPROGRESS) {
            closeSession();
            return;
        }
    }

    struct epoll_event ev;
    ev.events = EPOLLIN | EPOLLOUT | EPOLLET;
    ev.data.ptr = this;
    epoll_ctl(epoll_fd_, EPOLL_CTL_ADD, upstream_fd_, &ev);

    state_ = STATE_CONNECTING_UPSTREAM;
}

void ProxySession::forwardData(int source_fd, int dest_fd, SSL* source_ssl, SSL* dest_ssl) {
    char buffer[4096];
    int bytes_read;

    // Simplified forwarding: read all available, write to dest
    while (true) {
        if (source_ssl) {
            bytes_read = SSL_read(source_ssl, buffer, sizeof(buffer));
        } else {
            bytes_read = read(source_fd, buffer, sizeof(buffer));
        }

        if (bytes_read > 0) {
            int written = 0;
            while (written < bytes_read) {
                int w;
                if (dest_ssl) {
                    w = SSL_write(dest_ssl, buffer + written, bytes_read - written);
                } else {
                    w = write(dest_fd, buffer + written, bytes_read - written);
                }
                if (w > 0) {
                    written += w;
                } else {
                    int err = dest_ssl ? SSL_get_error(dest_ssl, w) : errno;
                    if ((dest_ssl && (err == SSL_ERROR_WANT_WRITE || err == SSL_ERROR_WANT_READ)) || (!dest_ssl && (err == EAGAIN || err == EWOULDBLOCK))) {
                        // In a robust implementation, we would buffer this data and wait for EPOLLOUT
                        break; 
                    } else {
                        closeSession();
                        return;
                    }
                }
            }
        } else {
            int err = source_ssl ? SSL_get_error(source_ssl, bytes_read) : errno;
            if (bytes_read == 0 || (source_ssl && (err != SSL_ERROR_WANT_READ && err != SSL_ERROR_WANT_WRITE)) || (!source_ssl && (err != EAGAIN && err != EWOULDBLOCK))) {
                closeSession(); // Connection closed or error
            }
            break;
        }
    }
}
