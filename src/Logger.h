#ifndef LOGGER_H
#define LOGGER_H

#include <iostream>
#include <string>
#include <pthread.h>

class Logger {
public:
    static Logger& getInstance() {
        static Logger instance;
        return instance;
    }

    void log(const std::string& level, const std::string& message) {
        pthread_mutex_lock(&mutex_);
        std::cout << "[" << level << "] " << message << "\n";
        pthread_mutex_unlock(&mutex_);
    }

    void error(const std::string& message) { log("ERROR", message); }
    void info(const std::string& message) { log("INFO", message); }
    void debug(const std::string& message) { 
#ifdef DEBUG
        log("DEBUG", message); 
#endif
    }

private:
    Logger() {
        pthread_mutex_init(&mutex_, NULL);
    }
    ~Logger() {
        pthread_mutex_destroy(&mutex_);
    }
    pthread_mutex_t mutex_;
};

#define LOG_INFO(msg) Logger::getInstance().info(msg)
#define LOG_ERROR(msg) Logger::getInstance().error(msg)
#define LOG_DEBUG(msg) Logger::getInstance().debug(msg)

#endif // LOGGER_H
