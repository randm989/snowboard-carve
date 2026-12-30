// margins in the chute: hands off and pilots, with a forced fall at x if asked
#include "../core/Blasts.h"
#include "../core/GameUi.h"
#include "../core/Missions.h"
#include "../core/Pilot.h"
#include <cstdio>
using namespace board;
int main(){int at=0;for(int i=0;i<Missions::count();++i)if(!strcmp(missions()[size_t(i)].key,"put-it-back"))at=i;
 for(int who=0;who<3;++who)for(double fallAt:{0.,1880.,1960.,2040.}){int out=0,caught=0,other=0;double least=0,exitV=0;const int N=12;for(unsigned seed=1;seed<=N;++seed){
  Missions m;m.choose(at);m.stand(Scene::Before);m.school.level=who==1?int(Helper::Medium):int(Helper::Expert);for(bool&b:m.taught)b=true;Course c(m.mission().course);Riders riders(c);BoardSim me;Snow snow;Blasts bl;bl.reset(c,false);
  const double x0=1800;const Ground g0=c.sample(x0,c.trackCentre(x0));me.reset(g0.point,onPlane({1,c.trackCentre(x0+1)-c.trackCentre(x0),0},g0.normal),16+seed*.4);riders.reset(me.s,true);snow.reset(me.s.pos);m.begin(riders,c,me.s);
  PilotOptions o;o.lane=[&](double x){return c.trackCentre(x)+c.traces()[0].off(x);};Pilot p(c,who==1?skills::intermediate:skills::expert,seed,o);double low=1e9,lying=0;bool fell=false;int r=0;
  for(double t=0;t<60&&!r;t+=1/120.){Input in=who?p(me.s,1/120.):Input{};m.prepare(me.tune,me.s);bl.step(c,me.s,snow,1/120.);me.step(in,c.beneath(me.s.pos),c,1/120.);m.update(me.s,riders,c,1/120.);
   if(fallAt&&!fell&&me.s.pos.x>fallAt){fell=true;me.s.fall=Fall::Crumpled;}
   if(me.s.fall!=Fall::None&&length(me.s.vel)<.5&&(lying+=1/120.)>1.2){lying=0;const Ground g=c.beneath(me.s.pos);me.reset(g.point,onPlane({1,0,0},g.normal),2);}
   if(me.s.pos.x>1830)low=std::min(low,me.s.pos.x-c.fold.shut);
   if(m.view().failed)r=m.view().result=="It closed on you."?2:3;else if(me.s.pos.x>2134)r=1,exitV+=length(me.s.vel),least+=low;}
  out+=r==1;caught+=r==2;other+=r!=1&&r!=2;}
 printf("%s fall at %4.0f: out %2d caught %2d other %2d, closest %.0f m, leaves at %.0f m/s\n",who==0?"hands off":who==1?"medium   ":"expert   ",fallAt,out,caught,other,out?least/out:0,out?exitV/out:0);}}
