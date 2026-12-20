#ifndef ASCIIWALL_STORE_STARTUP_H
#define ASCIIWALL_STORE_STARTUP_H

typedef enum { STARTUP_QUERY, STARTUP_ENABLE, STARTUP_DISABLE } StartupAction;
/* Windows.ApplicationModel.StartupTaskState */
typedef enum {
    TASK_ERROR = -1, TASK_OFF = 0, TASK_USER_DISABLED = 1, TASK_ON = 2,
    TASK_POLICY_DISABLED = 3, TASK_POLICY_ENABLED = 4
} StartupState;

StartupState store_startup(StartupAction action);
#endif
