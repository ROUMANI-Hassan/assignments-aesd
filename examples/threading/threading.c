#include "threading.h"

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

// Optional: use these functions to add debug or error prints to your application
#define DEBUG_LOG(msg,...)
//#define DEBUG_LOG(msg,...) printf("threading: " msg "\n" , ##__VA_ARGS__)
#define ERROR_LOG(msg,...) printf("threading ERROR: " msg "\n" , ##__VA_ARGS__)

void* threadfunc(void* thread_param)
{

    // TODO: wait, obtain mutex, wait, release mutex as described by thread_data structure
    // hint: use a cast like the one below to obtain thread arguments from your parameter
    //struct thread_data* thread_func_args = (struct thread_data *) thread_param;

    struct thread_data *data = (struct thread_data *)thread_param;
    int result;
    struct timespec obtain_time;
    struct timespec release_time;
    if (data == NULL || data->mutex == NULL) {
        return thread_param;
    }


    obtain_time.tv_sec = data->wait_to_obtain_ms / 1000;
    obtain_time.tv_nsec = (long)(data->wait_to_obtain_ms % 1000) * 1000000L;

    release_time.tv_sec = data->wait_to_release_ms / 1000;
    release_time.tv_nsec = (long)(data->wait_to_release_ms % 1000) * 1000000L;

    nanosleep(&obtain_time, &obtain_time);

    result = pthread_mutex_lock(data->mutex);

    DEBUG_LOG("mutex obtained");

    // Hold the mutex for the requested duration before releasing it.
    if (nanosleep(&release_time, &release_time) != 0) {
        pthread_mutex_unlock(data->mutex);
        return data;
    }

    result = pthread_mutex_unlock(data->mutex);
    if (result != 0) {
        ERROR_LOG("pthread_mutex_unlock failed: %s", strerror(result));
        return data;
    }

    data->thread_complete_success = true;
    DEBUG_LOG("mutex released and thread complete");

    return thread_param;
}


bool start_thread_obtaining_mutex(pthread_t *thread, pthread_mutex_t *mutex,int wait_to_obtain_ms, int wait_to_release_ms)
{
    /**
     * TODO: allocate memory for thread_data, setup mutex and wait arguments, pass thread_data to created thread
     * using threadfunc() as entry point.
     *
     * return true if successful.
     *
     * See implementation details in threading.h file comment block
     */
    struct thread_data *data;
    int result;

    if (thread == NULL || mutex == NULL || wait_to_obtain_ms < 0 ||
        wait_to_release_ms < 0) {
        return false;
    }

    data = malloc(sizeof(*data)); // allocate data for thread_data structure
    if (data == NULL) {
        ERROR_LOG("could not allocate thread data");
        return false;
    }

    data->mutex = mutex; // assign the mutex pointer to the thread_data structure
    data->wait_to_obtain_ms = wait_to_obtain_ms; // assign the wait_to_obtain_ms value to the thread_data structure
    data->wait_to_release_ms = wait_to_release_ms; // assign the wait_to_release_ms value to the thread_data structure
    data->thread_complete_success = false; // initialize thread_complete_success to false

    result = pthread_create(thread, NULL, threadfunc, data);
    if (result != 0) {
        ERROR_LOG("pthread_create failed: %s", strerror(result));
        free(data);
        return false;
    }

    return true;
}