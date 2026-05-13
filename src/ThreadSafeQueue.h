#ifndef THREAD_SAFE_QUEUE_H
#define THREAD_SAFE_QUEUE_H

#include <pthread.h>
#include <queue>

template <typename T>
class ThreadSafeQueue {
public:
    ThreadSafeQueue() {
        pthread_mutex_init(&mutex_, NULL);
    }

    ~ThreadSafeQueue() {
        pthread_mutex_destroy(&mutex_);
    }

    void push(const T& item) {
        pthread_mutex_lock(&mutex_);
        queue_.push(item);
        pthread_mutex_unlock(&mutex_);
    }

    bool pop(T& item) {
        bool popped = false;
        pthread_mutex_lock(&mutex_);
        if (!queue_.empty()) {
            item = queue_.front();
            queue_.pop();
            popped = true;
        }
        pthread_mutex_unlock(&mutex_);
        return popped;
    }

    bool empty() {
        pthread_mutex_lock(&mutex_);
        bool is_empty = queue_.empty();
        pthread_mutex_unlock(&mutex_);
        return is_empty;
    }

private:
    std::queue<T> queue_;
    pthread_mutex_t mutex_;
};

#endif // THREAD_SAFE_QUEUE_H
