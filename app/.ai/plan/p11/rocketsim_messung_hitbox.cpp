#include "RocketSim.h"
#include <cstdio>
#include <cmath>
using namespace RocketSim;
struct H{const char*n;float l,w,zlo,zhi,ox;};
static CarConfig Cf(H h){CarConfig c=CAR_CONFIG_OCTANE;c.hitboxSize=Vec(h.l,h.w,h.zhi-h.zlo);c.hitboxPosOffset=Vec(h.ox,0,(h.zhi+h.zlo)/2);return c;}
static Arena* Mk(float g){Arena*a=Arena::Create(GameMode::SOCCAR,ArenaConfig(),120);MutatorConfig m=a->GetMutatorConfig();m.gravity=Vec(0,0,-650*g);a->SetMutatorConfig(m);BallState b;b.pos=Vec(-3500,-4500,93);a->ball->SetState(b);return a;}
static Car* Put(Arena*a,H h,Vec p,float vx){Car*c=a->AddCar(Team::BLUE,Cf(h));CarState s;s.pos=p;s.rotMat=RotMat::GetIdentity();s.vel=Vec(vx,0,0);s.boost=100;c->SetState(s);return c;}
int main(){Init("meshes",true);
 H hs[]={{"Octane",120.507f,86.699f,1.425f,40.085f,13.876f},{"Gross 190x106x63",190,106,1.425f,64.4f,13.876f},{"Gross, Unterkante +8",190,106,9.4f,64.4f,13.876f},{"Gross, Unterkante +14",190,106,15.4f,64.4f,13.876f},{"Laenge 160",160,106,1.425f,64.4f,13.876f}};
 for(auto&h:hs)for(float g:{1.f,1.15f}){printf("%-22s g%.2f\n",h.n,g);
  for(int dir=0;dir<3;dir++){printf("  Flip %s:",dir==0?"vor":dir==1?"zurueck":"seite");for(int hold:{4,12,24})for(int gap:{4,20}){Arena*a=Mk(g);Car*c=Put(a,h,Vec(-2500,0,17),800);a->Step(30);float v0=c->GetState().vel.x;c->controls.jump=true;a->Step(hold);c->controls.jump=false;a->Step(gap);c->controls.jump=true;if(dir==0)c->controls.pitch=-1;if(dir==1)c->controls.pitch=1;if(dir==2)c->controls.roll=1,c->controls.yaw=0;float mz=0,land=-1,bad=0;for(int i=0;i<360;i++){a->Step(1);if(i==3)c->controls.jump=false;if(i==40)c->controls.pitch=c->controls.roll=0;auto s=c->GetState();mz=fmax(mz,s.pos.z);if(s.worldContact.hasContact&&!s.isOnGround)bad++;if(i>20&&s.isOnGround){land=i/120.f;break;}}auto s=c->GetState();printf(" [%d/%d] %.2fs h%.0f schleift%.0f%s",hold,gap,land,mz-17,bad,s.rotMat.up.z<.5?" KOPF":"");delete a;}printf("\n");}
  printf("  Rampe:");for(float v:{500.f,1400.f,2300.f}){Arena*a=Mk(g);Car*c=Put(a,h,Vec(2600,0,17),v);c->controls.throttle=v<600?.35f:1;c->controls.boost=v>2000;float mz=0,sc=0,vm=1e9;for(int i=0;i<480;i++){a->Step(1);auto s=c->GetState();mz=fmax(mz,s.pos.z);if(s.worldContact.hasContact)sc++;if(s.pos.x>3700&&s.pos.z<400)vm=fmin(vm,s.vel.Length());}printf(" v%.0f: max Z %.0f, Minimaltempo in Rampe %.0f, Kontakt %.0f;",v,mz,vm,sc);delete a;}printf("\n");}
}