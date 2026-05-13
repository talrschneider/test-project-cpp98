#ifndef TLS_CONTEXT_H
#define TLS_CONTEXT_H

#include <openssl/ssl.h>
#include <openssl/err.h>
#include <string>

class TlsContext {
public:
    static TlsContext& getInstance() {
        static TlsContext instance;
        return instance;
    }

    bool initialize(const std::string& cert_file, const std::string& key_file);
    SSL_CTX* getContext() const { return ctx_; }

private:
    TlsContext();
    ~TlsContext();

    SSL_CTX* ctx_;
};

#endif // TLS_CONTEXT_H
