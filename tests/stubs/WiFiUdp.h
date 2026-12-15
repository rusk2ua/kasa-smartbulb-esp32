#pragma once
#include "WiFi.h"
struct WiFiUDP{int fd=-1;sockaddr_in to{},from{};
 bool begin(int){fd=socket(AF_INET,SOCK_DGRAM,0);return true;}
 void beginPacket(IPAddress ip,int p){to.sin_family=AF_INET;to.sin_port=htons(p);to.sin_addr.s_addr=ip.raw();}
 void write(const uint8_t*d,size_t n){sendto(fd,d,n,0,(sockaddr*)&to,sizeof to);} void endPacket(){}
 int parsePacket(){int n=0;ioctl(fd,FIONREAD,&n);return n;}
 int read(uint8_t*d,size_t n){socklen_t l=sizeof from;return recvfrom(fd,d,n,0,(sockaddr*)&from,&l);}
 IPAddress remoteIP(){uint8_t*b=(uint8_t*)&from.sin_addr;return{b[0],b[1],b[2],b[3]};} void stop(){close(fd);}};
