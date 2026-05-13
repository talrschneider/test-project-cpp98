#include "ConfigManager.h"
#include "Logger.h"
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <netdb.h>
#include <unistd.h>
#include <cstring>
#include <cstdlib>

ConfigManager::ConfigManager() : port_(80), current_index_(0), running_(false) {
    pthread_mutex_init(&mutex_, NULL);
}

ConfigManager::~ConfigManager() {
    running_ = false;
    pthread_join(thread_id_, NULL);
    pthread_mutex_destroy(&mutex_);
}

void ConfigManager::initialize(const std::string& endpoint_host, int endpoint_port, const std::string& endpoint_path) {
    host_ = endpoint_host;
    port_ = endpoint_port;
    path_ = endpoint_path;
    fetchConfig(); // Initial fetch
}

void ConfigManager::startUpdateThread() {
    running_ = true;
    pthread_create(&thread_id_, NULL, updateThreadFunc, this);
}

void* ConfigManager::updateThreadFunc(void* arg) {
    ConfigManager* manager = static_cast<ConfigManager*>(arg);
    while (manager->running_) {
        sleep(60); // Fetch every 60 seconds
        manager->fetchConfig();
    }
    return NULL;
}

void ConfigManager::fetchConfig() {
    // Simple blocking HTTP GET for demonstration. 
    // In production, this would parse a JSON/text payload.
    int sock = socket(AF_INET, SOCK_STREAM, 0);
    if (sock < 0) {
        LOG_ERROR("Failed to create socket for config fetch");
        return;
    }

    struct hostent *server = gethostbyname(host_.c_str());
    if (server == NULL) {
        LOG_ERROR("No such host for config fetch");
        close(sock);
        return;
    }

    struct sockaddr_in serv_addr;
    memset(&serv_addr, 0, sizeof(serv_addr));
    serv_addr.sin_family = AF_INET;
    memcpy(&serv_addr.sin_addr.s_addr, server->h_addr, server->h_length);
    serv_addr.sin_port = htons(port_);

    if (connect(sock, (struct sockaddr*)&serv_addr, sizeof(serv_addr)) < 0) {
        LOG_ERROR("Connecting to config endpoint failed");
        close(sock);
        return;
    }

    std::string request = "GET " + path_ + " HTTP/1.0\r\nHost: " + host_ + "\r\n\r\n";
    write(sock, request.c_str(), request.length());

    char buffer[4096];
    std::string response;
    int n;
    while ((n = read(sock, buffer, sizeof(buffer) - 1)) > 0) {
        buffer[n] = '\0';
        response += buffer;
    }
    close(sock);

    // Dummy parsing: just add a default target for now if list is empty
    // Real implementation would parse the response body
    pthread_mutex_lock(&mutex_);
    targets_.clear();
    TargetServer dummy;
    dummy.ip = "127.0.0.1";
    dummy.port = 8080;
    targets_.push_back(dummy);
    pthread_mutex_unlock(&mutex_);
    
    LOG_INFO("Config fetched successfully");
}

TargetServer ConfigManager::getNextTarget() {
    pthread_mutex_lock(&mutex_);
    if (targets_.empty()) {
        pthread_mutex_unlock(&mutex_);
        TargetServer empty = {"", 0};
        return empty;
    }
    TargetServer target = targets_[current_index_];
    current_index_ = (current_index_ + 1) % targets_.size();
    pthread_mutex_unlock(&mutex_);
    return target;
}
