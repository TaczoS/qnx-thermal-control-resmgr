# QNX 8.0 Real-Time Thermal Control & POSIX Resource Manager

A multi-process embedded control system built on **BlackBerry QNX Neutrino RTOS (SDP 8.0)** targeting x86_64.

## Architecture

1. **	emp_resmgr (User-Space POSIX Device Driver)**
   - Mounts /dev/temp_sensor into the OS pathname space via esmgr_attach().
   - Implements custom io_read() and io_write() callbacks supporting standard POSIX tools (cat, echo) and explicit offset reads (pread()).
   - Supports live hardware-in-the-loop fault injection (e.g., echo "49.5" > /dev/temp_sensor).

2. **cooling_controller (Deterministic Multithreaded Controller)**
   - **Safety Thread (SCHED_FIFO, Priority 25):** Polls /dev/temp_sensor every 500 ms and adjusts cooling fan duty cycle (20% / 50% / 100%).
   - **Telemetry Logger (SCHED_RR, Priority 10):** Executes continuous CPU-bound background work while verifying zero preemption delay on the high-priority safety loop.

3. **	emp_sensor & 	emp_dashboard (Native QNX IPC Prototype)**
   - Demonstrates isolated process communication using 
ame_attach(), 
ame_open(), synchronous MsgSend() / MsgReceive() / MsgReply(), and kernel disconnect pulses (cvid == 0).

## Build & Run
Import the projects into **QNX Momentics IDE**, select the x86_64 build variant, build each executable, and deploy to a QNX 8.0 target running qconn.
