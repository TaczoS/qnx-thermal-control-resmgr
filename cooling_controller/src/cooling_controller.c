#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <pthread.h>
#include <sched.h>
#include <sys/neutrino.h>
#include <sys/dispatch.h>
#include <fcntl.h>

#define ATTACH_POINT "temp_sensor"

typedef struct {
    int request_type;
} sensor_req_t;

typedef struct {
    float temperature;
} sensor_resp_t;

// Shared state protected by a mutex
pthread_mutex_t state_mutex = PTHREAD_MUTEX_INITIALIZER;
float latest_temp = 0.0f;
int fan_speed_pct = 0;

// THREAD 1: Low-Priority Heavy Background Worker (Priority 10)
void *telemetry_logger_thread(void *arg) {
    unsigned long cycle = 0;
    while (1) {
        // Simulate heavy CPU crunching (e.g., compressing logs or FFT math)
        for (volatile long i = 0; i < 80000000L; i++) {}
        cycle++;

        pthread_mutex_lock(&state_mutex);
        printf("  [Logger Thread - Prio 10] Cycle %lu complete | Fan: %d%%\n", cycle, fan_speed_pct);
        pthread_mutex_unlock(&state_mutex);
    }
    return NULL;
}

// THREAD 2: High-Priority Safety Control Loop (Priority 25)
void *thermal_control_thread(void *arg) {
    int fd;
    char buf[64];
    float parsed_temp = 0.0f;

    fd = open("/dev/temp_sensor", O_RDONLY);
    if (fd == -1) {
        perror("[Safety Thread] Failed to open /dev/temp_sensor");
        return NULL;
    }

    // Run continuously like real embedded firmware (stop via Momentics Terminate button)
    while (1) {
        ssize_t bytes = pread(fd, buf, sizeof(buf) - 1, 0);
        if (bytes > 0) {
            buf[bytes] = '\0';
            if (sscanf(buf, "TEMP=%f", &parsed_temp) == 1) {
                pthread_mutex_lock(&state_mutex);
                latest_temp = parsed_temp;
                if (latest_temp >= 42.0f) {
                    fan_speed_pct = 100;
                } else if (latest_temp >= 39.0f) {
                    fan_speed_pct = 50;
                } else {
                    fan_speed_pct = 20;
                }
                printf("[SAFETY THREAD - Prio 25] Temp: %.1f C -> Set Cooling Fan to %d%%\n",
                       latest_temp, fan_speed_pct);
                pthread_mutex_unlock(&state_mutex);
            } else {
                printf("[SAFETY THREAD] Unexpected sensor format: '%s'\n", buf);
            }
        } else if (bytes == -1) {
            perror("[SAFETY THREAD] pread failed");
        }

        usleep(500000); // Poll every 500ms
    }

    close(fd);
    return NULL;
}

int main(void) {
    pthread_t logger_tid, safety_tid;
    pthread_attr_t attr;
    struct sched_param param;

    printf("[Cooling Controller] Starting real-time scheduler demo...\n\n");

    // 1. Spawn Low-Priority Logger Thread (SCHED_RR, Priority 10)
    pthread_attr_init(&attr);
    pthread_attr_setinheritsched(&attr, PTHREAD_EXPLICIT_SCHED);
    pthread_attr_setschedpolicy(&attr, SCHED_RR);
    param.sched_priority = 10;
    pthread_attr_setschedparam(&attr, &param);
    pthread_create(&logger_tid, &attr, telemetry_logger_thread, NULL);

    // 2. Spawn High-Priority Safety Thread (SCHED_FIFO, Priority 25)
    pthread_attr_setschedpolicy(&attr, SCHED_FIFO);
    param.sched_priority = 25;
    pthread_attr_setschedparam(&attr, &param);
    pthread_create(&safety_tid, &attr, thermal_control_thread, NULL);

    pthread_attr_destroy(&attr);

    // Wait for safety thread to complete
    pthread_join(safety_tid, NULL);
    return EXIT_SUCCESS;
}
