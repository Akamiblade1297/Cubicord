#include "client.hpp"
#include "network.hpp"
#include "protocol.h"
#include "funcs.h"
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
    std::thread voice_chat(&Client::VoiceChat, this);

    listener.detach();
    worker.detach();
    voice_chat.detach();
    error   = NOERROR;
    running = true;
    listener_running = true;
    voice_running = true;
}

Client::~Client() {
    if ( running ) close();
    for ( auto[username, uinfo] : users )
        delete uinfo;
    delete main_sock;
    delete voice_sock;
}
template <typename T>
void Client::pushSave ( std::queue<T>& queue, std::mutex& mutex, T data ) {
    if ( !running ) return;
    std::lock_guard<std::mutex> lock(mutex);
    queue.push(data);
}

template <typename T>
void Client::popSave( std::queue<T>& queue, std::mutex& mutex, T& data ) {
    while ( queue.empty() && running ) {}
    if ( !running ) return;
    std::lock_guard<std::mutex> lock(mutex);
    data = queue.front();
    queue.pop();
}

void Client::close() {
    running = false;
    main_sock->Close();
    voice_sock->Close();

    while ( listener_running || voice_running ) {}
}

void Client::Listener( std::string data ) {while(1){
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

void Client::Worker() {while(1){
    std::string req = popData();
    if ( !listener_running ) break;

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

void Client::VoiceChat() {
    voice_running = false;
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
