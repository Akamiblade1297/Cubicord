#include <iostream>
#include <portaudio.h>
#include <thread>
#include "client.hpp"

void messager( Client* client, bool* running ) {while(client->isRunning()){
    std::string msg = client->popMessage();
    std::cout << msg << '\n';
}*running=false;}

int main () {
    PaError err = Pa_Initialize();
    if ( err != paNoError ) {
        std::cout << Pa_GetErrorText(err) << std::endl;
        exit(1);
    }
    Client* client = new Client("A97", "127.0.0.1");

    bool running = true;
    std::thread msgr(messager, client, &running);
    msgr.detach();

    client->chat("Hello, Cubicord!");

    while (client->isRunning()) {
        std::string input;
        std::cin >> input;
        if ( input == "EOC" ) {
            client->close();
            break;
        }
        client->chat(input);
        std::cout << std::flush;
    } std::cout << client->Error();
    while (running){};
    delete client;
    Pa_Terminate();
}
