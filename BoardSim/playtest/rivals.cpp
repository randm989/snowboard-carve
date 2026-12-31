// Races against the three rivals: how often the player gets down, is run into, and in which place; the rivals' times. From the repository's root:
// g++ -std=c++20 -O2 -pthread -IBoardSim/core BoardSim/playtest/rivals.cpp -o rivals && ./rivals 24
#include "LevelFile.h"
#include "Riders.h"
#include <cstdio>
#include <fstream>
#include <sstream>
#include <thread>
using namespace board;
int main(int ac,char**av){ const int N=ac>1?atoi(av[1]):24; const char*L[]={"boarder-cross","Levels/cross-elbow-room.json","Levels/cross-double-or-nothing.json","Levels/cross-mind-the-gap.json"};
 const Skill me[]={racers::medium,skills::expert,racers::expert};
 for(auto f:L){ CourseId id=CourseId::BoarderCross; std::string s=f; if(s.find(".json")!=std::string::npos){std::ifstream in(s);std::stringstream t;t<<in.rdbuf();id=LevelFile::give(s,t.str());} const Course c(id); printf("== %s\n",levelOf(id).name);
  for(int k=0;k<3;++k){ struct R{bool alone=false,down=false,struck=false;double t=0,rt[3]={};bool out[3]={};int falls[3]={};int place=0;double at=0;int brush=0,first=0;}; std::vector<R> all(N); std::vector<std::thread> T; std::atomic<int> nx{0};
   for(int w=0;w<4;++w)T.emplace_back([&]{ for(int n;(n=nx++)<N;){ R&r=all[n]; for(int with=0;with<2;++with){ Pilot p(c,me[k],n+1); BoardSim b; auto g=c.sample(0,c.trackCentre(0)); b.reset(g.point,onPlane({1,0,0},g.normal),2.5); Snow sn; sn.reset(g.point); Riders q(c); if(with)for(int j=0;j<=n%3;++j)q.reset(b.s); double t=0,fin=0,extra=0; for(int i=0;t<200;++i,t+=1/120.){ if(!fin&&b.s.pos.x>=c.length){fin=t; if(!with)break;} if(with){ p.others.clear(); for(auto&o:q.people()){const auto&O=o->sim.s; double d=length(O.pos-b.s.pos); if(d<25&&O.pos.x>b.s.pos.x-1)p.others.push_back({O.pos.x,O.pos.y,O.fall==Fall::None?O.vel.x:0,O.fall==Fall::None?O.vel.y:0,1.3});} }
      Ground gr=c.beneath(b.s.pos); if(!fin&&b.s.fall==Fall::None)b.step(p(b.s,1/120.),gr,c,1/120.); if(!fin&&b.s.fall!=Fall::None&&(!with||r.struck||(extra+=1/120.)>60))break; if(!with)continue;
      q.step(b.s,b.tune,gr,sn,1/120.); if(q.nudge)++r.brush; b.s.leanRate+=q.nudge; q.nudge=0; if(q.struck&&!fin&&b.s.fall==Fall::None){r.struck=true;r.at=b.s.pos.x;b.s.fall=Fall::Collided;} q.struck=false; if(!(i%2))q.draw(sn,b.s.pos,{1,0,0},1/60.); for(auto&e:q.events)if(e.what==Riders::Event::Fell)for(int j=0;j<3;++j)if(q.race()[j].id==e.who)++r.falls[j]; q.events.clear(); bool done=fin>0; for(auto&v:q.race())done=done&&(v.out||v.time>0); if(done)break; }
      if(!with)r.alone=fin>0; else {r.down=fin>0;r.t=fin;for(int j=0;j<3;++j){r.rt[j]=q.race()[j].time;r.out[j]=q.race()[j].out;} r.place=fin>0?q.place(fin):0;} } } });
   for(auto&t:T)t.join(); int al=0,dn=0,st=0,br=0,pl[5]={}; double t=0; for(auto&r:all){al+=r.alone;dn+=r.down;st+=r.struck;br+=r.brush;pl[r.place]++;t+=r.t;} printf(" player %-9s alone %d, with rivals %d of %d, struck %d, brushes %d, mean %.1f, places 1:%d 2:%d 3:%d 4:%d",me[k].name,al,dn,N,st,br,dn?t/dn:0,pl[1],pl[2],pl[3],pl[4]); for(auto&r:all)if(r.struck)printf(" @%.0f",r.at); puts("");
   const char*nm[]={"Dot","Cal","Vee"}; for(int j=0;j<3;++j){ std::vector<double> v;int out=0,fa=0; for(auto&r:all){ if(r.rt[j]>0)v.push_back(r.rt[j]); out+=r.out[j];fa+=r.falls[j];} std::sort(v.begin(),v.end()); if(k==1)printf("    %s finished %zu, out %d, falls %.1f a race, median %.1f (%.1f to %.1f)\n",nm[j],v.size(),out,double(fa)/N,v.empty()?0:v[v.size()/2],v.empty()?0:v[0],v.empty()?0:v.back()); } } } }
