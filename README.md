# Phantom Process Supervisor

A serverless runtime for AI environments. This project uses Checkpoint/Restore In Userspace (CRIU) to freeze running Python agents to disk, and a C++ TCP Interceptor proxy to hold incoming client connections open while the agent is restored. 

## Architecture
- **C++ Interceptor (`interceptor.cpp`)**: Listens on port 9000. Proxies requests to the Python agent on port 8080. If the agent is idle for 10 seconds, it suspends it. When a new connection arrives, it wakes the agent up.
- **Bash Lifecycle Manager (`lifecycle_manager.sh`)**: Executes the `criu dump` and `criu restore` commands.
- **Python Agent (`agent.py`)**: A simple `http.server` acting as the serverless application.

## Prerequisites
- Docker & Docker Compose
- Ubuntu 20.04 base Docker image
- CRIU and iptables

## Getting Started
1. Run `docker-compose up --build -d`
2. Test the connection: `curl http://localhost:9000`
3. Wait 10 seconds for the idle timeout to trigger a dump.
4. Test the connection again to trigger a wake up from snapshot!
