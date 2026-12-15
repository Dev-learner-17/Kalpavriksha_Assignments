#ifndef PROCESS_H
#define PROCESS_H

#include <stddef.h>

#define PROCESS_NAME_CAPACITY 64
#define HASH_TABLE_SIZE 101

typedef enum
{
    PROCESS_READY,
    PROCESS_RUNNING,
    PROCESS_WAITING,
    PROCESS_TERMINATED
} ProcessState;

typedef struct ProcessControlBlock
{
    char name[PROCESS_NAME_CAPACITY];
    int process_id;
    int total_cpu_burst;
    int io_start_time;
    int io_duration;
    int cpu_executed;
    int io_remaining;
    int completion_time;
    int io_performed;
    int killed;
    ProcessState state;
    struct ProcessControlBlock *queue_next;
    struct ProcessControlBlock *hash_next;
} ProcessControlBlock;

typedef struct
{
    ProcessControlBlock *buckets[HASH_TABLE_SIZE];
    size_t count;
} PCBHashMap;

typedef struct
{
    ProcessControlBlock *front;
    ProcessControlBlock *rear;
} ProcessQueue;

void hashmap_init(PCBHashMap *map);
ProcessControlBlock *hashmap_get(const PCBHashMap *map, int process_id);
void hashmap_insert(PCBHashMap *map, ProcessControlBlock *process);
void hashmap_free(PCBHashMap *map);

void queue_init(ProcessQueue *queue);
void queue_enqueue(ProcessQueue *queue, ProcessControlBlock *process);
ProcessControlBlock *queue_dequeue(ProcessQueue *queue);
int queue_remove(ProcessQueue *queue, ProcessControlBlock *target);

#endif 
