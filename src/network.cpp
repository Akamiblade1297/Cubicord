#include "network.hpp"
#include <iostream>
#include <arpa/inet.h>
#include <asm-generic/socket.h>
#include <bits/types/struct_timeval.h>
#include <cstring>
#include <netinet/in.h>
#include <sstream>
#include <stdexcept>
#include <string>
#include <sys/socket.h>
#include <ostream>

Socket::Socket ( SocketType tp, const char* ip, unsigned short port, bool* success, bool reuse ) {
    socktp = tp;
    addr.sin_family = AF_INET;
    addr.sin_port = htons(port);
    if ( ip == nullptr || strcmp(ip, "0.0.0.0") == 0 )
        addr.sin_addr.s_addr = htonl(INADDR_ANY);
    else
        addr.sin_addr.s_addr = inet_addr(ip);

    if ( socktp == TCP_Client || socktp == TCP_Listener ) {

        sockfd = socket(AF_INET, SOCK_STREAM, 0);
        if ( sockfd == INVALID_SOCKET ) {
            std::cout << "[WARNING] Failed to create socket" << std::endl;
            *success = false;
            return;
        }
        if ( reuse ) {
            reuse_opt = 1;
            setsockopt(sockfd, SOL_SOCKET, SO_REUSEADDR, &reuse_opt, sizeof(reuse_opt));
        }
        if ( socktp == TCP_Client ) {
            if ( connect( sockfd, (struct sockaddr*)&addr, sizeof(addr) ) == -1 ) {
                std::cout << "[WARNING] Failed to connect socket" << std::endl;
                *success = false;
                return;
            }
        } else {
            if ( bind(sockfd, (struct sockaddr*)&addr, sizeof(addr)) < 0
              || listen(sockfd, 5) < 0 ) {
                std::cout << "[WARNING] Failed to bind socket" << std::endl;
                *success = false;
                return;
            }
        }
    } else {
        sockfd = socket(AF_INET, SOCK_DGRAM, 0);
        if ( sockfd == INVALID_SOCKET ) {
            std::cout << "[WARNING] Failed to create socket" << std::endl;
            *success = false;
            return;
        }
        if ( reuse ) {
            reuse_opt = 1;
            setsockopt(sockfd, SOL_SOCKET, SO_REUSEADDR, &reuse_opt, sizeof(reuse_opt));
        }
        if ( ip != nullptr || port != 0 ) {
            if ( bind(sockfd, (struct sockaddr*) &addr, sizeof(addr)) < 0 ) {
                std::cout << "[WARNING] Failed to bind socket" << std::endl;
                *success = false;
                return;
            }
            socklen_t addrlen = sizeof(addr);
            getsockname(sockfd, (struct sockaddr*)&addr, &addrlen);
        }
    } 
    FD_ZERO(&readfd);
    FD_SET(sockfd, &readfd);
    // timeout_opt.tv_sec = 0;
    // timeout_opt.tv_usec = 50;
    // setsockopt(sockfd, SOL_SOCKET, SO_RCVTIMEO, (const char*)&timeout_opt, sizeof(timeout_opt));
    // setsockopt(sockfd, SOL_SOCKET, SO_SNDTIMEO, (const char*)&timeout_opt, sizeof(timeout_opt));
    *success = true;
}

Socket::Socket ( int fd, SocketType tp, sockaddr_in* addr ) {
    socktp = tp;
    if ( addr != nullptr )
        this->addr = *addr;
    sockfd = fd;
    FD_ZERO(&readfd);
    FD_SET(sockfd, &readfd);
}

Socket::~Socket () {
    try {
#ifdef _WIN32
      shutdown(sockfd, SD_BOTH);
#else
      shutdown(sockfd, SHUT_RDWR);
#endif
      closesocket(sockfd);
    } catch ( ... ) {}
}

Socket* Socket::Accept () {
    if ( socktp != TCP_Listener )
        throw std::runtime_error("This socket doesn't support 'Accept' method");
    sockaddr_in ac_addr;
    socklen_t addrlen = sizeof(ac_addr);
    int ac_fd = accept(sockfd, (struct sockaddr*)&ac_addr, &addrlen);

    if ( ac_fd == INVALID_SOCKET ) return nullptr;
    else return new Socket(ac_fd, TCP_Client, &ac_addr);
}

int Socket::Send ( const std::string& message ) {
    if ( socktp != TCP_Client )
        throw std::runtime_error("This socket doesn't support 'Send' method");
    return send(sockfd, message.c_str(), message.size(), 0);
}

int Socket::SendAll ( const std::string& message ) {
    size_t sent = 0;
    while ( sent < message.size() ) {
        int res = Send(message.substr(sent));
        if ( res == -1 )
            return -1;
        sent += res;
    } return 0;
}

int Socket::Receive ( std::string& buffer, size_t bufsize, int t_sec, int t_usec ) {
    char* buf = new char[bufsize];
    int len = Receive ( buf, bufsize, t_sec, t_usec );
    if ( len > 0 )
        buffer.assign(buf, len);
    delete[] buf;
    return len;
}

