// The pocket in his peel, drawn by Codex. A ghost lives in it.
#include "secret_scenes.h"

namespace secrets {
namespace {
constexpr uint16_t dark=hex(0x301830), milk=hex(0xFFF4D8), gold=hex(0xFFCE55), lime=hex(0x89C951);
float pulse(float t,float a,float b,float c) {return beat(t,a,b,b,c);}

void pip(float x,float y,float r,float hop,bool smile) {
  ellipse(x,y,r,r*(1-hop),dark);
  ellipse(x,y-1,r-1.6f,(r-1.6f)*(1-hop),hex(0xF57C25));
  ellipse(x,y-r*.21f,r*.82f,r*.66f*(1-hop),hex(0xFFAF4B));
  ellipse(x-r*.16f,y-r*.93f,r*.33f,r*.14f,lime,.55f+hop);
  ellipse(x+r*.19f,y-r*.98f,r*.38f,r*.17f,hex(0x499549),-.45f-hop);
  for(int i=-1;i<=1;i+=2) {
    float xx=x+i*r*.38f;
    if(smile) curve(xx,y-1,r*.48f,-r*.2f,2.4f,dark);
    else {
      ellipse(xx,y-1,.116f*r,.21f*r,dark);
      circle(xx+.5f,y-2.5f,r*.06f,milk);
    }
    ellipse(x+i*r*.6f,y+r*.19f,r*.16f,r*.09f,hex(0xF26958));
  }
  curve(x,y+r*.17f,r*.36f,r*.13f,2,dark);
}
void sheet(float x,float y,float r,float t,bool happy) {
  if(r<1)return;
  for(int i=-1;i<=1;i+=2)ellipse(x+r*i,y,.38f*r,.18f*r,milk,i*.62f*sinf(t*6));
  roundRect(x,y,r*2,r*2,r*.88f,hex(0xB9B0E8));
  roundRect(x,y-.07f*r,r*1.93f,r*1.86f,.86f*r,milk);
  for(int j=-2;j<=2;j++) {
    float b=y+r*(.66f+.09f*sinf(t*6+j));
    circle(x+j*.39f*r,b,r*.26f,hex(0xB9B0E8));
    circle(x+j*.39f*r,b-2,r*.25f,milk);
  }
  for(int i=-1;i<=1;i+=2) {
    if(happy)curve(x+i*.38f*r,y,.42f*r,-.16f*r,2.5f,dark);
    else ellipse(x+i*.38f*r,y-.09f*r,.12f*r,.21f*r,dark);
    ellipse(x+i*.59f*r,y+.21f*r,.15f*r,.08f*r,hex(0xFF998B));
  }
  if(happy)curve(x,y+.2f*r,.34f*r,.13f*r,2,dark);
  else ellipse(x,y+.23f*r,.095f*r,.125f*r,dark);
}
}  // namespace

// Work cuts in: the ghost shrinks, and the pocket closes.
void drawPocket(float t,float env) {
  env=clampf(2*env-1,0,1);  // before the words fade in
  float open=ramp(t,.8f,2.4f)*(1-ramp(t,11.7f,13.2f))*env;
  if(open<.01f)return;
  float h=19*open,w=66*open;
  ellipse(120,200,w+2,h+4,hex(0xF89550));
  ellipse(120,198,w,h,dark);
  float blink=1-pulse(t,2.92f,3.04f,3.21f);
  float boo=ramp(t,3.68f,4.4f)*env;
  if(t<4.4f)for(int j=-1;j<=1;j+=2){
    float v=beat(t,1.92f,2.3f,3.54f,3.83f)*env;
    if(v>.01f)ellipse(120+j*16,198,6*v,.8f+10*blink*v,gold);
  }
  if(t<3.68f)return;
  float sneeze=pulse(t,6.1f,6.65f,6.92f), p=ramp(t,6.72f,7.81f);
  float end=ramp(t,10.6f,11.95f),wave=4*p*(1-p);
  float y=199-16*boo-6*pulse(t,4.04f,4.41f,4.98f)+3*sinf(t*5)+7*sneeze+24*end;
  float x=120+4*sinf(4*t)-31*p*env;
  float size=boo*(1-end);
  if(size>.1f) {
    if(p>.01f)pip(x,y+3,20*size,.19f*sneeze,t>8.5f);
    sheet(x+62*p*env,y-11*wave+4*sinf(5*t)*p,26*size*(1-.26f*p-.12f*sneeze),t,t>8.85f);
  }
  if(p>0 && p<1)for(int i=-2;i<=2;i++)
    sparkle(x+32+17*i,180-16*wave+5*i*i,6*wave*env,gold,t+i);
}

ScenePose posePocket(float t,float env) {
  float e=ramp(t,0,.85f)*(1-ramp(t,13.05f,13.9f));
  float jolt=pulse(t,3.68f,4.16f,4.91f), h=pulse(t,6.48f,6.93f,7.51f);
  float laugh=beat(t,8,8.62f,10.4f,11.3f);
  face::Act a;
  a.amount=e*env; a.gy=12; a.blush=.75f; a.glintBoost=1.3f;
  a.leafWag=.12f*sinf(4*t);
  a.gx=12*sinf(6*t)*pulse(t,6.83f,7.7f,9);
  a.crossEye=6; a.roll=.18f*sinf(t*2)*pulse(t,1,2.8f,4);
  a.bounceY=-15*jolt+6*h-9*laugh*fabsf(sinf(t*7));
  a.stretch=1+.22f*jolt-.15f*h; a.shiver=.42f*pulse(t,2,3,3.9f);
  a.mouthO=8*beat(t,1.6f,2.4f,7,8);
  a.leafExtra=jolt; a.jaw=13*laugh;
  if(laugh>.48f)a.shape=1;
  face::night(.91f*e*env*beat(t,.3f,2,7.2f,9.2f));
  face::act(a);
  return {108-26*e,1-.17f*e,M_NEUTRAL};
}
}  // namespace secrets
