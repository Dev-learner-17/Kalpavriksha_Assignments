#ifndef SCHEDULER_H
#define SCHEDULER_H

#include <stddef.h>
#include "process.h"

typedef struct KillEvent
{
    int process_id;
    int kill_time;
    struct KillEvent *next;
} KillEvent;

typedef struct
{
    KillEvent *head;
    KillEvent *tail;
    size_t count;
} KillEventList;

void kill_list_init(KillEventList *events);
void kill_list_free(KillEventList *events);
int parse_input(PCBHashMap *pcb_map, ProcessQueue *ready_queue, KillEventList *events);
int validate_kill_events(const PCBHashMap *pcb_map, const KillEventList *events);
void run_scheduler(const PCBHashMap *pcb_map, ProcessQueue *ready_queue, const KillEventList *events);

#endif
