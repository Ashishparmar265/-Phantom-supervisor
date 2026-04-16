# Phantom Process Supervisor: Detailed Project Documentation

## 1. Introduction & Motivation
In modern cloud and AI environments, **serverless computing** is highly popular because it scales dynamically. However, it suffers from **Cold Starts**—the latency introduced when a serverless function is invoked from a dead state and must load its runtime environment, libraries, and application state into memory. 

The **Phantom Process Supervisor** was built to solve this. Instead of completely terminating idle AI agents, we "freeze" them to disk and wake them up only when a request arrives. This allows for high-density memory virtualization (you can have thousands of agents sharing the same RAM, since only active ones are in memory) with sub-second wake-up latency.

## 2. Core Technologies Used
* **CRIU (Checkpoint/Restore In Userspace)**: A Linux kernel tool that freezes a running application and saves its memory state to image files on disk. It can later restore the application from the exact point it was frozen.
* **C++ Socket Programming**: Used to build a low-level, high-performance proxy interceptor.
* **Docker**: Provides an isolated subset (Network, PID namespaces) so CRIU can reliably restore exact Process IDs without conflicting with host operations.
* **Bash Scripting**: Used to manage the lifecycle transitions between the frozen and awake states.

## 3. Architecture Deep Dive

The architecture consists of three main components:

### A. The C++ Interceptor Proxy (`interceptor.cpp`)
The interceptor sits at the edge of the environment (listening on Port 9000). To the outside world, it acts like the actual AI agent. 
* **Socket Preservation**: When a client connects, the proxy holds the connection open (TCP ACK) while it checks if the actual agent is awake.
* **Bi-directional Forwarding**: Once the agent is awake on its internal port (8080), the proxy launches two C++ `std::thread`s to forward bytes asynchronously between the client and the agent.
* **Idle Timeout Monitor**: A background thread continuously monitors active socket connections. If there is no activity for 10 seconds, it triggers the bash script to suspend the agent.

### B. The Bash Lifecycle Manager (`lifecycle_manager.sh`)
This script acts as the bridge between the Interceptor and CRIU.
* **Suspend**: It leverages `criu dump` to freeze the agent, pushing the memory state to `/snapshots/frozen_agent`. It ensures established TCP sockets are accounted for using the `--tcp-established` flag.
* **Awake**: It runs `criu restore -d`, returning the agent to its previously frozen state as a background daemon.
* **ASLR Mitigation**: It uses `setarch x86_64 -R` and `setsid` to ensure the Python memory layout doesn't become randomized and detaches it as a session leader, preventing segmentation faults upon restore.

### C. The Target Process (`agent.py`)
A simple Python runtime simulating the AI Agent. It receives HTTP requests, processes them, and returns an immediate timestamp.

## 4. The Lifecycle Flow

1. **Initial Start**: The proxy receives a request. `lifecycle_manager` sees no snapshot and spawns (`setsid`) a fresh `agent.py`. The proxy forwards the request.
2. **Idle State**: 10 seconds pass with no new requests. The proxy background monitor triggers the `suspend` lifecycle.
3. **Freeze**: `criu dump` executes. The Python memory pages, file descriptors, and registers are saved to `.img` files. The agent process is destroyed, freeing 100% of its RAM.
4. **Resurrection**: A new client request hits Port 9000. The proxy holds the TCP handshake and triggers `awake`.
5. **Restore**: `criu restore` reconstructs the Python process from the `.img` files in milliseconds. The proxy immediately pipes the queued bytes from the client to the newly thawed agent. 
