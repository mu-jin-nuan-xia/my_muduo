#pragma once
#include "noncopyable.h"
//封装了对连接的各种操作
class InetAddress;

//封装socket  fd
/*
将fd与地址打包，然后accept()将打包好的连接给主Reactor，开始监听
*/
class Socket:noncopyable
{
    public:
    explicit Socket(int sockfd)
    :sockfd_(sockfd)
    {}

    ~Socket();
    int fd() const {return sockfd_;}
    void bindAddress(const InetAddress &Localaddr);
    void listen();
    int accept(InetAddress *peeraddr);

    void shutdownWrite();

    void setTcpNoDelay(bool on);
    void setReuseAddr(bool on);
    void setReusePort(bool on);
    void setKeepAlive(bool on);
    private:
    const int sockfd_;

};