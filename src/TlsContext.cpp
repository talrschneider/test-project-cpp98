#include "TlsContext.h"
#include "Logger.h"

TlsContext::TlsContext() : ctx_(NULL) {
    SSL_library_init();
    OpenSSL_add_all_algorithms();
    SSL_load_error_strings();
}

TlsContext::~TlsContext() {
    if (ctx_) {
        SSL_CTX_free(ctx_);
    }
    EVP_cleanup();
}

bool TlsContext::initialize(const std::string& cert_file, const std::string& key_file) {
    const SSL_METHOD* method = SSLv23_server_method(); // SSLv23 is the general purpose method for backward comp in old OpenSSL
    ctx_ = SSL_CTX_new(method);
    if (!ctx_) {
        LOG_ERROR("Unable to create SSL context");
        ERR_print_errors_fp(stderr);
        return false;
    }

    // Set standard options
    SSL_CTX_set_options(ctx_, SSL_OP_NO_SSLv2 | SSL_OP_NO_SSLv3 | SSL_OP_NO_COMPRESSION);

    if (SSL_CTX_use_certificate_file(ctx_, cert_file.c_str(), SSL_FILETYPE_PEM) <= 0) {
        LOG_ERROR("Error loading certificate");
        ERR_print_errors_fp(stderr);
        return false;
    }

    if (SSL_CTX_use_PrivateKey_file(ctx_, key_file.c_str(), SSL_FILETYPE_PEM) <= 0 ) {
        LOG_ERROR("Error loading private key");
        ERR_print_errors_fp(stderr);
        return false;
    }

    if (!SSL_CTX_check_private_key(ctx_)) {
        LOG_ERROR("Private key does not match the public certificate");
        return false;
    }

    // To verify client (mTLS):
    SSL_CTX_set_verify(ctx_, SSL_VERIFY_PEER | SSL_VERIFY_FAIL_IF_NO_PEER_CERT, NULL);
    // You would also load CA certs here using SSL_CTX_load_verify_locations

    return true;
}
