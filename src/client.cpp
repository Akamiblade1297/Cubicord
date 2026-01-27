#include "client.hpp"
#include "network.hpp"
#include "protocol.h"
#include "funcs.h"
#include <cstring>
#include <netinet/in.h>
#include <sstream>
#include <format>
#include <thread>
#include <mutex>

Client::Client ( std::string user, std::string serv_ip, unsigned short serv_tcp_port, unsigned short serv_udp_port ) {
    username = user;

    bool succ1, succ2;
    main_sock  = new Socket(TCP_Client, serv_ip.c_str(), serv_tcp_port, &succ1);
    voice_sock = new Socket(UDP       , nullptr        , 0            , &succ2);
    if ( !succ1 || !succ2 ) {
        voice_sock->Close();
        error   = BADSOCK;
        running = false;
        return;
    }
    goto PREAMBLE_START;
ERROR_CONNECTION_RESET:
    error = CONNRST;
    running = false;
    return;

PREAMBLE_START:
    unsigned short udp_port = voice_sock->Address().sin_port;
    std::ostringstream msg;
    msg << PREAMBLE_CLIENT
        << std::string((char*)&udp_port, 2)
        << username;
    if ( main_sock->SendAll(msg.str()) != 0 )
        goto ERROR_CONNECTION_RESET;

    std::string preamble;
    if ( main_sock->ReceiveAll(preamble, strlen(PREAMBLE_SERVER)) != 0 )
        goto ERROR_CONNECTION_RESET;
    else if ( preamble != PREAMBLE_SERVER ) {
        error = BADSERV;
        running = false;
        return;
    }

    unsigned char pcount;
    if ( main_sock->ReceiveAll((char*)&pcount, 1) != 0 )
        goto ERROR_CONNECTION_RESET;

    std::string data;
    if ( main_sock->Receive(data, 8096) <= 0 )
        goto ERROR_CONNECTION_RESET;
    
    while ( pcount > 0 ) {
        std::string username = split(data, MESSAGE_DEL, LEFT);
        User_Info* user = new User_Info;
        users.emplace(username, user);
    }

    std::thread listener(&Client::Listener, this, data);
    std::thread worker(&Client::Worker, this);
    std::thread voice_listener(&Client::VoiceListener, this);
    std::thread voice_sender(&Client::VoiceSender, this);
    std::thread mixer(&Client::Mixer, this);

    listener.detach();
    worker.detach();
    voice_listener.detach();
    voice_sender.detach();
    mixer.detach();
    error   = NOERROR;
    running = true;
    listener_running = true;
    worker_running   = true;
    vlistener_running= true;
    vsender_running  = true;
    worker_running   = true;
}

Client::~Client() {
    if ( running ) close();
    for ( auto[username, uinfo] : users )
        delete uinfo;
    delete main_sock;
    delete voice_sock;
}

void Client::close() {
    running = false;
    main_sock->Close();
    voice_sock->Close();

    while ( listener_running || worker_running || vlistener_running || vsender_running || mixer_running ) {}
}

void Client::Listener( std::string data ) {while(running){
    for ( 
        std::string seg = split(data, MESSAGE_DEL, LEFT); 
        seg != "";
        seg = split(data, MESSAGE_DEL, LEFT) 
    ) { pushData(seg); }
    std::string d;
    int len = main_sock->Receive(d, 1024);
    if ( len <= 0 ) {
        listener_running = false;
        pushData("A97THECUBE"); // So worker doesn't block on popData();
        if ( running ) {
            error = BADSOCK;
            close();
        } break;
    } data += d;
}}

