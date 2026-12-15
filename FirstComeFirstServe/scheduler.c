#include "scheduler.h"
#include <ctype.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifndef NO_SLEEP
#ifdef _WIN32
#include <windows.h>
#else
#include <unistd.h>
#endif
#endif

#define TOKEN_CAPACITY 32
#define INPUT_BUFFER_CAPACITY 256
#define INTEGER_BASE 10
#define DISPLAY_NAME_WIDTH 16
#define DISPLAY_STATUS_WIDTH 16
#define DISPLAY_PID_WIDTH 8
#define DISPLAY_NUMBER_WIDTH 12

void kill_list_init(KillEventList *events)
{
    events->head = NULL;
    events->tail = NULL;
    events->count = 0;
}

void kill_list_free(KillEventList *events)
{
    KillEvent *event = events->head;
    while (event != NULL)
    {
        KillEvent *next_event = event->next;
        free(event);
        event = next_event;
    }
    kill_list_init(events);
}

static int append_kill_event(KillEventList *events, int process_id, int kill_time)
{
    KillEvent *event = malloc(sizeof(*event));
    if (event == NULL)
    {
        return 0;
    }
    event->process_id = process_id;
    event->kill_time = kill_time;
    event->next = NULL;
    if (events->tail == NULL)
    {
        events->head = event;
    }
    else
    {
        events->tail->next = event;
    }
    events->tail = event;
    events->count++;
    return 1;
}

static int is_kill_keyword(const char *token)
{
    return tolower((unsigned char)token[0]) == 'k' &&
           tolower((unsigned char)token[1]) == 'i' &&
           tolower((unsigned char)token[2]) == 'l' &&
           tolower((unsigned char)token[3]) == 'l' &&
           token[4] == '\0';
}

static int parse_integer(const char *token, int *value)
{
    char *end_pointer;
    long parsed_value = strtol(token, &end_pointer, INTEGER_BASE);
    if (token[0] == '\0' || *end_pointer != '\0' ||
        parsed_value < INT_MIN || parsed_value > INT_MAX)
    {
        return 0;
    }
    *value = (int)parsed_value;
    return 1;
}

static void simulate_tick_delay(void)
{
#ifndef NO_SLEEP
#ifdef _WIN32
    Sleep(1000);
#else
    sleep(1);
#endif
#endif
}

int parse_input(PCBHashMap *pcb_map, ProcessQueue *ready_queue, KillEventList *events)
{
    char input_line[INPUT_BUFFER_CAPACITY];
    while (fgets(input_line, sizeof(input_line), stdin) != NULL)
    {
        char first_token[PROCESS_NAME_CAPACITY];
        char process_name[PROCESS_NAME_CAPACITY];
        char io_start_token[TOKEN_CAPACITY];
        char io_duration_token[TOKEN_CAPACITY];
        char extra_token[PROCESS_NAME_CAPACITY];
        int process_id;
        int cpu_burst;
        int io_start_time;
        int io_duration;
        int parsed_fields;

        parsed_fields = sscanf(input_line, "%63s", first_token);
        if (parsed_fields != 1)
        {
            continue;
        }

        if (is_kill_keyword(first_token))
        {
            int kill_process_id;
            int kill_time;
            parsed_fields = sscanf(input_line, "%63s %d %d %63s", first_token,
                                   &kill_process_id, &kill_time, extra_token);
            if (parsed_fields != 3 || kill_process_id <= 0 || kill_time < 0)
            {
                fprintf(stderr, "Invalid KILL instruction: %s", input_line);
                return 0;
            }
            if (!append_kill_event(events, kill_process_id, kill_time))
            {
                fprintf(stderr, "Unable to allocate memory for kill events.\n");
                return 0;
            }
            continue;
        }

        parsed_fields = sscanf(input_line, "%63s %d %d %31s %31s %63s", process_name,
                               &process_id, &cpu_burst, io_start_token, io_duration_token, extra_token);
        if (parsed_fields != 5 || process_id <= 0 || cpu_burst <= 0)
        {
            fprintf(stderr, "Invalid process instruction: %s", input_line);
            return 0;
        }

        if (strcmp(io_start_token, "-") == 0 && strcmp(io_duration_token, "-") == 0)
        {
            io_start_time = 0;
            io_duration = 0;
        }
        else
        {
            if (!parse_integer(io_start_token, &io_start_time) ||
                !parse_integer(io_duration_token, &io_duration))
            {
                fprintf(stderr, "Invalid I/O timing for process %s.\n", process_name);
                return 0;
            }
            if (io_start_time == 0 && io_duration == 0)
            {
                io_start_time = 0;
                io_duration = 0;
            }
            else if (io_start_time <= 0 || io_start_time >= cpu_burst || io_duration <= 0)
            {
                fprintf(stderr, "Invalid I/O timing for process %s.\n", process_name);
                return 0;
            }
        }

        if (hashmap_get(pcb_map, process_id) != NULL)
        {
            fprintf(stderr, "Duplicate PID detected: %d\n", process_id);
            return 0;
        }

        ProcessControlBlock *process = malloc(sizeof(*process));
        if (process == NULL)
        {
            fprintf(stderr, "Unable to allocate memory for a process.\n");
            return 0;
        }

        strcpy(process->name, process_name);
        process->process_id = process_id;
        process->total_cpu_burst = cpu_burst;
        process->io_start_time = io_start_time;
        process->io_duration = io_duration;
        process->cpu_executed = 0;
        process->io_remaining = 0;
        process->completion_time = 0;
        process->io_performed = 0;
        process->killed = 0;
        process->state = PROCESS_READY;
        process->queue_next = NULL;
        process->hash_next = NULL;

        hashmap_insert(pcb_map, process);
        queue_enqueue(ready_queue, process);
    }
    return pcb_map->count > 0;
}

