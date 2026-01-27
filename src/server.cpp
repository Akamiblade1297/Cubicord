#include "server.hpp"
#include "protocol.h"
#include "funcs.h"
#include <iostream>
#include <mutex>
#include <netinet/in.h>
#include <sstream>
#include <string>
#include <thread>
#include <vector>

#define PREAMBLE_TIMEOUT  1,0   // seconds, microseconds
#define ESTABLISH_TIMEOUT 0,500 // seconds, microseconds

Server::Server(bool* succ) : running(false) {
    bool succ1, succ2;
    main_sock  = new Socket(TCP_Listener, "0.0.0.0", SERVER_TCP_PORT, &succ1, true);
    voice_sock = new Socket(UDP         , "0.0.0.0", SERVER_UDP_PORT, &succ2, true);
    if ( !( succ1 && succ2 ) ) {
        *succ = false;
        return;
    }
    *succ = true;

    establisher_running.store(true);
    voice_running.store(true);
}

Server::~Server() {
    if ( running ) close();

    delete main_sock;
    delete voice_sock;
}

void Server::disconnect ( Client_Info* client ) {
    {
        std::lock_guard<std::mutex> lock(client_mu);
        for ( size_t i = 0 ; i < clients.size() ; i++ )
            if ( clients[i]->username == client->username ) {
                clients.erase(clients.begin()+i);
                break;
            }
    }
    delete client->conn;
    client->status[CONN] = false; // Tell worker to stop
    std::ostringstream msg;
    msg << DISC_MESSAGE
        << MESSAGE_DEL
        << client->username
        << MESSAGE_DEL;
    broadcast(msg.str());
    std::cout << client->username << " disconnected\n"; 
}

void Server::broadcast ( std::string message ) {
    std::lock_guard<std::mutex> lock(client_mu);
    for ( Client_Info* client : clients )
        client->conn->Send(message); 
}

bool Server::message ( std::string message, std::string username ) {
    std::ostringstream msg;
    msg << CHAT_MESSAGE
        << MESSAGE_DEL
        << username
        << MESSAGE_DEL
        << message
        << MESSAGE_DEL;
    broadcast(msg.str());
    return true;
}

void Server::VoiceChat () {while(1){
    sockaddr_in addr;
    std::string data;
    int res = voice_sock->ReceiveFrom(data, AUDIO_DATA_SIZE, &addr);
    if ( res <= 0 ) {
        std::cout << "Voice stream closed\n"; 
        voice_running = false;
        // delete voice_sock;
        if (running) close("Voice socket corrupted");
        break;
    } else if ( res < AUDIO_DATA_SIZE ) {
        data += std::string(0, AUDIO_DATA_SIZE-res);
    }

    std::string msg;
    std::string username; 
    int l = 0;
    int found = -1;
    for ( int r = 0 ; ( l < found || r < clients.size() ) ; r++ ) {
        if ( found != -1 ) {
            if ( r < clients.size() )
                voice_sock->SendTo(msg, clients[r]->ip, clients[r]->udp_port);
            if ( l < found ) {
                voice_sock->SendTo(msg, clients[l]->ip, clients[l]->udp_port);
                l++;
            } 
        } else if ( r < clients.size() ) {
            if ( clients[r]->conn->Address().sin_addr.s_addr == addr.sin_addr.s_addr ) {
                username = clients[r]->username;               
                found = r;
                msg = username + MESSAGE_DEL + data;
            }
        } else break;
    } 
}}

void Server::Listener ( Client_Info* client ) {
std::string data;
while(1){
    std::string d;
    int len = client->conn->Receive(d, 1024);
    if ( len <= 0 ) {
        disconnect(client);
        break;
    } data += d;
    for ( 
        std::string seg = split(data, MESSAGE_DEL, LEFT); 
        seg != "";
        seg = split(data, MESSAGE_DEL, LEFT) 
    ) {
        std::lock_guard<std::mutex> lock(client->recvdata_mu);
        client->recvdata.push(seg);
    }
}}

std::string Server::recvData ( Client_Info* client ) {
    while ( client->recvdata.empty() ) {}

    std::lock_guard<std::mutex> lock(client->recvdata_mu);
    std::string data = client->recvdata.front();
    client->recvdata.pop();
    return data;
}

