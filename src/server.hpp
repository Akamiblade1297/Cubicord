#ifndef SERVER_HPP
#define SERVER_HPP

#include "network.hpp"
#include <queue>
#include <bitset>
#include <mutex>
#include <atomic>
#include <vector>

#define MUTE 0
#define MICB 1
#define CONN 2
struct Client_Info {
    Socket*        conn;
    std::string    ip;
    unsigned short udp_port;

    std::queue<std::string> recvdata;
    std::mutex recvdata_mu;

    std::string    username;
    std::bitset<3> status;
};

class Server {
private:
    std::atomic<bool> running;
    std::atomic<bool> establisher_running;
    std::atomic<bool> voice_running;
    std::vector<Client_Info*> clients;
    std::mutex client_mu;
    Socket* main_sock;
    Socket* voice_sock;

    void disconnect(Client_Info* client);
    void broadcast(std::string message);
    bool message(std::string message, std::string username);

    void VoiceChat();
    void Establisher();
    void Listener(Client_Info* client);
    void Worker(Client_Info* client);
    std::string recvData(Client_Info* client);

public:
    Server (bool* succ);
    ~Server ();
    void run();
    void close( std::string reason = "Keybord Interrupt");

    bool isRunning();
};

#endif
