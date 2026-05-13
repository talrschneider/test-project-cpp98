#include "Server.h"
#include "ConfigManager.h"
#include "TlsContext.h"
#include "Logger.h"
#include <iostream>
#include <cstdlib>
#include <csignal>

Server* global_server = NULL;

void signalHandler(int signum) {
    LOG_INFO("Interrupt signal received. Shutting down...");
    if (global_server) {
        global_server->stop();
    }
    exit(signum);
}

int main(int argc, char* argv[]) {
    int port = 8443;
    int num_workers = 8; // Adjust based on CPU cores
    
    if (argc >= 2) {
        port = atoi(argv[1]);
    }
    if (argc >= 3) {
        num_workers = atoi(argv[2]);
    }

    // Register signal handlers for graceful shutdown
    signal(SIGINT, signalHandler);
    signal(SIGTERM, signalHandler);
    signal(SIGPIPE, SIG_IGN); // Ignore SIGPIPE to avoid crashing on broken pipes

    LOG_INFO("Initializing TLS Context...");
    // Assuming cert.pem and key.pem are in the working directory
    // For a real deployment, these paths should come from a config file.
    if (!TlsContext::getInstance().initialize("cert.pem", "key.pem")) {
        LOG_ERROR("Failed to initialize TLS Context. Ensure cert.pem and key.pem exist.");
        return 1;
    }

    LOG_INFO("Initializing Config Manager...");
    // Initialize config manager to fetch targets from the preconfigured endpoint
    // For demonstration, using dummy values.
    ConfigManager::getInstance().initialize("config-server.local", 80, "/api/targets");
    ConfigManager::getInstance().startUpdateThread();

    LOG_INFO("Starting Proxy Server...");
    Server server(port, num_workers);
    global_server = &server;

    if (!server.start()) {
        LOG_ERROR("Failed to start server");
        return 1;
    }

    LOG_INFO("Server running. Press Ctrl+C to stop.");
    server.run();

    return 0;
}
