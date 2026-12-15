// Runs the real sketch on a PC. run_tests.py drives it over stdin.
#include <atomic>
#include <cstring>
#include <iostream>
#include <cassert>
std::atomic<int> pins[32]; std::atomic<bool> wifiUp{false};
#include "kasa_knob.ino"
void turn(int dir,int n,int us){int cw[4][2]={{1,0},{0,0},{0,1},{1,1}},cc[4][2]={{0,1},{0,0},{1,0},{1,1}};
 // which lead is "clockwise" is wiring dependent; + here means brighter
 while(n--)for(int i=0;i<4;i++){auto&s=dir>0?cc[i]:cw[i];
  int oa=pins[3],ob=pins[4];for(int k=0;k<2;k++){pins[3]=s[0];pins[4]=s[1];usleep(300);pins[3]=oa;pins[4]=ob;usleep(300);}
  pins[3]=s[0];pins[4]=s[1];usleep(us);}}
void press(){for(int k=0;k<4;k++){pins[5]=0;usleep(1500);pins[5]=1;usleep(1500);}pins[5]=0;usleep(80000);for(int k=0;k<4;k++){pins[5]=1;usleep(1500);pins[5]=0;usleep(1500);}pins[5]=1;usleep(40000);}
int main(){for(auto&p:pins)p=1;
 assert(stepBrightness(100,-1,5)==95);assert(stepBrightness(5,-1,5)==1);assert(stepBrightness(1,1,5)==5);assert(stepBrightness(73,1,5)==75);assert(stepBrightness(73,-1,5)==70);assert(stepBrightness(98,4,5)==100);
 assert(kasa::isBulb("{\"mic_mac\":\"0011AABBCCDD\"}","00:11:aa:bb:cc:dd"));
 assert(!kasa::isBulb("{\"mic_mac\":\"0011AABBCCDE\"}","00:11:aa:bb:cc:dd"));
 setup();std::thread([]{for(;;)loop();}).detach();
 std::string c;int n;while(std::cin>>c){if(c=="wifi"){std::cin>>n;wifiUp=n;}if(c=="turn"){std::cin>>n;turn(n>0?1:-1,abs(n),4000);}if(c=="press")press();if(c=="wait"){std::cin>>n;delay(n);}if(c=="quit")_exit(0);puts("ACK");fflush(stdout);}}
