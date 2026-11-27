#ifndef MICRO_ROS_NODE_H
#define MICRO_ROS_NODE_H

#include <stdint.h>

typedef enum {
    WAITING_AGENT, CREATING_ENTITIES, CONNECTED, DESTROYING_ENTITIES
} micro_ros_state_t;

micro_ros_state_t micro_ros_state(void);
uint32_t micro_ros_stack_words_free(void);
void micro_ros_node_create(void);

#endif
