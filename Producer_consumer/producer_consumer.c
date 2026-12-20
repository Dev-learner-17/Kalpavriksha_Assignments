#define _POSIX_C_SOURCE 200809L

#include <stdio.h>
#include <stdlib.h>
#include <pthread.h>
#include <string.h>
#include <ctype.h>
#include <limits.h>
#include <errno.h>

enum {
    MIN_ELEMENTS = 1,
    MAX_ELEMENTS = 100000,
    MIN_THREADS = 1,
    MAX_THREADS = 10,
    MIN_CAPACITY = 1,
    MAX_CAPACITY = 1000,
    MIN_VALUE = 1,
    HEADER_FIELDS = 4
};

typedef enum {
    FAILURE,
    SUCCESS
} Result;

typedef struct {
    int *data;
    int capacity;
    int front;
    int rear;
    int count;
    int closed;
    int consumed_count;
    long long sum;

    pthread_mutex_t mutex;
    pthread_cond_t not_full;
    pthread_cond_t not_empty;
} Buffer;

typedef struct {
    int *values;
    int start;
    int end;
} ProducerArgs;

static Buffer buffer;

static int isValidRange(long value, long min, long max) {
    return value >= min && value <= max;
}

static int readValues(int *values, int count) {
    char *line = NULL;
    char *ptr;
    char *end;
    size_t size = 0;
    long value;

    if (getline(&line, &size, stdin) == -1) {
        free(line);
        return FAILURE;
    }

    ptr = line;

    for (int i = 0; i < count; i++) {
        errno = 0;
        value = strtol(ptr, &end, 10);

        if (ptr == end || errno == ERANGE || !isValidRange(value, MIN_VALUE, INT_MAX)) {
            free(line);
            return FAILURE;
        }

        if (*end != '\0' && !isspace((unsigned char)*end)) {
            free(line);
            return FAILURE;
        }

        values[i] = (int)value;
        ptr = end;
    }

    while (isspace((unsigned char)*ptr)) {
        ptr++;
    }

    if (*ptr != '\0') {
        free(line);
        return FAILURE;
    }

    free(line);
    return SUCCESS;
}

static int initializeBuffer(int capacity) {
    buffer.data = malloc(capacity * sizeof(*buffer.data));

    if (buffer.data == NULL) {
        return FAILURE;
    }

    buffer.capacity = capacity;
    buffer.front = 0;
    buffer.rear = 0;
    buffer.count = 0;
    buffer.closed = 0;
    buffer.consumed_count = 0;
    buffer.sum = 0;

    if (pthread_mutex_init(&buffer.mutex, NULL) != 0) {
        free(buffer.data);
        return FAILURE;
    }

    if (pthread_cond_init(&buffer.not_full, NULL) != 0) {
        pthread_mutex_destroy(&buffer.mutex);
        free(buffer.data);
        return FAILURE;
    }

    if (pthread_cond_init(&buffer.not_empty, NULL) != 0) {
        pthread_cond_destroy(&buffer.not_full);
        pthread_mutex_destroy(&buffer.mutex);
        free(buffer.data);
        return FAILURE;
    }

    return SUCCESS;
}

static int insert(int value) {
    pthread_mutex_lock(&buffer.mutex);

    while (buffer.count == buffer.capacity && !buffer.closed) {
        pthread_cond_wait(&buffer.not_full, &buffer.mutex);
    }

    if (buffer.closed) {
        pthread_mutex_unlock(&buffer.mutex);
        return FAILURE;
    }

    buffer.data[buffer.rear] = value;
    buffer.rear = (buffer.rear + 1) % buffer.capacity;
    buffer.count++;

    pthread_cond_signal(&buffer.not_empty);
    pthread_mutex_unlock(&buffer.mutex);

    return SUCCESS;
}

static int removeItem(int *value) {
    pthread_mutex_lock(&buffer.mutex);

    while (buffer.count == 0 && !buffer.closed) {
        pthread_cond_wait(&buffer.not_empty, &buffer.mutex);
    }

    if (buffer.count == 0 && buffer.closed) {
        pthread_mutex_unlock(&buffer.mutex);
        return FAILURE;
    }

    *value = buffer.data[buffer.front];
    buffer.front = (buffer.front + 1) % buffer.capacity;
    buffer.count--;

    pthread_cond_signal(&buffer.not_full);
    pthread_mutex_unlock(&buffer.mutex);

    return SUCCESS;
}