int validate_kill_events(const PCBHashMap *pcb_map, const KillEventList *events)
{
    KillEvent *event = events->head;
    while (event != NULL)
    {
        if (hashmap_get(pcb_map, event->process_id) == NULL)
        {
            fprintf(stderr, "KILL event references unknown PID: %d\n", event->process_id);
            return 0;
        }
        event = event->next;
    }
    return 1;
}

static void terminate_process(ProcessControlBlock *process,
                              ProcessQueue *terminated_queue, int completion_time,
                              int killed, size_t *terminated_count)
{
    process->state = PROCESS_TERMINATED;
    process->completion_time = completion_time;
    process->killed = killed;
    queue_enqueue(terminated_queue, process);
    (*terminated_count)++;
}

static void apply_kill_events(const KillEventList *events, const PCBHashMap *pcb_map,
                              ProcessQueue *ready_queue, ProcessQueue *waiting_queue,
                              ProcessQueue *terminated_queue,
                              ProcessControlBlock **running_process,
                              int current_time, size_t *terminated_count)
{
    KillEvent *event = events->head;
    while (event != NULL)
    {
        if (event->kill_time == current_time)
        {
            ProcessControlBlock *process = hashmap_get(pcb_map, event->process_id);
            if (process != NULL && process->state != PROCESS_TERMINATED)
            {
                if (process->state == PROCESS_READY)
                {
                    queue_remove(ready_queue, process);
                }
                else if (process->state == PROCESS_WAITING)
                {
                    queue_remove(waiting_queue, process);
                }
                else if (process->state == PROCESS_RUNNING)
                {
                    *running_process = NULL;
                }
                terminate_process(process, terminated_queue, current_time, 1, terminated_count);
                printf("Time %d: PID %d (%s) was killed.\n", current_time,
                       process->process_id, process->name);
            }
        }
        event = event->next;
    }
}

static void update_waiting_processes(ProcessQueue *waiting_queue,
                                     ProcessQueue *ready_queue, int next_time)
{
    ProcessControlBlock *current = waiting_queue->front;
    while (current != NULL)
    {
        ProcessControlBlock *next_process = current->queue_next;
        current->io_remaining--;
        if (current->io_remaining == 0)
        {
            queue_remove(waiting_queue, current);
            current->state = PROCESS_READY;
            queue_enqueue(ready_queue, current);
            printf("Time %d: PID %d (%s) completed I/O and entered Ready Queue.\n",
                   next_time, current->process_id, current->name);
        }
        current = next_process;
    }
}

