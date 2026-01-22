#ifndef CLIENT_HPP
#define CLIENT_HPP

#include "protocol.h"
#include "network.hpp"
#include <string>
#include <bitset>
#include <queue>
#include <map>
#include <mutex>

enum Status {
    MICB = 0,
    MUTE = 1,
};
struct User_Info {
    double volume = 1;
    std::bitset<2> status;
    std::queue<float> voice_buffer;
    std::mutex voice_mu;
};

enum Client_Error {
    UNKERR  = -1,
    NOERROR =  0,
    PROTVIO =  1,
    IPINUSE =  2,
    BADMSG  =  3,
    UNKREQ  =  4,
    BADSOCK =  5,
    CONNRST =  6,
    BADSERV =  7,
    NOTFOUND=  8,
};
class Client {
private:
    std::map<std::string, User_Info*> users;
    std::string username;
    std::string status;

    bool running;
    bool listener_running;
    bool voice_running;
    Client_Error error;

    Client_Error chat_err;
    std::mutex chat_mu;

    Socket* main_sock;
    Socket* voice_sock;
    std::string server_ip;
    unsigned short server_udp;

    std::queue<std::string> recvdata;
    std::mutex recvdata_mu;

    std::queue<std::string> messages;
    std::mutex messages_mu;

    template <typename T>
    void pushSave ( std::queue<T>& queue, std::mutex& mutex, T data );
    template <typename T>
    void popSave( std::queue<T>& queue, std::mutex& mutex, T& data );

    inline std::string popData() {
        std::string data = "";
        popSave<std::string>(recvdata, recvdata_mu, data);
        return data;
    }
    inline void pushData(std::string data) {
        pushSave<std::string>(recvdata, recvdata_mu, data);
    }

    inline void pushMessage(std::string message){
        pushSave<std::string>(messages, messages_mu, message);
    }

    inline float popAudio(User_Info* user) {
        float audio = 0;
        popSave<float>(user->voice_buffer, user->voice_mu, audio);
        return audio;
    }
    inline void pushAudio(User_Info* user, float data) {
        pushSave<float>(user->voice_buffer, user->voice_mu, data);
    }

    void Listener ( std::string data );
    void Worker ();

    void VoiceChat ();
    void Mixer ();
public:
    Client ( 
            std::string user,
            std::string serv_ip,
            unsigned short serv_tcp_port = SERVER_TCP_PORT,
            unsigned short serv_udp_port = SERVER_UDP_PORT
        );
    ~Client ();

    // Running
    bool         isRunning () const;
    Client_Error Error () const;
    void         close ();

    // Actions
    Client_Error chat ( std::string message );
    void         mute ( bool mute = true );
    void         mic  ( bool mic );

    // Info
    std::string                  localUser  ()                                               const;
    std::vector<std::string>     userList   ()                                               const;
    Client_Error                 userStatus ( std::string username, Status stat, bool& val ) const;
    std::string                  statusInfo ()                                               const;
    inline std::string popMessage () {
        std::string msg = "";
        popSave<std::string>(messages, messages_mu, msg);
        return msg;
    }
};

#endif
