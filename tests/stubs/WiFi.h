// Minimal host stand-in for the Arduino-ESP32 APIs the sketch uses.
#pragma once
#include <arpa/inet.h>
#include <fcntl.h>
#include <poll.h>
#include <netinet/tcp.h>
#include <sys/socket.h>
#include <sys/ioctl.h>
#include <unistd.h>
#include <atomic>
#include <chrono>
#include <cstdarg>
#include <cstdio>
#include <mutex>
#include <string>
#include <thread>
inline uint32_t millis(){using namespace std::chrono;static auto t=steady_clock::now();return duration_cast<milliseconds>(steady_clock::now()-t).count();}
inline void delay(int ms){std::this_thread::sleep_for(std::chrono::milliseconds(ms));}
extern std::atomic<int> pins[32];
inline int digitalRead(int p){return pins[p];}
#define INPUT_PULLUP 0
inline void pinMode(int,int){}
typedef std::mutex portMUX_TYPE;
#define portMUX_INITIALIZER_UNLOCKED {}
#define portENTER_CRITICAL(m) (m)->lock()
#define portEXIT_CRITICAL(m) (m)->unlock()
struct S{void begin(int){} void println(const char*s){puts(s);fflush(stdout);} void printf(const char*f,...){va_list a;va_start(a,f);vprintf(f,a);va_end(a);fflush(stdout);}};
static S Serial;
struct IPAddress{uint8_t b[4];IPAddress(int a=0,int c=0,int d=0,int e=0):b{(uint8_t)a,(uint8_t)c,(uint8_t)d,(uint8_t)e}{}
 in_addr_t raw()const{in_addr_t r;memcpy(&r,b,4);return r;}
 std::string toString()const{char s[20];snprintf(s,20,"%d.%d.%d.%d",b[0],b[1],b[2],b[3]);return s;}};
extern std::atomic<bool> wifiUp;
#define WL_CONNECTED 3
#define WIFI_STA 1
struct W{void mode(int){}void setAutoReconnect(bool){}void begin(const char*,const char*){}void setSleep(bool){}int status(){return wifiUp?3:0;}IPAddress localIP(){return{127,0,0,1};}IPAddress broadcastIP(){return{127,0,0,1};}};
static W WiFi;
struct WiFiClient{int fd=-1;
 bool connect(IPAddress ip,uint16_t port,int to){fd=socket(AF_INET,SOCK_STREAM,0);fcntl(fd,F_SETFL,O_NONBLOCK);sockaddr_in a{};a.sin_family=AF_INET;a.sin_port=htons(port);a.sin_addr.s_addr=ip.raw();::connect(fd,(sockaddr*)&a,sizeof a);pollfd p{fd,POLLOUT,0};int e=1;socklen_t l=4;if(poll(&p,1,to)>0)getsockopt(fd,SOL_SOCKET,SO_ERROR,&e,&l);if(e){stop();return false;}return true;}
 void setNoDelay(bool){} size_t write(const uint8_t*d,size_t n){return send(fd,d,n,MSG_NOSIGNAL);}
 int available(){int n=0;ioctl(fd,FIONREAD,&n);return n;} int read(uint8_t*d,size_t n){return recv(fd,d,n,0);}
 bool connected(){char c;int r=recv(fd,&c,1,MSG_PEEK);return r>0||(r<0&&errno==EAGAIN);}
 void stop(){if(fd>=0)close(fd);fd=-1;}};
