#ifndef MEMORY_POOL_H
#define MEMORY_POOL_H

#include <vector>
#include <pthread.h>

template <typename T>
class ObjectPool {
public:
    ObjectPool(size_t initial_capacity = 1000) {
        pthread_mutex_init(&mutex_, NULL);
        pool_.reserve(initial_capacity);
        for (size_t i = 0; i < initial_capacity; ++i) {
            pool_.push_back(new T());
        }
    }

    ~ObjectPool() {
        pthread_mutex_destroy(&mutex_);
        for (size_t i = 0; i < pool_.size(); ++i) {
            delete pool_[i];
        }
    }

    T* allocate() {
        T* obj = NULL;
        pthread_mutex_lock(&mutex_);
        if (!pool_.empty()) {
            obj = pool_.back();
            pool_.pop_back();
        } else {
            obj = new T();
        }
        pthread_mutex_unlock(&mutex_);
        return obj;
    }

    void deallocate(T* obj) {
        if (!obj) return;
        pthread_mutex_lock(&mutex_);
        pool_.push_back(obj);
        pthread_mutex_unlock(&mutex_);
    }

private:
    std::vector<T*> pool_;
    pthread_mutex_t mutex_;
};

#endif // MEMORY_POOL_H
