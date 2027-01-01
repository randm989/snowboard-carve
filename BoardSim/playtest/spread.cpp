// How far apart the three rivals are, m, every 10 s, and their times: middling/expert then beginner/middling. From the root:
// g++ -std=c++20 -O2 -pthread -IBoardSim/core BoardSim/playtest/spread.cpp -o spread && ./spread 24
#include "LevelFile.h"
#include "Riders.h"
#include <cstdio>
#include <fstream>
#include <sstream>
#include <thread>
#include <atomic>
using namespace board;
// Spread of the rivals: m between them at set times, and finishing times. A fast player rides along.
int main(int ac,char**av){ const int N=ac>1?atoi(av[1]):12; for(auto f:{"","Levels/cross-elbow-room.json","Levels/cross-double-or-nothing.json","Levels/cross-mind-the-gap.json"}){ CourseId id=CourseId::BoarderCross; if(*f){std::ifstream in(f);std::stringstream t;t<<in.rdbuf();id=LevelFile::give(f,t.str());} const Course c(id);
 struct R{double d[6][2]={};double t[3]={};int out=0;}; std::vector<R> all(N); std::atomic<int> nx{0}; std::vector<std::thread> T;
 for(int w=0;w<4;++w)T.emplace_back([&]{for(int n;(n=nx++)<N;){R&r=all[n]; Riders q(c); BoardSim b; Snow sn; auto g=c.sample(0,c.trackCentre(0)); b.reset(g.point,onPlane({1,0,0},g.normal),2.5); sn.reset(g.point); for(int j=0;j<=n;++j)q.reset(b.s); Pilot p(c,racers::expert,n+1); for(int i=0;i<120*190;++i){auto G=c.beneath(b.s.pos); if(b.s.fall==Fall::None&&b.s.pos.x<c.length)b.step(p(b.s,1/120.),G,c,1/120.); q.step(b.s,b.tune,G,sn,1/120.); b.s.leanRate+=q.nudge;q.nudge=0;q.struck=false;q.events.clear(); const auto&z=q.race(); if(i%1200==1199&&i/1200<6){r.d[i/1200][0]=z[2].x-z[1].x;r.d[i/1200][1]=z[1].x-z[0].x;} bool done=true;for(auto&v:z)done&=v.out||v.time>0; if(done)break;} for(int k=0;k<3;++k){r.t[k]=q.race()[k].time;r.out+=q.race()[k].out;} }});
 for(auto&t:T)t.join(); auto med=[&](auto get){std::vector<double>v;for(auto&r:all)v.push_back(get(r));std::sort(v.begin(),v.end());return v[v.size()/2];};
 printf("%-18s",levelOf(id).name); for(int k=0;k<6;++k)printf(" %ds:%.0f/%.0f",10*k+10,med([&](R&r){return r.d[k][0];}),med([&](R&r){return r.d[k][1];})); int ahead=0,out=0;for(auto&r:all)ahead+=r.t[0]>0&&(r.t[1]<=0||r.t[0]<r.t[1]),out+=r.out; printf("  times %.0f %.0f %.0f, Dot before Cal %d, out %d\n",med([](R&r){return r.t[0];}),med([](R&r){return r.t[1];}),med([](R&r){return r.t[2];}),ahead,out);} }
