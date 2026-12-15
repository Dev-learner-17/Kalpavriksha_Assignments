#define _POSIX_C_SOURCE 200809L

#include "scheduler.h"
#include <stdio.h>
#include <stdlib.h>

#ifndef _WIN32
#include <unistd.h>
#endif

int main(void)
{
    PCBHashMap pcb_map;
    ProcessQueue ready_queue;
    CreateEventList create_events;
    KillEventList kill_events;
    InspectEventList inspect_events;
    int started_via_command = 0;
    int live_input_enabled = 0;

    hashmap_init(&pcb_map);
    queue_init(&ready_queue);
    create_list_init(&create_events);
    kill_list_init(&kill_events);
    inspect_list_init(&inspect_events);

    if (!parse_input(&pcb_map, &ready_queue, &create_events, &kill_events,
                     &inspect_events, &started_via_command))
    {
        if (pcb_map.count == 0 && create_events.count == 0)
        {
            fprintf(stderr, "No valid process details were provided.\n");
        }
        hashmap_free(&pcb_map);
        create_list_free(&create_events);
        kill_list_free(&kill_events);
        inspect_list_free(&inspect_events);
        return EXIT_FAILURE;
    }

    if (!validate_scheduled_events(&pcb_map, &create_events, &kill_events))
    {
        hashmap_free(&pcb_map);
        create_list_free(&create_events);
        kill_list_free(&kill_events);
        inspect_list_free(&inspect_events);
        return EXIT_FAILURE;
    }

#ifndef _WIN32
    if (started_via_command && isatty(STDIN_FILENO))
    {
        live_input_enabled = 1;
    }
#endif

    run_scheduler(&pcb_map, &ready_queue, &create_events, &kill_events,
                  &inspect_events, live_input_enabled);

    hashmap_free(&pcb_map);
    create_list_free(&create_events);
    kill_list_free(&kill_events);
    inspect_list_free(&inspect_events);
    return EXIT_SUCCESS;
}
