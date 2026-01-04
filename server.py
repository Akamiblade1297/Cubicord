import protocol
import socket
import multiprocessing as mp
from bitarray import bitarray

MUTED = 0
MICOF = 1

class Server:
    def __init__(self) -> None:
        self.Connections: list[tuple[socket.socket,tuple[str,int],bytes,bitarray]] = []
        self.ConnectionsLock = mp.Lock()
        self.MainSocket = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
        self.VoiceSocket = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
    
        self.MainSocket.bind(("0.0.0.0", protocol.SERVER_TCP_PORT))
        self.MainSocket.listen(5)

        self.VoiceSocket.bind(("0.0.0.0", protocol.SERVER_UDP_PORT))
    def run(self) -> None:
        print(f"Server listening on 0.0.0.0:{protocol.SERVER_TCP_PORT}")
        print(f"Voice streaming on 0.0.0.0:{protocol.SERVER_UDP_PORT}")
        self.Establisher()
    
    def close(self) -> None:
        self.MainSocket.close()
        for conn in self.Connections:
            conn[0].close()
        self.VoiceSocket.close()

    def broadcast(self, message: bytes) -> None:
        with self.ConnectionsLock:
            for conn in self.Connections:
                try:
                    conn[0].send(message, socket.MSG_NOSIGNAL)
                except socket.error:
                    ''

    def Listener(self, conn: tuple[socket.socket,tuple[str,int],bytes,bitarray]) -> None:
        connection = conn[0]
        username = conn[2]
        while True:
            req = b''
            try:
                req = connection.recv(1024)
                if req == b'':
                    with self.ConnectionsLock:
                        self.Connections.remove(conn)
                        return
            except ConnectionResetError:
                with self.ConnectionsLock:
                    self.Connections.remove(conn)
                    return 

            if req[:len(protocol.CHAT_MESSAGE)] == protocol.CHAT_MESSAGE:
                if not self.message(req[len(protocol.CHAT_MESSAGE):], username):
                    connection.send(
                                protocol.MESSAGE_START +
                                protocol.BAD_MESSAGE +
                                protocol.MESSAGE_END
                            )
            else:
                connection.send(
                        protocol.MESSAGE_START   +
                        protocol.UNKNOWN_REQUEST +
                        req                      +
                        protocol.MESSAGE_END
                    )

    def message(self, message: bytes, username: bytes) -> bool:
        try:
            if not message.decode("UTF-8").isprintable():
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

    def Establisher(self) -> None:
        while True:
            connection, address = self.MainSocket.accept()
            data = connection.recv(len(protocol.PREAMBLE_CLIENT))
            if data != protocol.PREAMBLE_CLIENT:
                connection.close()
                continue

            connection.settimeout(0) # Non-Blocking mode (don't wait for data)
            username = connection.recv(20)
            if username == b'':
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
            print(f"{address[0]}:{address[1]} connected as {username.decode('UTF-8')}")

            conn = (connection, address, username, bitarray(2))
            with self.ConnectionsLock:
                users = map(lambda x: x[2], self.Connections)
                connection.send(b'\n'.join(users))
                self.Connections.append(conn)
                listener = mp.Process(target=self.Listener, args=(conn,))
                listener.start()

if __name__ == "__main__":
    server = Server()
    try:
        server.run()
    except Exception as e:
        print(e)
        server.close()
    except:
        server.close()
