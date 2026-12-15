#include "process.h"
#include <stdlib.h>

static size_t hash_pid(int process_id)
{
    return (size_t)process_id % HASH_TABLE_SIZE;
}

void hashmap_init(PCBHashMap *map)
{
    for (size_t i = 0; i < HASH_TABLE_SIZE; i++)
    {
        map->buckets[i] = NULL;
    }
    map->count = 0;
}

ProcessControlBlock *hashmap_get(const PCBHashMap *map, int process_id)
{
    if (process_id <= 0)
    {
        return NULL;
    }
    size_t index = hash_pid(process_id);
    ProcessControlBlock *current = map->buckets[index];
    while (current != NULL)
    {
        if (current->process_id == process_id)
        {
            return current;
        }
        current = current->hash_next;
    }
    return NULL;
}

void hashmap_insert(PCBHashMap *map, ProcessControlBlock *process)
{
    size_t index = hash_pid(process->process_id);
    process->hash_next = map->buckets[index];
    map->buckets[index] = process;
    map->count++;
}

void hashmap_free(PCBHashMap *map)
{
    for (size_t i = 0; i < HASH_TABLE_SIZE; i++)
    {
        ProcessControlBlock *current = map->buckets[i];
        while (current != NULL)
        {
            ProcessControlBlock *next = current->hash_next;
            free(current);
            current = next;
        }
        map->buckets[i] = NULL;
    }
    map->count = 0;
}

void queue_init(ProcessQueue *queue)
{
    queue->front = NULL;
    queue->rear = NULL;
}

void queue_enqueue(ProcessQueue *queue, ProcessControlBlock *process)
{
    process->queue_next = NULL;
    if (queue->rear == NULL)
    {
        queue->front = process;
    }
    else
    {
        queue->rear->queue_next = process;
    }
    queue->rear = process;
}

ProcessControlBlock *queue_dequeue(ProcessQueue *queue)
{
    ProcessControlBlock *process = queue->front;
    if (process == NULL)
    {
        return NULL;
    }
    queue->front = process->queue_next;
    if (queue->front == NULL)
    {
        queue->rear = NULL;
    }
    process->queue_next = NULL;
    return process;
}

int queue_remove(ProcessQueue *queue, ProcessControlBlock *target)
{
    ProcessControlBlock *current = queue->front;
    ProcessControlBlock *previous = NULL;
    while (current != NULL)
    {
        if (current == target)
        {
            if (previous == NULL)
            {
                queue->front = current->queue_next;
            }
            else
            {
                previous->queue_next = current->queue_next;
            }
            if (queue->rear == current)
            {
                queue->rear = previous;
            }
            current->queue_next = NULL;
            return 1;
        }
        previous = current;
        current = current->queue_next;
    }
    return 0;
}
