#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <sys/neutrino.h>
#include <sys/dispatch.h>

#define ATTACH_POINT "temp_sensor"

// Must match the server's message layout byte-for-byte
typedef struct {
    int request_type;
} sensor_req_t;

typedef struct {
    float temperature;
} sensor_resp_t;

int main(void) {
    int coid;
    sensor_req_t req;
    sensor_resp_t resp;

    printf("[Dashboard Client] Searching for '%s'...\n", ATTACH_POINT);

    // 1. Open a connection to the server's registered name
    coid = name_open(ATTACH_POINT, 0);
    if (coid == -1) {
        perror("name_open failed (Is temp_sensor running?)");
        return EXIT_FAILURE;
    }

    printf("[Dashboard Client] Connected! Polling temperature every second...\n\n");

    // 2. Poll the sensor 10 times
    for (int i = 1; i <= 10; i++) {
        req.request_type = 1;

        // Send request and block until the server calls MsgReply()
        if (MsgSend(coid, &req, sizeof(req), &resp, sizeof(resp)) == -1) {
            perror("MsgSend failed (Server may have crashed)");
            break;
        }

        printf("[Dashboard Client] Reading #%02d -> Current Temp: %.1f C", i, resp.temperature);
        if (resp.temperature > 42.0f) {
            printf("  [WARNING: HIGH TEMP!]");
        }
        printf("\n");

        sleep(1);
    }

    // 3. Cleanly close the connection (triggers a disconnect pulse on the server)
    name_close(coid);
    printf("\n[Dashboard Client] Disconnected cleanly.\n");
    return EXIT_SUCCESS;
}
