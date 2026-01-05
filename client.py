import protocol
import pyaudio
import numpy as np
import multiprocessing as mp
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

if __name__ == "__main__":
    server_addr = input("Server IP Address: ")
    server_tcp_port = input("Server TCP Port: ")
    server_udp_port = input("Server UDP Port: ")
    user = input("Username: ")

    if server_tcp_port == '':
        server_tcp_port = protocol.SERVER_TCP_PORT
    else:
        server_tcp_port = int(server_tcp_port)

    if server_udp_port == '':
        server_udp_port = protocol.SERVER_UDP_PORT
        server_tcp_port = int(server_tcp_port)

    tcp_socket = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
    udp_socket = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
    
    udp_socket.bind(('',0))
    udp_port = udp_socket.getsockname()[1]

    tcp_socket.connect((server_addr,server_tcp_port))
    tcp_socket.send(protocol.PREAMBLE_CLIENT +
                    udp_port.to_bytes(2,'big') +
                    user.encode("UTF-8")
            )
    tcp_socket.settimeout(3)
    if tcp_socket.recv(len(protocol.PREAMBLE_SERVER)) != protocol.PREAMBLE_SERVER:
        print("Failed to connect.")
        tcp_socket.close()
        udp_socket.close()
        exit(1)
    data = tcp_socket.recv(8192)
    if data[-len(protocol.PREAMBLE_SERVER_END):] != protocol.PREAMBLE_SERVER_END:
        print("Failed to connect.")
        tcp_socket.close()
        udp_socket.close()
        exit(1)
    print("Connected to server.")
    print("Users:\n\t"+'\n\t'.join(data[:-len(protocol.PREAMBLE_SERVER_END)].decode("UTF-8").split('\n')))

    input()
    tcp_socket.close()
    udp_socket.close()
