#ifndef CONFIG_MANAGER_H
#define CONFIG_MANAGER_H

#include <string>
#include <vector>
#include <pthread.h>

struct TargetServer {
    std::string ip;
    int port;
};

class ConfigManager {
public:
    static ConfigManager& getInstance() {
        static ConfigManager instance;
        return instance;
    }

    void initialize(const std::string& endpoint_host, int endpoint_port, const std::string& endpoint_path);
    void startUpdateThread();
    
    TargetServer getNextTarget();

private:
    ConfigManager();
    ~ConfigManager();

    static void* updateThreadFunc(void* arg);
    void fetchConfig();

    std::string host_;
    int port_;
    std::string path_;

    std::vector<TargetServer> targets_;
    size_t current_index_;
    pthread_mutex_t mutex_;
    pthread_t thread_id_;
    bool running_;
};

#endif // CONFIG_MANAGER_H
