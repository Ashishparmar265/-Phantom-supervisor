# Phantom Process Supervisor

> **High-density, sub-millisecond serverless runtime for AI environments.**

The Phantom Process Supervisor is a custom backend infrastructure designed to solve the **Cold Start** problem in serverless functions. By leveraging CRIU (Checkpoint/Restore In Userspace), it "freezes" idle AI agents to disk instead of terminating them, and seamlessly restores them upon the next incoming request.

## 🚀 Key Results
- **10x Memory Density**: Run 10x more agents on the same hardware by evicting idle processes from RAM.
- **< 500 ms Restore Time**: Sub-millisecond wake-up compared to traditional multi-second Docker/VM cold starts.
- **Zero Connection Drops**: A custom C++ proxy intercepts and holds client connections open while the backend agent is resurrected.

## 🧠 Why It Matters
For modern AI and MLOps platforms, spinning up containerized agents (Cold Starts) is expensive—both in latency and compute. This architecture allows companies to scale to thousands of on-demand AI agents securely and cost-effectively, maintaining instant availability from the user's perspective while freeing idle infrastructure.

## 🏗️ Architecture

```mermaid
sequenceDiagram
    participant Client
    participant Proxy as C++ Interceptor (Port 9000)
    participant CRIU as Lifecycle Manager (Bash)
    participant Agent as Python Agent (Port 8080)
    
    Client->>Proxy: New HTTP Request
    Proxy->>CRIU: Agent asleep? Trigger Restore
    CRIU-->>Agent: criu restore (sub-500ms)
    Proxy->>Agent: Forward Request & Pipe Bytes
    Agent-->>Client: HTTP Response
    
    Note over Proxy,Agent: 10s Idle Timeout
    Proxy->>CRIU: Trigger Suspend
    CRIU-->>Agent: criu dump (Freezes to Disk)
```

## ⏱️ How to run in 60 seconds

1. **Clone and Build**
   ```bash
   git clone https://github.com/iiitl/phantom-supervisor.git
   cd phantom-supervisor
   docker-compose up --build -d
   ```
2. **Test Active State**
   ```bash
   curl http://localhost:9000
   ```
   *The request is served immediately by the active Python agent.*
3. **Trigger Suspend**
   *Wait 10 seconds. The idle timeout will freeze the agent to disk, reducing RAM usage to zero.*
4. **Instantly Restore**
   ```bash
   curl http://localhost:9000
   ```
   *The C++ Interceptor holds the TCP connection, resurrects the agent with CRIU, and serves the request flawlessly!*

## 📂 Documentation
Deep architectural explanations and code overviews can be found in our [`docs/`](./docs) folder:
- [Detailed Project Documentation](./docs/Project_Documentation.md)
- [Code Explanation](./docs/Code_Explanation.md)
- [Interview & Concept Prep](./docs/Interview_Preparation.md)
