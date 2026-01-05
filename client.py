import protocol
import pyaudio
import numpy as np
import multiprocessing as mp
from bitarray import bitarray
import socket

match protocol.AUDIO_WIDTH:
    case 1:
        PA_FORMAT = pyaudio.paInt8
        NP_FORMAT = np.int8
    case 2:
        PA_FORMAT = pyaudio.paInt16
        NP_FORMAT = np.int16
    case 3:
        PA_FORMAT = pyaudio.paInt24
        NP_FORMAT = np.int32
    case 4:
        PA_FORMAT = pyaudio.paInt32
        NP_FORMAT = np.int32

class User_Info:
    STATUS_LENGTH = 2
    MUTE = 0
    MICB = 1
    def __init__(self) -> None:
        self.Volume: int      = 1
        self.Status: bitarray = bitarray(User_Info.STATUS_LENGTH)

class Client:
    UNKERR  =-1
    NOERROR = 0
    PROTVIO = 1
    IPINUSE = 2
    BADMSG  = 3
    UNKREQ  = 4
    def __init__(self,
                 username: str,
                 server_ip: str,
                 server_tcp_port: int = protocol.SERVER_TCP_PORT,
                 server_udp_port: int = protocol.SERVER_UDP_PORT
                 ) -> None:
        self.Users:    dict[bytes, User_Info] = {}
        self.Username: bytes = username.encode("UTF-8")
        self.cTCP: socket.socket = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
        self.cUDP: socket.socket = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
        self.sIPA: str = server_ip
        self.sTCP: int = server_tcp_port
        self.sUDP: int = server_udp_port

    def connect(self) -> int:
        self.cUDP.bind(('',0))
        self.cTCP.connect((self.sIPA, self.sTCP))
        self.cTCP.send(
                protocol.PREAMBLE_CLIENT                      + 
                self.cUDP.getsockname()[1].to_bytes(2, 'big') +
                self.Username,
                socket.MSG_NOSIGNAL
            ) 

        data = self.cTCP.recv(len(protocol.PREAMBLE_SERVER))
        if data != protocol.PREAMBLE_SERVER:
            data += self.cTCP.recv(1024)
            match data:
                case protocol.ERR_PROTOCOLVIO:
                    return Client.PROTVIO
                case protocol.ERR_IPINUSE:
                    return Client.IPINUSE
                case _:
                    return Client.UNKERR
        
        users = self.cTCP.recv(1)[0]
        data = self.cTCP.recv(8192)
        while users > 0:
            if len(data) == 0:
                data = self.cTCP.recv(8192)
            user, data = data.split(b'\n', 1)
            self.Users[user] = User_Info()

        return Client.NOERROR

if __name__ == "__main__":
    user        = input("Username: ")
    server_addr = input("Server IP Address: ")

    client = Client(user, server_addr)
    print(client.connect())
    input()