static void display_statistics(ProcessQueue *terminated_queue, const KillEventList *events)
{
    printf("\nFinal Process Statistics\n");
    printf("------------------------\n");
    if (events->count > 0)
    {
        printf("%-*s %-*s %-10s %-10s %-*s %-*s %-*s\n",
               DISPLAY_PID_WIDTH, "PID",
               DISPLAY_NAME_WIDTH, "Name",
               "CPU Burst", "I/O Time",
               DISPLAY_STATUS_WIDTH, "Status",
               DISPLAY_NUMBER_WIDTH, "Turnaround",
               DISPLAY_NUMBER_WIDTH, "Waiting");
    }
    else
    {
        printf("%-*s %-*s %-10s %-10s %-*s %-*s\n",
               DISPLAY_PID_WIDTH, "PID",
               DISPLAY_NAME_WIDTH, "Name",
               "CPU Burst", "I/O Time",
               DISPLAY_NUMBER_WIDTH, "Turnaround",
               DISPLAY_NUMBER_WIDTH, "Waiting");
    }

    while (terminated_queue->front != NULL)
    {
        ProcessControlBlock *process = queue_dequeue(terminated_queue);
        if (process->killed)
        {
            if (events->count > 0)
            {
                char status_text[TOKEN_CAPACITY];
                snprintf(status_text, sizeof(status_text), "KILLED at %d",
                         process->completion_time);
                printf("%-*d %-*s %-10d %-10d %-*s %-*s %-*s\n",
                       DISPLAY_PID_WIDTH, process->process_id,
                       DISPLAY_NAME_WIDTH, process->name,
                       process->total_cpu_burst, process->io_duration,
                       DISPLAY_STATUS_WIDTH, status_text,
                       DISPLAY_NUMBER_WIDTH, "-",
                       DISPLAY_NUMBER_WIDTH, "-");
            }
            else
            {
                printf("%-*d %-*s %-10d %-10d %-*s %-*s\n",
                       DISPLAY_PID_WIDTH, process->process_id,
                       DISPLAY_NAME_WIDTH, process->name,
                       process->total_cpu_burst, process->io_duration,
                       DISPLAY_NUMBER_WIDTH, "-",
                       DISPLAY_NUMBER_WIDTH, "-");
            }
        }
        else
        {
            int turnaround_time = process->completion_time;
            int waiting_time = turnaround_time - process->total_cpu_burst;
            if (events->count > 0)
            {
                printf("%-*d %-*s %-10d %-10d %-*s %-*d %-*d\n",
                       DISPLAY_PID_WIDTH, process->process_id,
                       DISPLAY_NAME_WIDTH, process->name,
                       process->total_cpu_burst, process->io_duration,
                       DISPLAY_STATUS_WIDTH, "OK",
                       DISPLAY_NUMBER_WIDTH, turnaround_time,
                       DISPLAY_NUMBER_WIDTH, waiting_time);
            }
            else
            {
                printf("%-*d %-*s %-10d %-10d %-*d %-*d\n",
                       DISPLAY_PID_WIDTH, process->process_id,
                       DISPLAY_NAME_WIDTH, process->name,
                       process->total_cpu_burst, process->io_duration,
                       DISPLAY_NUMBER_WIDTH, turnaround_time,
                       DISPLAY_NUMBER_WIDTH, waiting_time);
            }
        }
    }
}

void run_scheduler(const PCBHashMap *pcb_map, ProcessQueue *ready_queue,
                   const KillEventList *events)
{
    ProcessQueue waiting_queue;
    ProcessQueue terminated_queue;
    ProcessControlBlock *running_process = NULL;
    size_t terminated_count = 0;
    int current_time = 0;

    queue_init(&waiting_queue);
    queue_init(&terminated_queue);

    printf("\nExecution Timeline\n");
    printf("------------------\n");

    while (terminated_count < pcb_map->count)
    {
        int process_completed = 0;
        int process_blocked = 0;

        apply_kill_events(events, pcb_map, ready_queue, &waiting_queue,
                          &terminated_queue, &running_process, current_time, &terminated_count);

        if (terminated_count == pcb_map->count)
        {
            break;
        }

        if (running_process == NULL)
        {
            running_process = queue_dequeue(ready_queue);
            if (running_process != NULL)
            {
                running_process->state = PROCESS_RUNNING;
            }
        }

        if (running_process == NULL)
        {
            printf("Time %d: CPU is idle.\n", current_time);
        }
        else
        {
            printf("Time %d: PID %d (%s) is running.\n", current_time,
                   running_process->process_id, running_process->name);
            running_process->cpu_executed++;
            if (running_process->cpu_executed == running_process->total_cpu_burst)
            {
                process_completed = 1;
            }
            else if (!running_process->io_performed &&
                     running_process->io_duration > 0 &&
                     running_process->cpu_executed == running_process->io_start_time)
            {
                process_blocked = 1;
            }
        }

        update_waiting_processes(&waiting_queue, ready_queue, current_time + 1);

        if (running_process != NULL && process_completed)
        {
            ProcessControlBlock *completed_process = running_process;
            terminate_process(completed_process, &terminated_queue, current_time + 1,
                              0, &terminated_count);
            printf("Time %d: PID %d (%s) completed execution.\n", current_time + 1,
                   completed_process->process_id, completed_process->name);
            running_process = NULL;
        }
        else if (running_process != NULL && process_blocked)
        {
            ProcessControlBlock *blocked_process = running_process;
            blocked_process->io_performed = 1;
            blocked_process->io_remaining = blocked_process->io_duration;
            blocked_process->state = PROCESS_WAITING;
            queue_enqueue(&waiting_queue, blocked_process);
            printf("Time %d: PID %d (%s) started I/O for %d time units.\n",
                   current_time + 1, blocked_process->process_id, blocked_process->name,
                   blocked_process->io_duration);
            running_process = NULL;
        }

        fflush(stdout);
        simulate_tick_delay();
        current_time++;
    }

    display_statistics(&terminated_queue, events);
}
