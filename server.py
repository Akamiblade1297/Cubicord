import protocol
import socket
import multiprocessing as mp
from bitarray import bitarray

class Client_Info:
    def __init__(self,
                 conn: socket.socket,
                 ip: str,
                 tcp_port: int,
                 udp_port: int,
                 username: bytes,
                 status: bitarray = bitarray(2)):
        self.Connection = conn
        self.IP         = ip
        self.TCP_Port   = tcp_port
        self.UDP_Port   = udp_port
        self.Username   = username
        self.Status     = status
    # Status indexes
    MUTED = 0
    MICB  = 1

class Server:
    def __init__(self) -> None:
        self.Clients: list[Client_Info] = []
        self.ClientsLock = mp.Lock()
        self.MainSocket = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
        self.VoiceSocket = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
    
        self.MainSocket.bind(("0.0.0.0", protocol.SERVER_TCP_PORT))
        self.MainSocket.listen(5)

        self.VoiceSocket.bind(("0.0.0.0", protocol.SERVER_UDP_PORT))

    def broadcast(self, message: bytes) -> None:
        with self.ClientsLock:
            for client in self.Clients:
                try:
                    client.Connection.send(message, socket.MSG_NOSIGNAL)
                except socket.error:
                    ''

    def message(self, message: bytes, username: bytes) -> bool:
        try:
            if not message.decode("UTF-8").isprintable() or len(message) > protocol.MESSAGE_MAXL:
                return False
        except:
            return False

        self.broadcast(
                protocol.CHAT_MESSAGE  + 
                username               + 
                protocol.MESSAGE_START +
                message                +
                protocol.MESSAGE_END
            )
        return True

    def VoiceChat(self) -> None:
        while True:
            data, addr = self.VoiceSocket.recvfrom(protocol.AUDIO_CHUNK*protocol.AUDIO_WIDTH)
            username = b''
            with self.ClientsLock:
                for client in self.Clients:
                    if client.IP == addr[0] and client.UDP_Port == addr[1]:
                        username = client.Username
                        break
                else:
                    continue
                
                for client in self.Clients:
                    if client.IP != addr[0]:
                        self.VoiceSocket.send(username +
                                              protocol.MESSAGE_START+
                                              data)
                        

    def Listener(self, client: Client_Info) -> None:
        while True:
            req = b''
            try:
                req = client.Connection.recv(1024)
                if req == b'':
                    with self.ClientsLock:
                        self.Clients.remove(client)
                        return
            except ConnectionResetError:
                with self.ClientsLock:
                    self.Clients.remove(client)
                    return 

            if req[:len(protocol.CHAT_MESSAGE)] == protocol.CHAT_MESSAGE:
                if not self.message(req[len(protocol.CHAT_MESSAGE):], client.Username):
                    client.Connection.send(
                                protocol.MESSAGE_START +
                                protocol.BAD_MESSAGE +
                                protocol.MESSAGE_END
                            )
            else:
                client.Connection.send(
                        protocol.MESSAGE_START   +
                        protocol.UNKNOWN_REQUEST +
                        req                      +
                        protocol.MESSAGE_END
                    )

    def Establisher(self) -> None:
        while True:
            connection, address = self.MainSocket.accept()
            ip, tcp_port = address
            data = connection.recv(len(protocol.PREAMBLE_CLIENT))
            if data != protocol.PREAMBLE_CLIENT:
                connection.close()
                continue

            connection.settimeout(0) # Non-Blocking mode (don't wait for data)
            udp_port = int.from_bytes(connection.recv(2), 'big')
            username = connection.recv(protocol.USERNAME_MAXL+1)
            if username == b'' or len(username) > protocol.USERNAME_MAXL:
                connection.send(protocol.ERR_NOUSERNAME)
                connection.close()
                continue

            try:
                if not username.decode("UTF-8").isprintable():
                    print(username)
                    connection.send(protocol.ERR_BADUSERNAME)
                    connection.close()
                    continue
            except:
                connection.send(protocol.ERR_BADUSERNAME)
                connection.close()
                continue
            connection.settimeout(None) # Blocking mode (wait for data)

            connection.send(protocol.PREAMBLE_SERVER)

            client = Client_Info(connection, ip, tcp_port, udp_port, username, bitarray(2))
            with self.ClientsLock:
                users = map(lambda x: x.Username, self.Clients)
                connection.send(b'\n'.join(users) + protocol.PREAMBLE_SERVER_END)
                self.Clients.append(client)
                listener = mp.Process(target=self.Listener, args=(client,))
                listener.start()
                print(f"{address[0]}:{address[1]} connected as {username.decode('UTF-8')}")

    def run(self) -> None:
        print(f"Server listening on 0.0.0.0:{protocol.SERVER_TCP_PORT}")
        print(f"Voice streaming on 0.0.0.0:{protocol.SERVER_UDP_PORT}")
        self.Establisher()
    
    def close(self) -> None:
        self.MainSocket.close()
        for client in self.Clients:
            client.Connection.close()
        self.VoiceSocket.close()

if __name__ == "__main__":
    server = Server()
    try:
        server.run()
    except Exception as e:
        print(e)
        server.close()
    except:
        server.close()