static void *produce(void *arg) {
    ProducerArgs *args = arg;

    for (int i = args->start; i < args->end; i++) {
        if (insert(args->values[i]) == FAILURE) {
            break;
        }
    }

    return NULL;
}

static void *consume(void *arg) {
    (void)arg;

    int value;
    int count = 0;
    long long sum = 0;

    while (removeItem(&value) == SUCCESS) {
        count++;
        sum += value;
    }

    pthread_mutex_lock(&buffer.mutex);

    buffer.consumed_count += count;
    buffer.sum += sum;

    pthread_mutex_unlock(&buffer.mutex);

    return NULL;
}

static void closeBuffer(void) {
    pthread_mutex_lock(&buffer.mutex);

    buffer.closed = 1;

    pthread_cond_broadcast(&buffer.not_empty);
    pthread_cond_broadcast(&buffer.not_full);

    pthread_mutex_unlock(&buffer.mutex);
}

static void destroyBuffer(void) {
    pthread_cond_destroy(&buffer.not_full);
    pthread_cond_destroy(&buffer.not_empty);
    pthread_mutex_destroy(&buffer.mutex);

    free(buffer.data);
}

static void assignWork(ProducerArgs *args, int *values, int n, int p) {
    int portion = n / p;
    int extra = n % p;
    int start = 0;

    for (int i = 0; i < p; i++) {
        args[i].values = values;
        args[i].start = start;
        args[i].end = start + portion + (i < extra);
        start = args[i].end;
    }
}

static int runThreads(int *values, int n, int p, int c) {
    pthread_t producers[MAX_THREADS];
    pthread_t consumers[MAX_THREADS];
    ProducerArgs args[MAX_THREADS];

    int created_producers = 0;
    int created_consumers = 0;
    int result = SUCCESS;

    assignWork(args, values, n, p);

    for (int i = 0; i < c; i++) {
        if (pthread_create(&consumers[i], NULL, consume, NULL) != 0) {
            result = FAILURE;
            break;
        }

        created_consumers++;
    }

    if (result == SUCCESS) {
        for (int i = 0; i < p; i++) {
            if (pthread_create(&producers[i], NULL, produce, &args[i]) != 0) {
                result = FAILURE;
                break;
            }

            created_producers++;
        }
    }

    if (result == FAILURE) {
        closeBuffer();
    }

    for (int i = 0; i < created_producers; i++) {
        pthread_join(producers[i], NULL);
    }

    closeBuffer();

    for (int i = 0; i < created_consumers; i++) {
        pthread_join(consumers[i], NULL);
    }

    return result;
}

int main(void) {
    int header[HEADER_FIELDS];

    if (readValues(header, HEADER_FIELDS) == FAILURE) {
        printf("Error: Invalid input.\n");
        return 1;
    }

    int n = header[0];
    int p = header[1];
    int c = header[2];
    int s = header[3];

    if (!isValidRange(n, MIN_ELEMENTS, MAX_ELEMENTS) || !isValidRange(p, MIN_THREADS, MAX_THREADS) || !isValidRange(c, MIN_THREADS, MAX_THREADS) || !isValidRange(s, MIN_CAPACITY, MAX_CAPACITY)) {
        printf("Error: Invalid input.\n");
        return 1;
    }

    int *values = malloc(n * sizeof(*values));

    if (values == NULL) {
        printf("Error: Memory allocation failed.\n");
        return 1;
    }

    if (readValues(values, n) == FAILURE) {
        printf("Error: Invalid input.\n");
        free(values);
        return 1;
    }

    if (initializeBuffer(s) == FAILURE) {
        printf("Error: Buffer initialization failed.\n");
        free(values);
        return 1;
    }

    if (runThreads(values, n, p, c) == FAILURE) {
        printf("Error: Thread creation failed.\n");
        destroyBuffer();
        free(values);
        return 1;
    }

    printf("Total elements consumed: %d\n", buffer.consumed_count);
    printf("Sum of elements: %lld\n", buffer.sum);

    destroyBuffer();
    free(values);

    return 0;
}
