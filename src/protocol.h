#ifndef PROTOCOL_H
#define PROTOCOL_H
#include "portaudio.h"
#include <stdlib.h>

/* PREAMBLE */
#define PREAMBLE_CLIENT "HELLO, CUBICORD! "
#define PREAMBLE_SERVER "\nHELLO, USER!\n"

#define ERR_PROTOCOLVIO "\nLEARN HOW TO SPEAK\n\n"
#define ERR_IPINUSE     "\nYOUR FACE IS FAMILIAR\n\n"

constexpr size_t USERNAME_MAXL = 20;


/* MESSAGES */
#define CHAT_MESSAGE  "MSG"
#define JOIN_MESSAGE  "JOIN"
#define DISC_MESSAGE  "DISC"
#define MIC_SWITCH    "MIC"
#define MUTE_SWITCH   "MUT"

#define MESSAGE_DEL "\n"

#define ERR_UNKREQ "UNKNOWN REQUEST"
#define ERR_BADMSG "BAD MESSAGE"

constexpr size_t MESSAGE_MAXL = 100;


/* AUDIO */
constexpr int AUDIO_RATE     = 44100;
constexpr int AUDIO_CHUNK    = 256;
constexpr int AUDIO_CHANNELS = 1;

#define       AUDIO_FORMAT     float
constexpr int AUDIO_PA_FORMAT= paFloat32;
constexpr int AUDIO_WIDTH    = sizeof(AUDIO_FORMAT);

constexpr int AUDIO_DATA_SIZE = AUDIO_CHUNK * AUDIO_CHANNELS * AUDIO_WIDTH;


/* SERVER */
#define SERVER_TCP_PORT 34813
#define SERVER_UDP_PORT 30491


#endif
