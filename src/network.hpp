#ifndef NETWORK_HPP
#define NETWORK_HPP

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define socklen_t int
#include <windows.h>
#include <winsock2.h>
#include <ws2tcpip.h>
#else
#include <sys/socket.h>
#include <arpa/inet.h>
#include <unistd.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <csignal>
#define SOCKET int
#define INVALID_SOCKET (-1)
#define SOCKET_ERROR (-1)
#define closesocket close
#endif
#include <string>
#include <cstring>

enum SocketType {
    UDP,
    TCP_Client,
    TCP_Listener,
};

/**
 * @brief Socket wrapper
 */
class Socket {
private:
  int sockfd;
  SocketType socktp;
  fd_set readfd;
  sockaddr_in addr;
  struct timeval timeout;
  int reuse_opt;
public:
  // struct timeval timeout_opt;

 /**
  * @brief Initialize networking
  */
  static void NetworkInit () {
#ifdef _WIN32
    WSAData wsaData;
    WORD DllVersion = MAKEWORD(2,2);
    if ( WSAStartup(DllVersion, &wsaData) != 0 ) exit(1);
#else
  signal(SIGPIPE, SIG_IGN);
#endif
  }

  /**
   * @brief Cleanup networking
   */
  static void NetworkClean () {
#ifdef _WIN32
    WSACleanup();
#endif
  }

  /**
   * @brief Create a new socket
   *
   * @param tp Socket type (UDP, TCP_Client, TCP_Listener)
   * @param ip IP Address to bind or connect(TCP)
   * @param port Port to bind or connect(TCP)
   * @param success Pointer to a result
   */
  Socket ( SocketType tp, const char* ip = nullptr, unsigned short port = 0, bool* success = nullptr, bool reuse = false );

  /**
   * @brief Wrap an existing socket
   *
   * @param fd Socket FD
   * @param addr Socket Address
   */
  Socket ( int fd, SocketType tp, sockaddr_in* addr );

  ~Socket ();

  /**
   * @brief Accept a connection(TCP Listener)
   */
  Socket* Accept();

  /**
   * @brief Send message to peer(TCP Client)
   *
   * @param message Message to send
   * @return Sent message length if Success, -1 if Failure
   */
  int Send ( const std::string& message );

  /**
   * @brief Send whole message to peer(TCP Client)
   *
   * @param message Message to send
   * @return 0 if Success, -1 if Failure
   */
  int SendAll ( const std::string& message );

  /**
   * @brief Receive message from peer(TCP Client)
   *
   * @param buffer Buffer to store received message
   * @param bufsize Maximum size of received message
   * @param t_sec Timeout seconds
   * @param t_usec Timeout microseconds
   * @return Message length if success, -1 if Failure
   */
  int Receive ( std::string& buffer, size_t bufsize, int t_sec = -1, int t_usec = 0 );

  /**
   * @brief Receive message from peer(TCP Client)
   *
   * @param buffer Buffer to store received message
   * @param bufsize Maximum size of received message
   * @param t_sec Timeout seconds
   * @param t_usec Timeout microseconds
   * @return Message length if success, -1 if Failure
   */
  int Receive ( char* buffer, size_t bufsize, int t_sec = -1, int t_usec = 0 );

  /**
   * @brief Receive message from peer of bufsize length(TCP Client)
   *
   * @param buffer Buffer to store received message
   * @param bufsize Maximum size of received message
   * @param t_sec Timeout seconds
   * @param t_usec Timeout microseconds
   * @return 0 if success, -1 if Failure
   */
  int ReceiveAll ( std::string& buffer, size_t bufsize, int t_sec = -1, int t_usec = 0 );

  /**
   * @brief Receive message from peer of bufsize length(TCP Client)
   *
   * @param buffer Buffer to store received message
   * @param bufsize Maximum size of received message
   * @param t_sec Timeout seconds
   * @param t_usec Timeout microseconds
   * @return 0 if success, -1 if Failure
   */
  int ReceiveAll ( char* buffer, size_t bufsize, int t_sec = -1, int t_usec = 0 );

  /**
   * @brief Send message to endpoint(UDP)
   * @param message Message to send
   * @param end_addr Endpoint address info
   * @return Message length if success, -1 if Failure
   */
  int SendTo ( const std::string& message, sockaddr_in* end_addr );

  /**
   * @brief Send message to endpoint(UDP)
   * @param message Message to send
   * @param ip IP Address of endpoint
   * @param port Port of endpoint
   * @return Message length if success, -1 if Failure
   */
  int SendTo ( const std::string& message, std::string ip, unsigned short port );

  /**
   * @brief Receive message from endpoint(UDP)
   * @param buffer Buffer to store received message
   * @param bufsize Maximum size of received message
   * @param end_addr Buffer to store endpoint address info
   * @param t_sec Timeout seconds
   * @param t_usec Timeout microseconds
   */
  int ReceiveFrom ( std::string& buffer, size_t bufsize, sockaddr_in* end_addr, int t_sec = -1, int t_usec = 0 );
/**
   * @brief Receive message from endpoint(UDP)
   * @param buffer Buffer to store received message
   * @param bufsize Maximum size of received message
   * @param ip Buffer to store endpoint IP Address
   * @param port Buffer to store endpoint Port
   * @param t_sec Timeout seconds
   * @param t_usec Timeout microseconds
   */
  int ReceiveFrom ( std::string& buffer, size_t bufsize, std::string& ip, unsigned short& port, int t_sec = -1, int t_usec = 0 );

  /**
   * @brief Receive message from endpoint(UDP)
   * @param buffer Buffer to store received message
   * @param bufsize Maximum size of received message
   * @param end_addr Buffer to store endpoint address info
   * @param t_sec Timeout seconds
   * @param t_usec Timeout microseconds
   */
  int ReceiveFrom ( char* buffer, size_t bufsize, sockaddr_in* end_addr, int t_sec = -1, int t_usec = 0 );

  /**
   * @brief Receive message from endpoint(UDP)
   * @param buffer Buffer to store received message
   * @param bufsize Maximum size of received message
   * @param ip Buffer to store endpoint IP Address
   * @param port Buffer to store endpoint Port
   * @param t_sec Timeout seconds
   * @param t_usec Timeout microseconds
   */
  int ReceiveFrom ( char* buffer, size_t bufsize, std::string& ip, unsigned short& port, int t_sec = -1, int t_usec = 0 );

  void Close ();

  /**
   * @brief Get Address info
   * @return sockaddr_in structure
   */
  sockaddr_in Address () const;

  /**
   * @brief Get formatted address string
   * @param format String format
   * @return Formatted address string
   */
  std::string StrAddress( const char* format ) const;
};

#endif // NETWORK_H
