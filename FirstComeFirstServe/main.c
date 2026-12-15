#include "scheduler.h"
#include <stdio.h>
#include <stdlib.h>

int main(void)
{
    PCBHashMap pcb_map;
    ProcessQueue ready_queue;
    KillEventList events;

    hashmap_init(&pcb_map);
    queue_init(&ready_queue);
    kill_list_init(&events);

    if (!parse_input(&pcb_map, &ready_queue, &events))
    {
        if (pcb_map.count == 0)
        {
            fprintf(stderr, "No valid process details were provided.\n");
        }
        hashmap_free(&pcb_map);
        kill_list_free(&events);
        return EXIT_FAILURE;
    }

    if (!validate_kill_events(&pcb_map, &events))
    {
        hashmap_free(&pcb_map);
        kill_list_free(&events);
        return EXIT_FAILURE;
    }

    run_scheduler(&pcb_map, &ready_queue, &events);

    hashmap_free(&pcb_map);
    kill_list_free(&events);
    return EXIT_SUCCESS;
}
