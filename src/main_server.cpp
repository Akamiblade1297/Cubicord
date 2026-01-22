#include <iostream>
#include "server.hpp"

Server* server;

#ifdef _WIN32
#include <windows.h>
BOOL WINAPI sig_handler ( DWORD dwCtrlType ) {
    if ( dwCtrlType == CTRL_C_EVENT ) {
        std::cout << '\n';
        server->close();
        return TRUE;
    } return FALSE;
}
#else
#include <csignal>
void sig_handler (int sig) {
    (void)sig;
    std::cout << '\n';
    server->close();
}
#endif

int main () {
#ifdef _WIN32
    SetConsoleCtrlHandler(sig_handler, TRUE);
#else
    signal(SIGINT, sig_handler);
#endif
    bool succ;
    server = new Server(&succ);
    if ( ! succ ) {
        std::cerr << "Failed to start server" << std::endl;
        exit(1);
    }
    server->run();
    while ( server->isRunning() ) {}
    delete server;
}