void Client::Worker() {while(running){
    std::string req = popData();
    if ( !running ) {
        worker_running = false;
        break;
    }

    if ( req == CHAT_MESSAGE ) {
        std::string user = popData();
        std::string message = popData();
        if ( user == username ) chat_err = NOERROR;
        pushMessage(std::format("{}: {}", user, message));
    } else if ( req == JOIN_MESSAGE ) {
        std::string user = popData();
        users.emplace(user, new User_Info);
        pushMessage(std::format("{} has joined the server", user));
    } else if ( req == DISC_MESSAGE ) {
        std::string user = popData();
        delete users[user];
        users.erase(user);
        pushMessage(std::format("{} has disconnected from server", user));
    } else if ( req == MIC_SWITCH ) {
        std::string muser = popData();
        if ( muser.size() < 2 ) {
            error = PROTVIO;
            close();
            break;
        }
        bool mic = muser[0];
        std::string user = muser.substr(1);

        users[user]->status[MICB] = !mic;
    } else if ( req == MUTE_SWITCH ) {
        std::string muser = popData();
        if ( muser.size() < 2 ) {
            error = PROTVIO;
            close();
            break;
        }
        bool mute = muser[0];
        std::string user = muser.substr(1);

        users[user]->status[MUTE] = mute;
    } else if ( req == ERR_BADMSG ) {
        chat_err = BADMSG;
        pushMessage("BAD MESSAGE");
    } else if ( req == ERR_UNKREQ ) {
        std::string ureq = popData();
        status = std::format("Warning! Unknown request {}", ureq);
    } else {
        status = std::format("Warning! Unknown message {}", req);
    }
}}

void Client::VoiceListener() {while(running) {
    std::string ip;
    unsigned short port;
    std::string data;
    int len = voice_sock->ReceiveFrom(data, AUDIO_DATA_SIZE+USERNAME_MAXL+1, ip, port);
    if ( len <= 0 ) {
        vlistener_running = false;
        if ( running ) {
            error = BADSOCK;
            close();
        } break;
    } else if ( !( ip == main_sock->StrAddress("%I") && port == server_udp ) ) {
        status = "Warning! Received data from unknown endpoint on voice stream";
        continue;
    }

    std::string user = split(data, MESSAGE_DEL, LEFT);
    if ( data.size() != AUDIO_DATA_SIZE || user.size() == 0 || user.size() > USERNAME_MAXL ) {
        vlistener_running = false;
        if ( running ) {
            error = PROTVIO;
            close();
        } break;
    }

    char* audio = new char[AUDIO_DATA_SIZE];
    memcpy(audio, data.c_str(), AUDIO_DATA_SIZE);
    pushAudio(users[user], (AUDIO_FORMAT*)audio);
}}

void Client::VoiceSender() {
    vsender_running = false;
}

void Client::Mixer() {
    mixer_running = false;
}

bool         Client::isRunning() const { return running; }
Client_Error Client::Error()     const { return error;   }

Client_Error Client::chat( std::string message ) {
    std::lock_guard<std::mutex> lock(chat_mu);
    std::ostringstream msg;
    msg << CHAT_MESSAGE
        << MESSAGE_DEL
        << message
        << MESSAGE_DEL;
    main_sock->Send(msg.str());
    chat_err = UNKERR;
    while ( chat_err == UNKERR ) {}
    return chat_err;
}

void Client::mute ( bool mute ) {
    std::ostringstream msg;
    msg << MUTE_SWITCH
        << (char)mute
        << MESSAGE_DEL;
    main_sock->Send(msg.str());
}

void Client::mic ( bool mic ) {
    std::ostringstream msg;
    msg << MUTE_SWITCH
        << (char)mic
        << MESSAGE_DEL;
    main_sock->Send(msg.str());
}

std::string Client::localUser() const { return username; }
std::vector<std::string> Client::userList() const {
    std::vector<std::string> usernames;
    for ( auto[username, _] : users ) {
        usernames.push_back(username);
    } return usernames;
}
Client_Error Client::userStatus( std::string user, Status stat, bool& val ) const {
    if ( ! users.contains(user) ) return NOTFOUND;
    val = users.at(user)->status[val];
    return NOERROR;
}
std::string Client::statusInfo() const { return status; }