void Server::Worker ( Client_Info* client ) {while(1){
    if ( client->status[CONN] == false ) {
        delete client;
        break;
    }
    std::string req = recvData(client);
    if ( req == CHAT_MESSAGE ) {
        std::string msg = recvData(client);
        if ( ! message(msg, client->username) ) {
            std::ostringstream response;
            response << ERR_BADMSG
                     << MESSAGE_DEL
                     << msg
                     << MESSAGE_DEL;
            client->conn->Send(response.str());
        }
    } else if ( req == MIC_SWITCH ) {
        std::string mcs = recvData(client);
        if ( mcs.size() != 1 ) {}
        bool mic = mcs[0];
        client->status[MICB] = !mic;

        std::ostringstream msg;
        msg << MIC_SWITCH
            << MESSAGE_DEL
            << (char)mic
            << client->username
            << MESSAGE_DEL;
        broadcast(msg.str());
    } else if ( req == MUTE_SWITCH ) {
        std::string mcs = recvData(client);
        if ( mcs.size() != 1 ) {}
        bool mute = mcs[0];
        client->status[MUTE] = mute;

        std::ostringstream msg;
        msg << MUTE_SWITCH
            << MESSAGE_DEL
            << (char)mute
            << client->username
            << MESSAGE_DEL;
        broadcast(msg.str());
    } else if ( req == DISC_MESSAGE ) {
        client->conn->Close(); // Let Listener handle disconnection
    } else {
        std::ostringstream msg;
        msg << ERR_UNKREQ
            << MESSAGE_DEL;
        client->conn->Send(msg.str());
    } 
}}

void Server::Establisher () {while(1){
    Socket* conn = main_sock->Accept();
    if ( conn == nullptr ) {
        std::cout << "Establisher closed\n";
        establisher_running = false;
        // delete main_sock;
        if (running) close("Main socket corrupted");
        break;
    }
    std::string ip = conn->StrAddress("%I");
    {
        std::lock_guard<std::mutex> lock(client_mu);
        for ( Client_Info* client : clients ) {
            if ( client->ip == ip ) {
                conn->SendAll(ERR_IPINUSE);
                conn->Close();
                continue;
            }
        }
    }
    std::string data;
    int res = conn->ReceiveAll(data, strlen(PREAMBLE_CLIENT), PREAMBLE_TIMEOUT);
    if ( res == -1 || data != PREAMBLE_CLIENT ) {
        conn->Close();
        continue;
    }
    unsigned short udp_port;
    conn->ReceiveAll((char*)&udp_port, 2, ESTABLISH_TIMEOUT);
    udp_port = ntohs(udp_port);

    std::string username;
    res = conn->Receive(username, USERNAME_MAXL+1, ESTABLISH_TIMEOUT);
    if ( res == -1 || res > USERNAME_MAXL ) {
        conn->Send(ERR_PROTOCOLVIO);
        conn->Close();
        continue;
    }

    {
        std::lock_guard<std::mutex> lock(client_mu);
        std::ostringstream response;
        response << PREAMBLE_SERVER
                 << (unsigned char)clients.size();
        for ( Client_Info* client : clients ) {
            response << client->username << MESSAGE_DEL;
        }

        conn->SendAll(response.str());

        Client_Info* new_client = new Client_Info;
        new_client->ip       = ip;
        new_client->conn     = conn;
        new_client->udp_port = udp_port;
        new_client->username = username;
        new_client->status[CONN] = true;
        clients.push_back(new_client);

        std::thread listener(&Server::Listener, this, new_client);
        std::thread worker(&Server::Worker, this, new_client);
        listener.detach();
        worker.detach();
    } std::cout << conn->StrAddress("%I") << " connected as " << username << '\n';
    std::ostringstream msg;
    msg << JOIN_MESSAGE
        << MESSAGE_DEL
        << username
        << MESSAGE_DEL;
    broadcast(msg.str());
}}

void Server::run() {
    running = true;
    std::thread voice_chat = std::thread(&Server::VoiceChat, this);
    std::thread establisher = std::thread(&Server::Establisher, this);
    voice_chat.detach();
    establisher.detach();

    std::cout << "Server started. Use Ctrl+C to stop\n"
              << "Server listening on 0.0.0.0:" << SERVER_TCP_PORT << '\n'
              << "Voice streaming on 0.0.0.0:" << SERVER_UDP_PORT << std::endl;
}

void Server::close( std::string reason ) {
    std::cout << "Stopping: " << reason << std::endl;
    running = false;
    for ( Client_Info* client : clients ) {
        client->conn->Close();
    }

    main_sock->Close();
    voice_sock->Close();
    while ( establisher_running.load() || voice_running.load() || !clients.empty() ) {}
}

bool Server::isRunning() { return running; }
