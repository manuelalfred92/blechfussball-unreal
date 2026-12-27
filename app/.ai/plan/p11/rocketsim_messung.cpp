#include "RocketSim.h"
#include <cstdio>
#include <cmath>
#include <vector>
using namespace RocketSim;
static CarConfig Big(){CarConfig c=CAR_CONFIG_OCTANE;c.hitboxSize=Vec(190,106,81.4f-18.4f);c.hitboxPosOffset=Vec(13.8757f,0,1.425f+(81.4f-18.4f)/2);return c;}
static Arena* Mk(float mass=30,float ex=1){Arena*a=Arena::Create(GameMode::SOCCAR,ArenaConfig(),120);MutatorConfig m=a->GetMutatorConfig();m.ballMass=mass;m.ballHitExtraForceScale=ex;a->SetMutatorConfig(m);return a;}
static void Put(Car*c,Vec p,float vx=0){CarState s;s.pos=p;s.rotMat=RotMat::GetIdentity();s.vel=Vec(vx,0,0);s.boost=100;c->SetState(s);}
int main(){Init("meshes",true);
 const char*n[2]={"Octane","Gross"};
 for(int k=0;k<2;k++){CarConfig cc=k?Big():CAR_CONFIG_OCTANE;
  {Arena*a=Mk();BallState b;b.pos=Vec(0,-4000,93);a->ball->SetState(b);Car*c=a->AddCar(Team::BLUE,cc);Put(c,Vec(0,2000,17));a->Step(120);auto s=c->GetState();printf("%s Ruhe z=%.2f onGround=%d\n",n[k],s.pos.z,(int)s.isOnGround);delete a;}
  for(float st:{0.3f,0.6f,1.0f})for(float thr:{0.3f,1.0f}){Arena*a=Mk();BallState b;b.pos=Vec(3500,-4500,93);a->ball->SetState(b);Car*c=a->AddCar(Team::BLUE,cc);Put(c,Vec(0,0,17));c->controls.throttle=thr;a->Step(thr<1?60:150);c->controls.steer=st;a->Step(120);double sx=0,w=0,v=0;int N=60;for(int i=0;i<N;i++){a->Step(1);auto s=c->GetState();float f=s.vel.Dot(s.rotMat.forward),r=s.vel.Dot(s.rotMat.right);sx+=-r/s.angVel.z;w+=s.angVel.z;v+=f;}printf("%s Lenk %.1f Gas %.1f: v=%.0f w=%.2f rad/s Radius=%.0f  Punkt ohne Querbewegung X=%.1f\n",n[k],st,thr,v/N,w/N,fabs(v/w),sx/N);delete a;}
  {Arena*a=Mk();BallState b;b.pos=Vec(3500,-4500,93);a->ball->SetState(b);Car*c=a->AddCar(Team::BLUE,cc);Put(c,Vec(0,0,17));a->Step(30);c->controls.jump=true;a->Step(6);c->controls.jump=false;a->Step(6);c->controls.jump=true;c->controls.pitch=-1;float mz=0,mw=0;int land=0;for(int i=0;i<240;i++){a->Step(1);if(i==2)c->controls.jump=false;auto s=c->GetState();mz=fmax(mz,s.pos.z);mw=fmax(mw,s.angVel.Length());if(!land&&i>30&&s.isOnGround)land=i;}printf("%s Vorwaertsflip: max z=%.1f max w=%.2f, Raeder am Boden nach %.2f s\n",n[k],mz,mw,land/120.f);delete a;}
 }
 printf("Ballkontakt: Auto rollt mit v auf ruhenden Ball\n");
 struct V{const char*n;float m,e;};V vs[]={{"Masse30 Extra1.0",30,1},{"Masse45 Extra1.0",45,1},{"Masse60 Extra1.0",60,1},{"Masse30 Extra0.8",30,.8f},{"Masse30 Extra0.6",30,.6f}};
 for(int k=0;k<2;k++)for(float v:{500.f,1400.f,2200.f})for(auto&x:vs){if(k&&x.m!=30||k&&x.e!=1)continue;Arena*a=Mk(x.m,x.e);BallState b;b.pos=Vec(0,0,93.15f);a->ball->SetState(b);Car*c=a->AddCar(Team::BLUE,k?Big():CAR_CONFIG_OCTANE);Put(c,Vec(-400,0,17),v);float dmin=0;bool hit=false;for(int i=0;i<200;i++){a->Step(1);auto bs=a->ball->GetState();if(bs.vel.Length()>50){a->Step(6);hit=true;break;}}auto bs=a->ball->GetState();auto cs=c->GetState();float h=sqrtf(bs.vel.x*bs.vel.x+bs.vel.y*bs.vel.y);float mz=0,d3=0;for(int i=0;i<360;i++){a->Step(1);mz=fmax(mz,a->ball->GetState().pos.z);if(i==119)d3=a->ball->GetState().pos.x;}printf("%s v=%4.0f %s: Ball %.0f uu/s Winkel %.1f Grad, Hoehe max %.0f, X nach 1s %.0f, Auto danach %.0f\n",n[k],v,x.n,bs.vel.Length(),atan2f(bs.vel.z,h)*57.2958f,mz,d3,cs.vel.x);delete a;}
}