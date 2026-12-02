#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <errno.h>
#include <sys/iofunc.h>
#include <sys/dispatch.h>

#define DEVICE_PATH "/dev/temp_sensor"

static resmgr_connect_funcs_t connect_funcs;
static resmgr_io_funcs_t      io_funcs;
static iofunc_attr_t          attr;

static float sim_temp = 36.5f;
static int fault_hold_reads = 0;

int io_read(resmgr_context_t *ctp, io_read_t *msg, RESMGR_OCB_T *ocb) {
    int status;
    char buffer[64];
    int nbytes;
    off_t offset;
    int is_pread = ((msg->i.xtype & _IO_XTYPE_MASK) == _IO_XTYPE_OFFSET);

    if ((status = iofunc_read_verify(ctp, msg, ocb, NULL)) != EOK) {
        return status;
    }

    offset = is_pread ? ((struct _xtype_offset *)(msg + 1))->offset : ocb->offset;

    if (offset > 0) {
        return 0;
    }

    if (fault_hold_reads > 0) {
        fault_hold_reads--;
    } else {
        sim_temp += 0.8f;
        if (sim_temp > 45.0f) {
            sim_temp = 36.5f;
        }
    }

    nbytes = snprintf(buffer, sizeof(buffer), "TEMP=%.1f C\n", sim_temp);

    if (!is_pread) {
        ocb->offset += nbytes;
    }

    MsgReply(ctp->rcvid, nbytes, buffer, nbytes);
    return _RESMGR_NOREPLY;
}

int io_write(resmgr_context_t *ctp, io_write_t *msg, RESMGR_OCB_T *ocb) {
    int status;
    char buffer[64];
    size_t nbytes;

    if ((status = iofunc_write_verify(ctp, msg, ocb, NULL)) != EOK) {
        return status;
    }

    nbytes = _IO_WRITE_GET_NBYTES(msg);
    if (nbytes >= sizeof(buffer)) {
        nbytes = sizeof(buffer) - 1;
    }

    if (resmgr_msgread(ctp, buffer, nbytes, sizeof(msg->i)) == -1) {
        return errno;
    }
    buffer[nbytes] = '\0';

    float injected_temp;
    if (sscanf(buffer, "%f", &injected_temp) == 1) {
        sim_temp = injected_temp;
        fault_hold_reads = 6;
        printf("[Resource Manager] Fault injected! Holding %.1f C for 6 reads\n", sim_temp);
    }

    _IO_SET_WRITE_NBYTES(ctp, _IO_WRITE_GET_NBYTES(msg));
    return EOK;
}

int main(void) {
    dispatch_t           *dpp;
    resmgr_attr_t         resmgr_attr;
    dispatch_context_t   *ctp;
    int                   id;

    dpp = dispatch_create();
    if (dpp == NULL) {
        perror("dispatch_create failed");
        return EXIT_FAILURE;
    }

    memset(&resmgr_attr, 0, sizeof(resmgr_attr));
    resmgr_attr.nparts_max = 1;
    resmgr_attr.msg_max_size = 2048;

    iofunc_func_init(_RESMGR_CONNECT_NFUNCS, &connect_funcs,
                     _RESMGR_IO_NFUNCS, &io_funcs);
    io_funcs.read = io_read;
    io_funcs.write = io_write;

    iofunc_attr_init(&attr, S_IFCHR | 0666, NULL, NULL);

    id = resmgr_attach(dpp, &resmgr_attr, DEVICE_PATH, _FTYPE_ANY, 0,
                       &connect_funcs, &io_funcs, &attr);
    if (id == -1) {
        perror("resmgr_attach failed (Are you running as root?)");
        return EXIT_FAILURE;
    }

    printf("[Resource Manager] Driver mounted at %s\n", DEVICE_PATH);

    ctp = dispatch_context_alloc(dpp);
    while (1) {
        if ((ctp = dispatch_block(ctp)) == NULL) {
            perror("dispatch_block error");
            return EXIT_FAILURE;
        }
        dispatch_handler(ctp);
    }

    return EXIT_SUCCESS;
}
