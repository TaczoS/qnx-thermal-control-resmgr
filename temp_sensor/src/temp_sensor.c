#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <sys/neutrino.h>
#include <sys/dispatch.h>

#define ATTACH_POINT "temp_sensor"

// Define the message structure both processes will share
typedef struct {
    int request_type;   // 1 = get temperature
} sensor_req_t;

typedef struct {
    float temperature;
} sensor_resp_t;

int main(void) {
    name_attach_t *attach;
    sensor_req_t req;
    sensor_resp_t resp;
    int rcvid;
    float sim_temp = 36.5f;

    // 1. Create a channel and register a global name in /dev/name/local/
    attach = name_attach(NULL, ATTACH_POINT, 0);
    if (attach == NULL) {
        perror("name_attach failed");
        return EXIT_FAILURE;
    }

    printf("[Sensor Server] Online and waiting for requests at '%s'...\n", ATTACH_POINT);

    // 2. Infinite server loop
    while (1) {
        // Block here (0% CPU used) until a client sends a message or system pulse
        rcvid = MsgReceive(attach->chid, &req, sizeof(req), NULL);

        if (rcvid == -1) {
            perror("MsgReceive error");
            continue;
        }

        // 3. rcvid == 0 means the QNX kernel sent a system "Pulse" (e.g., client disconnected)
        if (rcvid == 0) {
            printf("[Sensor Server] Received system pulse (client disconnected).\n");
            continue;
        }

        // 4. Simulate temperature rising slightly on each query
        sim_temp += 0.8f;
        if (sim_temp > 45.0f) {
            sim_temp = 36.5f;
        }

        resp.temperature = sim_temp;
        printf("[Sensor Server] Client requested temp -> Replying with %.1f C\n", resp.temperature);

        // 5. Unblock the client and send the payload back
        MsgReply(rcvid, 0, &resp, sizeof(resp));
    }

    name_detach(attach, 0);
    return EXIT_SUCCESS;
}