int Socket::Receive ( char* buffer, size_t bufsize, int t_sec, int t_usec ) {
    if ( socktp != TCP_Client )
        throw std::runtime_error("This socket doesn't support 'Receive' method");
    if ( t_sec >= 0 ) {
      timeout.tv_sec = t_sec;
      timeout.tv_usec = (t_usec >= 0) ? t_usec : 0;
      if      ( select(sockfd+1, &readfd, NULL, NULL, &timeout) <= 0 ) return -1;
    } else if ( select(sockfd+1, &readfd, NULL, NULL, NULL) <= 0 ) return -1;
    int len = recv(sockfd, buffer, bufsize, 0);
    return len;
}

int Socket::ReceiveAll ( std::string& buffer, size_t bufsize, int t_sec, int t_usec ) {
    char* buf = new char[bufsize];
    int res = ReceiveAll( buf, bufsize, t_sec, t_usec );
    buffer.assign(buf, bufsize);
    delete[] buf;
    return res;
}

int Socket::ReceiveAll ( char* buffer, size_t bufsize, int t_sec, int t_usec ) {
    size_t received = 0;
    timeout.tv_sec = t_sec;
    timeout.tv_usec = t_usec;
    while ( received < bufsize ) {
        int res = Receive( buffer+received, bufsize-received, timeout.tv_sec, timeout.tv_usec );
        if ( res == -1 )
            return -1;
        received += res;
    } return 0;
}

int Socket::SendTo ( const std::string& message, sockaddr_in* end_addr ) {
    if ( socktp != UDP )
        throw std::runtime_error("This socket doesn't support 'SendTo' method");
    return sendto(sockfd, message.c_str(), message.size(), 0, (struct sockaddr*)end_addr, sizeof(*end_addr));
}

int Socket::SendTo ( const std::string& message, std::string ip, unsigned short port ) {
    sockaddr_in end_addr;
    end_addr.sin_family      = AF_INET;
    end_addr.sin_addr.s_addr = inet_addr(ip.c_str());
    end_addr.sin_port        = htons(port);
    return SendTo(message, &end_addr); 
}

int Socket::ReceiveFrom( std::string& buffer, size_t bufsize, sockaddr_in* end_addr, int t_sec, int t_usec ) {
    char* buf = new char[bufsize];
    int len = ReceiveFrom( buf, bufsize, end_addr, t_sec, t_usec );
    if ( len > 0 )
        buffer.assign(buf, len);
    delete[] buf;
    return len; 
}

int Socket::ReceiveFrom ( std::string& buffer, size_t bufsize, std::string& ip, unsigned short& port, int t_sec, int t_usec ) {
    sockaddr_in end_addr;
    int len = ReceiveFrom(buffer, bufsize, &end_addr, t_sec, t_usec);
    char ip_s[INET_ADDRSTRLEN];
    inet_ntop(AF_INET, &end_addr.sin_addr, ip_s, INET_ADDRSTRLEN);
    ip = std::string(ip_s);
    port = ntohs(end_addr.sin_port);
    return len;
}

int Socket::ReceiveFrom( char* buffer, size_t bufsize, sockaddr_in* end_addr, int t_sec, int t_usec ) {
    if ( socktp != UDP )
        throw std::runtime_error("This socket doesn't support 'Receive' method");
    if ( t_sec >= 0 ) {
      timeout.tv_sec = t_sec;
      timeout.tv_usec = (t_usec >= 0) ? t_usec : 0;
      if      ( select(sockfd+1, &readfd, NULL, NULL, &timeout) <= 0 ) return -1;
    } else if ( select(sockfd+1, &readfd, NULL, NULL, NULL) <= 0 ) return -1;
    socklen_t addrlen = sizeof(*end_addr);
    int len = recvfrom(sockfd, buffer, bufsize, 0, (struct sockaddr*)end_addr, &addrlen);
    return len; 
}

int Socket::ReceiveFrom ( char* buffer, size_t bufsize, std::string& ip, unsigned short& port, int t_sec, int t_usec ) {
    sockaddr_in end_addr;
    int len = ReceiveFrom(buffer, bufsize, &end_addr, t_sec, t_usec);
    char ip_s[INET_ADDRSTRLEN];
    inet_ntop(AF_INET, &end_addr.sin_addr, ip_s, INET_ADDRSTRLEN);
    ip = std::string(ip_s);
    port = ntohs(end_addr.sin_port);
    return len;
}

sockaddr_in Socket::Address () const {
    return addr;
}

std::string Socket::StrAddress( const char* format ) const { 
    char ip[INET_ADDRSTRLEN];
    inet_ntop(AF_INET, &addr.sin_addr, ip, INET_ADDRSTRLEN);
    unsigned short port = ntohs(addr.sin_port);

    std::ostringstream result;
    size_t len = strlen(format);
    for ( size_t i = 0 ; i < len ; i++ ) {
        if ( format[i] == '%' && i+1 < len ) {
            switch ( format[i+1] ) {
                case 'I':
                    result << ip;++i;
                    break;
                case 'P':
                    result << port;++i;
                    break;
                default:
                    result << '%';
            }
        } else result << format[i];
    } return result.str();
}

void Socket::Close () {
    try {
#ifdef _WIN32
      shutdown(sockfd, SD_BOTH);
#else
      shutdown(sockfd, SHUT_RDWR);
#endif
      closesocket(sockfd);
    } catch ( ... ) {}
}
