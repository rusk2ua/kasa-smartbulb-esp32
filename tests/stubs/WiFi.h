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
#include <cstring>
#include <ctime>
// Shared between the supervisor (the "hardware") and the running sketch.
struct Hw{std::atomic<int> pins[32];std::atomic<bool> wifi,usb,asleep;std::atomic<uint64_t> armed;std::atomic<int> boots,rearm;uint64_t wokeBy;bool fromSleep;unsigned char rtc[256];};
extern Hw*hw;
inline int digitalRead(int p){return hw->pins[p];}
#define RTC_DATA_ATTR
#define ARDUINO_USB_MODE 1
#define ARDUINO_USB_CDC_ON_BOOT 1
#define INPUT_PULLUP 0
inline void pinMode(int,int){}
typedef std::mutex portMUX_TYPE;
#define portMUX_INITIALIZER_UNLOCKED {}
#define portENTER_CRITICAL(m) (m)->lock()
#define portEXIT_CRITICAL(m) (m)->unlock()
struct S{void begin(int){} void setTxTimeoutMs(int){} bool isPlugged(){return hw->usb;} void println(const char*s){puts(s);fflush(stdout);} void printf(const char*f,...){va_list a;va_start(a,f);vprintf(f,a);va_end(a);fflush(stdout);}};
static S Serial;
struct IPAddress{uint8_t b[4];IPAddress(int a=0,int c=0,int d=0,int e=0):b{(uint8_t)a,(uint8_t)c,(uint8_t)d,(uint8_t)e}{}
 explicit IPAddress(uint32_t v){memcpy(b,&v,4);} explicit operator uint32_t()const{return raw();}
 in_addr_t raw()const{in_addr_t r;memcpy(&r,b,4);return r;}
 std::string toString()const{char s[20];snprintf(s,20,"%d.%d.%d.%d",b[0],b[1],b[2],b[3]);return s;}};
#define WL_CONNECTED 3
#define WIFI_STA 1
#define WIFI_OFF 0
// A full join takes 1500 ms and a quick join on the right access point 150 ms.
struct W{uint32_t t=0,need=0;uint8_t ap[6]={2,0,0,0,0,9};
 void persistent(bool){}void mode(int){}void setAutoReconnect(bool){}void setSleep(bool){}void disconnect(){need=1u<<30;}
 void config(IPAddress,IPAddress,IPAddress){}
 void begin(const char*,const char*,int=0,const uint8_t*b=nullptr){t=millis();need=!b?1500:memcmp(b,ap,6)?1u<<30:150;}
 int status(){return hw->wifi&&millis()-t>=need?3:0;}uint8_t*BSSID(){return ap;}int channel(){return 11;}
 IPAddress localIP(){return{127,0,0,1};}IPAddress gatewayIP(){return{127,0,0,1};}IPAddress subnetMask(){return{255,0,0,0};}IPAddress broadcastIP(){return{127,0,0,1};}};
static W WiFi;
struct WiFiClient{int fd=-1;
 bool connect(IPAddress ip,uint16_t port,int to){fd=socket(AF_INET,SOCK_STREAM,0);fcntl(fd,F_SETFL,O_NONBLOCK);sockaddr_in a{};a.sin_family=AF_INET;a.sin_port=htons(port);a.sin_addr.s_addr=ip.raw();::connect(fd,(sockaddr*)&a,sizeof a);pollfd p{fd,POLLOUT,0};int e=1;socklen_t l=4;if(poll(&p,1,to)>0)getsockopt(fd,SOL_SOCKET,SO_ERROR,&e,&l);if(e){stop();return false;}return true;}
 void setNoDelay(bool){} size_t write(const uint8_t*d,size_t n){return send(fd,d,n,MSG_NOSIGNAL);}
 int available(){int n=0;ioctl(fd,FIONREAD,&n);return n;} int read(uint8_t*d,size_t n){return recv(fd,d,n,0);}
 bool connected(){char c;int r=recv(fd,&c,1,MSG_PEEK);return r>0||(r<0&&errno==EAGAIN);}
 void stop(){if(fd>=0)close(fd);fd=-1;}};
