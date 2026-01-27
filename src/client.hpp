#ifndef CLIENT_HPP
#define CLIENT_HPP

#include "protocol.h"
#include "network.hpp"
#include <algorithm>
#include <portaudio.h>
#include <atomic>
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
    std::queue<AUDIO_FORMAT*> voice_buffer;
    std::mutex voice_mu;
};

struct Voice_Info {
    std::string ip;
    unsigned short port;
    Socket** voice_sock;
    std::map<std::string, User_Info*>* users;
    std::string username;
    std::atomic<bool>* running;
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
    AUDIOERR=  9,
};
class Client {
private:
    std::map<std::string, User_Info*> users;
    std::mutex users_mu;

    std::string username;
    std::string status;

    std::atomic<bool> running;
    std::atomic<bool> listener_running;
    std::atomic<bool> worker_running;
    std::atomic<bool> vlistener_running;
    std::atomic<bool> mixer_running;
    Client_Error error;

    PaStream* voice_stream;
    PaStreamParameters voice_input_params;
    PaStreamParameters voice_output_params;
    PaDeviceIndex voice_input_device;
    PaDeviceIndex voice_output_device;
    Voice_Info vinfo;

    std::atomic<Client_Error> chat_err;
    std::mutex chat_mu;

    Socket* main_sock;
    Socket* voice_sock;
    std::string server_ip;
    unsigned short server_udp;

    std::queue<std::string> recvdata;
    std::mutex recvdata_mu;

    std::queue<std::string> messages;
    std::mutex messages_mu;

    void getAudioDevices ();

    template <typename T>
    void pushSave ( std::queue<T>& queue, std::mutex& mutex, T data ) {
        if ( !running ) return;
        std::lock_guard<std::mutex> lock(mutex);
        queue.push(data);
    }
    template <typename T>
    void popSave( std::queue<T>& queue, std::mutex& mutex, T& data ) {
        while ( queue.empty() && running ) {}
        if ( !running ) return;
        std::lock_guard<std::mutex> lock(mutex);
        data = queue.front();
        queue.pop();
    }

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

    inline AUDIO_FORMAT* popAudio(User_Info* user) {
        AUDIO_FORMAT* audio = nullptr;
        popSave<AUDIO_FORMAT*>(user->voice_buffer, user->voice_mu, audio);
        return audio;
    }
    inline void pushAudio(User_Info* user, AUDIO_FORMAT* data) {
        pushSave<AUDIO_FORMAT*>(user->voice_buffer, user->voice_mu, data);
    }

    void Listener ( std::string data );
    void Worker ();

    void VoiceListener ();
    void Mixer ();

    static int VoiceSender (
            const void* input, void* output,
            unsigned long frameCount,
            const PaStreamCallbackTimeInfo* timeInfo,
            PaStreamCallbackFlags statusFlags,
            void* userData)
    {
        Voice_Info* vinfo = static_cast<Voice_Info*>(userData);
        if ( !vinfo->running->load() )
            return paComplete;
        if ( vinfo->users->empty() )
            return paContinue;
        User_Info* user = vinfo->users->at(vinfo->username);
        if ( user->status.test(MICB) || user->status.test(MUTE) )
            return paContinue;

        const char* in = static_cast<const char*>(input);
        std::string data(AUDIO_DATA_SIZE, '\0');
        for ( size_t i = 0 ; i < AUDIO_DATA_SIZE ; i++ ) {
            data[i] = in[i]*user->volume;
        }

        (*vinfo->voice_sock)->SendTo(data, vinfo->ip, vinfo->port);
        const AUDIO_FORMAT* inf = static_cast<const AUDIO_FORMAT*>(input);
        AUDIO_FORMAT* outf = static_cast<AUDIO_FORMAT*>(output);
        std::copy(inf, inf+frameCount, outf);
        return paContinue;
    }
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
