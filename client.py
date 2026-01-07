import protocol
import pyaudio
import numpy as np
import multiprocessing as mp
from multiprocessing.connection import Connection
from bitarray import bitarray
import socket
from ctypes import c_bool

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
    ## ERRORS ##
    UNKERR  = -1
    NOERROR =  0
    PROTVIO =  1
    IPINUSE =  2
    BADMSG  =  3
    UNKREQ  =  4
    CONREF  =  5

    def __init__(self,
                 username: str,
                 server_ip: str,
                 server_tcp_port: int = protocol.SERVER_TCP_PORT,
                 server_udp_port: int = protocol.SERVER_UDP_PORT
                 ) -> None:
        self.Users = mp.Manager().dict()
        self.Username = username.encode("UTF-8")
        self.eChat = mp.Event()
        self.UDPManager = mp.Queue()
        self.TCPManager = mp.Queue()
        self.sIPA = server_ip
        self.sTCP = server_tcp_port
        self.sUDP = server_udp_port
        self.pTCPListener = mp.Process(target=self.TCPListener)
        self.pUDPListener = mp.Process(target=self.UDPListener)
        self.Running = mp.Value(c_bool, False)
    
    def UDPManagerProcess(self, udpp: Connection) -> None:
        sock = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)

        sock.bind(('',0))
        udpp.send(sock.getsockname()[1])
        while True:
            req = self.UDPManager.get()
            match req[0]:
                case b'S':
                    sock.sendto(req[1], req[2])
                case b'R':
                    pipe: Connection = req[2]
                    data, addr = b'', ()
                    while addr != (self.sIPA, self.sUDP):
                        data, addr = sock.recvfrom(req[1])
                    pipe.send(data)
                    pipe.close()
                case b'C':
                    break
                case _:
                    print(f"Unknown request on UDPManager {req}")
        sock.close()
        self.UDPManager.close()
    
    def TCPManagerProcess(self, udpp: Connection) -> None:
        sock = socket.socket(socket.AF_INET, socket.SOCK_STREAM)

        udp_port: int = udpp.recv()
        udpp.close()

        try:
            sock.connect((self.sIPA, self.sTCP))
        except ConnectionRefusedError:
            sock.close()
            self.TCPManager.put(Client.CONREF)
            self.TCPManager.close()
            return

        sock.send(
             protocol.PREAMBLE_CLIENT
           + udp_port.to_bytes(2, 'big')
           + self.Username
           , socket.MSG_NOSIGNAL
        )
        data = sock.recv(len(protocol.PREAMBLE_SERVER))
        if data != protocol.PREAMBLE_SERVER:
            data += sock.recv(1024)
            match data:
                case protocol.ERR_PROTOCOLVIO:
                    self.TCPManager.put(Client.PROTVIO)
                case protocol.ERR_IPINUSE:
                    self.TCPManager.put(Client.IPINUSE)
                case _:
                    self.TCPManager.put(Client.UNKERR)
            sock.close()
            self.TCPManager.close()
            return

        users = sock.recv(1)[0]
        data = sock.recv(8192)
        while users > 0:
            if len(data) == 0:
                data = sock.recv(8192)
            user, data = data.split(b'\n', 1)
            self.Users[user] = User_Info()
        self.TCPManager.put(Client.NOERROR)
        sock.settimeout(0)

        while True:
            req = self.TCPManager.get()
            match req[0]:
                case b'S':
                    sock.send(req[1], socket.MSG_NOSIGNAL)
                case b'R':
                    pipe: Connection = req[2]
                    # if req[3] == True:
                        # sock.settimeout(0)
                    # else:
                    #     sock.settimeout(None)
                    try:
                        data = sock.recv(req[1])
                        if data == b'':
                            mp.Process(target=self.close).run()
                            break
                        pipe.send(data)
                    except ConnectionResetError:
                        mp.Process(target=self.close).run()
                        pipe.close()
                        break
                    except BlockingIOError:
                        pipe.send(b'')
                    pipe.close()
                case b'C':
                    break
                case _:
                    print(f"Unknown request on TCPManager: {req}")
        sock.close()
        self.TCPManager.close()
    def __tcpsend(self, message: bytes) -> None:
        self.TCPManager.put((b'S', message))
        print(self.TCPManager.empty())
    def __tcprecv(self, buffsize: int, nonblocking: bool = False) -> bytes:
        data = b''
        while data == b'':
            pipe1, pipe2 = mp.Pipe()
            self.TCPManager.put((b'R', buffsize, pipe1))
            data = pipe2.recv()
            if nonblocking == True:
                break
        return data
    def __udpsend(self, message: bytes) -> None:
        self.UDPManager.put((b'S', message))
    def __udprecv(self, buffsize: int) -> bytes:
        pipe1, pipe2 = mp.Pipe()
        self.UDPManager.put((b'R', buffsize, pipe1))
        return pipe2.recv()

    def connect(self) -> int:
        udpp1, udpp2 = mp.Pipe()
        mp.Process(target=self.UDPManagerProcess, args=(udpp1,)).start()
        mp.Process(target=self.TCPManagerProcess, args=(udpp2,)).start()
        
        return self.TCPManager.get()

    def run(self) -> int:
        res = self.connect()
        if res != Client.NOERROR:
            return res
        self.Running.value = True
        self.pTCPListener.start()
        self.pUDPListener.start()
        return res
    
    def close(self) -> None:
        if self.pTCPListener != None and self.pTCPListener.is_alive:
            self.pTCPListener.terminate()
        if self.pUDPListener != None and self.pUDPListener.is_alive:
            self.pUDPListener.terminate()
        self.TCPManager.put(b'C')
        self.TCPManager.join_thread()
        self.UDPManager.put(b'C')
        self.UDPManager.join_thread()
        self.Running.value = False

    def chat(self, message: str) -> None:
        if self.Running.value == False:
            print("WARNING: Client is not running")
            self.__tcpsend(
                 protocol.CHAT_MESSAGE
               + message.encode("UTF-8")
            )

    def TCPListener(self) -> None:
        data = self.__tcprecv(1024)
        while True:
            if data == b'':
                data = self.__tcprecv(1024, False)
            else:
                data += self.__tcprecv(1024, True)
            if data[:len(protocol.CHAT_MESSAGE)] == protocol.CHAT_MESSAGE:
                user, data = data[len(protocol.CHAT_MESSAGE):].split(protocol.MESSAGE_START, 1)
                msg, data = data.split(protocol.MESSAGE_END, 1)
                print(f'{user.decode("UTF-8")}: {msg.decode("UTF-8")}')
            elif data[:len(protocol.JOIN_MESSAGE)] == protocol.JOIN_MESSAGE:
                user, data = data[len(protocol.JOIN_MESSAGE):].split(protocol.MESSAGE_END, 1)
                self.Users[user] = User_Info()
            elif data[:len(protocol.DISC_MESSAGE)] == protocol.DISC_MESSAGE:
                user, data = data[len(protocol.DISC_MESSAGE):].split(protocol.MESSAGE_END, 1)
                self.Users.pop(user)
            elif data[:len(protocol.MIC_SWITCH)] == protocol.MIC_SWITCH:
                user, data = data[len(protocol.MIC_SWITCH):].split(protocol.MESSAGE_START, 1)
                mic, data = data.split(protocol.MESSAGE_END, 1)
                self.Users[user].Status[User_Info.MICB] = not mic[0]
            elif data[:len(protocol.MUTE_SWITCH)] == protocol.MUTE_SWITCH:
                user, data = data[len(protocol.MUTE_SWITCH):].split(protocol.MESSAGE_START, 1)
                mute, data = data.split(protocol.MESSAGE_END, 1)
                self.Users[user].Status[User_Info.MUTE] = mute[0]
            elif data[:len(protocol.BAD_MESSAGE)] == protocol.BAD_MESSAGE:
                msg, data = data[len(protocol.BAD_MESSAGE):].split(protocol.MESSAGE_END, 1)
                print(f"Bad message: {msg}")
            elif data[:len(protocol.UNKNOWN_REQUEST):] == protocol.UNKNOWN_REQUEST:
                req, data = data[len(protocol.UNKNOWN_REQUEST):].split(protocol.MESSAGE_END, 1)
                print(f"Unknown request: {req}")
            else:
                print(f"Skipping: {data}")
    def UDPListener(self) -> None:
        return

if __name__ == "__main__":
    user        = input("Username: ")
    server_addr = input("Server IP Address: ")

    client = Client(user, server_addr)
    res = client.run()
    print(res)
    if res != Client.NOERROR:
        print("Failed to connect")
        exit(1)
    try:
        while True:
            msg = input("> ")
            print(client.chat(msg))
    except Exception as e:
        print(e)
        client.close()
    except:
        client.close()
