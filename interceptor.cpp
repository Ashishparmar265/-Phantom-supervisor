#include <iostream>
#include <string>
#include <thread>
#include <chrono>
#include <vector>
#include <mutex>
#include <atomic>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <unistd.h>
#include <fcntl.h>
#include <cstdlib>
#include <signal.h>
#include <sys/wait.h>

using namespace std;

const int PROXY_PORT = 9000;
const int TARGET_PORT = 8080;
const string TARGET_IP = "127.0.0.1";
const int IDLE_TIMEOUT_SEC = 10; // Suspend after 10 seconds of inactivity

atomic<time_t> last_active_time(time(nullptr));
atomic<int> active_connections(0);
atomic<bool> agent_running(true); // Agent assumed running or fresh at start

void forward_data(int src_fd, int dst_fd) {
    char buffer[16384];
    while (true) {
        ssize_t bytes_read = recv(src_fd, buffer, sizeof(buffer), 0);
        if (bytes_read <= 0) break;
        
        last_active_time = time(nullptr); // Update activity on data transfer
        
        ssize_t bytes_sent = 0;
        while (bytes_sent < bytes_read) {
            ssize_t res = send(dst_fd, buffer + bytes_sent, bytes_read - bytes_sent, 0);
            if (res <= 0) {
                return;
            }
            bytes_sent += res;
        }
    }
    shutdown(src_fd, SHUT_RDWR);
    shutdown(dst_fd, SHUT_RDWR);
}

bool connect_to_agent(int& target_fd) {
    target_fd = socket(AF_INET, SOCK_STREAM, 0);
    if (target_fd < 0) return false;

    struct sockaddr_in target_addr;
    target_addr.sin_family = AF_INET;
    target_addr.sin_port = htons(TARGET_PORT);
    inet_pton(AF_INET, TARGET_IP.c_str(), &target_addr.sin_addr);

    if (connect(target_fd, (struct sockaddr*)&target_addr, sizeof(target_addr)) == 0) {
        return true;
    }
    
    close(target_fd);
    return false;
}

void handle_client(int client_fd) {
    active_connections++;
    last_active_time = time(nullptr);

    int target_fd = -1;
    
    // Check if agent is responding
    if (!connect_to_agent(target_fd)) {
        cout << "[Interceptor] Agent not responding (asleep). Triggering wake up..." << endl;
        // Trigger lifecycle manager to awake
        int ret = system("./lifecycle_manager.sh awake");
        (void)ret;
        
        // Wait and retry connecting
        bool connected = false;
        for (int i = 0; i < 30; i++) { // wait up to 6 seconds
            this_thread::sleep_for(chrono::milliseconds(200));
            if (connect_to_agent(target_fd)) {
                connected = true;
                break;
            }
        }
        
        if (!connected) {
            cout << "[Interceptor] Error: Failed to connect to agent after wake up." << endl;
            close(client_fd);
            active_connections--;
            return;
        }
    }

    agent_running = true;
    cout << "[Interceptor] Agent ready. Proxying connection..." << endl;

    // Start bi-directional bi-thread forwarding
    thread t1(forward_data, client_fd, target_fd);
    thread t2(forward_data, target_fd, client_fd);

    t1.join();
    t2.join();

    close(client_fd);
    close(target_fd);
    active_connections--;
    last_active_time = time(nullptr);
}

void auto_suspend_monitor() {
    while (true) {
        this_thread::sleep_for(chrono::seconds(2));
        
        if (active_connections == 0 && agent_running) {
            time_t current = time(nullptr);
            if (current - last_active_time >= IDLE_TIMEOUT_SEC) {
                cout << "[Interceptor] Idle timeout reached (" << IDLE_TIMEOUT_SEC << "s). Suspending agent..." << endl;
                int ret = system("./lifecycle_manager.sh suspend");
                (void)ret;
                agent_running = false;
            }
        }
    }
}

int main() {
    signal(SIGCHLD, SIG_IGN); // Auto-reap zombies

    int server_fd = socket(AF_INET, SOCK_STREAM, 0);
    if (server_fd < 0) {
        cerr << "Failed to create socket." << endl;
        return 1;
    }

    int opt = 1;
    setsockopt(server_fd, SOL_SOCKET, SO_REUSEADDR | SO_REUSEPORT, &opt, sizeof(opt));

    struct sockaddr_in server_addr;
    server_addr.sin_family = AF_INET;
    server_addr.sin_addr.s_addr = INADDR_ANY;
    server_addr.sin_port = htons(PROXY_PORT);

    if (bind(server_fd, (struct sockaddr*)&server_addr, sizeof(server_addr)) < 0) {
        cerr << "Bind failed." << endl;
        return 1;
    }

    if (listen(server_fd, 100) < 0) {
        cerr << "Listen failed." << endl;
        return 1;
    }

    cout << "[Interceptor] Listening on port " << PROXY_PORT << ", waiting for incoming traffic..." << endl;
    
    // Start idle monitor thread
    thread monitor(auto_suspend_monitor);
    monitor.detach();

    while (true) {
        struct sockaddr_in client_addr;
        socklen_t client_len = sizeof(client_addr);
        int client_fd = accept(server_fd, (struct sockaddr*)&client_addr, &client_len);
        
        if (client_fd >= 0) {
            thread t(handle_client, client_fd);
            t.detach();
        }
    }

    close(server_fd);
    return 0;
}
