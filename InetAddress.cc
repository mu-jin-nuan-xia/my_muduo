#include <strings.h>
#include <string.h>
#include "InetAddress.h"
#include <strings.h>    // for bzero

//初始化IPv4网络套接字的地址结构体（ sockaddr_in ），为套接字 bind/connect 操作配置协议族、端口、IP地址，是TCP/UDP网络编程中配置服务端/客户端地址的标准代码。
InetAddress:: InetAddress (uint16_t port,std::string ip){
// 1. 清空地址结构体的所有字节，避免内存脏数据导致的通信异常
bzero(&addr_,sizeof addr_);
// 2. 设置地址协议族为IPv4（固定值AF_INET，IPv6为AF_INET6）
addr_.sin_family=AF_INET;
// 3. 设置端口号：将主机字节序的port转为网络字节序，赋值给sin_port
addr_.sin_port=htons(port);
// 4. 设置IP地址：将字符串格式IP（如"192.168.1.1"）转为网络字节序的32位整数，赋值给sin_addr.s_addr
addr_.sin_addr.s_addr=inet_addr(ip.c_str());
}

//这是C++中将IPv4网络地址结构体的二进制IP，转换为字符串格式（点分十进制）的成员函数，是网络编程中
//IP地址二进制→字符串的标准转换，与 inet_addr/inet_pton （字符串→二进制）互为逆操作，方便IP地址的打印、展示和日志输出。
std::string InetAddress::toIp() const{
// 1. 定义并初始化64字节字符数组，存储转换后的字符串IP
//初始化为0是为了避免乱码和内存越界。
char buf[64]={0};
//核心转换函数
::inet_ntop(AF_INET,&addr_.sin_addr,buf,sizeof buf);
return buf;
}

//这个函数的作用是把InetAddress类里存储的二进制IP和端口，格式化为ip:port形式的字符串（例如 127.0.0.1:8080 ），方便日志打印或调试。
std::string InetAddress::toIpPort() const{
// ip:port
    char buf[64] = {0};
//调用全局命名空间的inet_ntop，将addr_.sin_addr中的二进制IP转换为点分十进制字符串并存入buf 。
    ::inet_ntop(AF_INET, &addr_.sin_addr, buf, sizeof buf);
//获取转换后IP字符串的长度，为后续拼接端口做准备。
    size_t end = strlen(buf);
//把网络字节序的端口号转换为主机字节序
    uint16_t port = ntohs(addr_.sin_port);
//在IP字符串的末尾拼接端口，格式为  :端口号 ，形成完整的  ip:port 。
    sprintf(buf+end, ":%u", port);
    return buf;
}
uint16_t InetAddress::toPort() const{
return ntohs(addr_.sin_port);
}
/*#include <iostream>
int main(){
    InetAddress addr(8080);
    std::cout<<addr.toIpPort()<<std::endl;
    return 0;
}
    */