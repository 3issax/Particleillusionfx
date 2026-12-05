// Particle Studio FX - experimental OpenFX particle overlay for legacy hosts.
// Copyright (c) 2026. Provided as source; build/test in the target host before use.
// OpenFX API headers are provided by AcademySoftwareFoundation/openfx (BSD-3-Clause).

#define NOMINMAX
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <new>
#include "ofxImageEffect.h"
#include "ofxParam.h"

#if defined(_WIN32)
# define OFX_EXPORT extern "C" __declspec(dllexport)
#else
# define OFX_EXPORT extern "C" __attribute__((visibility("default")))
#endif

namespace {
OfxHost* gHost = nullptr;
OfxPropertySuiteV1* gProp = nullptr;
OfxImageEffectSuiteV1* gEffect = nullptr;
OfxParameterSuiteV1* gParam = nullptr;

const char* kPluginId = "org.chatgpt.particles:ParticleStudioFX";
const char* P_STYLE="style", *P_SHAPE="shape", *P_COUNT="count", *P_SIZE="size";
const char* P_SPEED="speed", *P_GRAVITY="gravity", *P_SPREAD="spread", *P_LIFE="life";
const char* P_X="originX", *P_Y="originY", *P_OPACITY="opacity";

struct Instance {
  OfxImageClipHandle source=nullptr, output=nullptr;
  OfxParamHandle style=nullptr, shape=nullptr, count=nullptr, size=nullptr;
  OfxParamHandle speed=nullptr, gravity=nullptr, spread=nullptr, life=nullptr;
  OfxParamHandle ox=nullptr, oy=nullptr, opacity=nullptr;
};

static uint32_t hash32(uint32_t x) {
  x ^= x >> 16; x *= 0x7feb352dU; x ^= x >> 15; x *= 0x846ca68bU; x ^= x >> 16; return x;
}
static double rnd(uint32_t seed) { return (hash32(seed) & 0x00ffffffU) / 16777215.0; }
static double clampd(double v,double a,double b){return std::max(a,std::min(b,v));}

static OfxStatus setLabel(OfxPropertySetHandle p,const char* label) {
  return gProp->propSetString(p,kOfxPropLabel,0,label);
}
static OfxStatus defineInt(OfxParamSetHandle ps,const char* name,const char* label,int def,int lo,int hi) {
  OfxPropertySetHandle p=nullptr; OfxStatus s=gParam->paramDefine(ps,kOfxParamTypeInteger,name,&p); if(s!=kOfxStatOK)return s;
  setLabel(p,label); gProp->propSetInt(p,kOfxParamPropDefault,0,def); gProp->propSetInt(p,kOfxParamPropMin,0,lo); gProp->propSetInt(p,kOfxParamPropMax,0,hi); return kOfxStatOK;
}
static OfxStatus defineDouble(OfxParamSetHandle ps,const char* name,const char* label,double def,double lo,double hi,double displayHi) {
  OfxPropertySetHandle p=nullptr; OfxStatus s=gParam->paramDefine(ps,kOfxParamTypeDouble,name,&p); if(s!=kOfxStatOK)return s;
  setLabel(p,label); gProp->propSetDouble(p,kOfxParamPropDefault,0,def); gProp->propSetDouble(p,kOfxParamPropMin,0,lo); gProp->propSetDouble(p,kOfxParamPropMax,0,hi); gProp->propSetDouble(p,kOfxParamPropDisplayMin,0,lo); gProp->propSetDouble(p,kOfxParamPropDisplayMax,0,displayHi); return kOfxStatOK;
}
static OfxStatus defineChoice(OfxParamSetHandle ps,const char* name,const char* label,const char** options,int n,int def) {
  OfxPropertySetHandle p=nullptr; OfxStatus s=gParam->paramDefine(ps,kOfxParamTypeChoice,name,&p); if(s!=kOfxStatOK)return s;
  setLabel(p,label); gProp->propSetInt(p,kOfxParamPropDefault,0,def);
  for(int i=0;i<n;++i) gProp->propSetString(p,kOfxParamPropChoiceOption,i,options[i]);
  return kOfxStatOK;
}
static OfxStatus getParam(OfxParamSetHandle ps,const char* name,OfxParamHandle* h) { return gParam->paramGetHandle(ps,name,h,nullptr); }

static OfxStatus load() {
  if(!gHost) return kOfxStatErrMissingHostFeature;
  gProp=(OfxPropertySuiteV1*)gHost->fetchSuite(gHost->host,kOfxPropertySuite,1);
  gEffect=(OfxImageEffectSuiteV1*)gHost->fetchSuite(gHost->host,kOfxImageEffectSuite,1);
  gParam=(OfxParameterSuiteV1*)gHost->fetchSuite(gHost->host,kOfxParameterSuite,1);
  return (gProp&&gEffect&&gParam)?kOfxStatOK:kOfxStatErrMissingHostFeature;
}
static OfxStatus describe(OfxImageEffectHandle effect) {
  OfxPropertySetHandle p=nullptr; gEffect->getPropertySet(effect,&p);
  setLabel(p,"Particle Studio FX");
  gProp->propSetString(p,kOfxImageEffectPluginPropGrouping,0,"Particle Studio");
  gProp->propSetString(p,kOfxImageEffectPropSupportedContexts,0,kOfxImageEffectContextFilter);
  gProp->propSetString(p,kOfxImageEffectPropSupportedPixelDepths,0,kOfxBitDepthByte);
  gProp->propSetInt(p,kOfxImageEffectPropSupportsTiles,0,0);
  return kOfxStatOK;
}
static OfxStatus describeContext(OfxImageEffectHandle effect) {
  OfxPropertySetHandle clip=nullptr;
  if(gEffect->clipDefine(effect,kOfxImageEffectOutputClipName,&clip)!=kOfxStatOK)return kOfxStatErrFailed;
  gProp->propSetString(clip,kOfxImageEffectPropSupportedComponents,0,kOfxImageComponentRGBA);
  if(gEffect->clipDefine(effect,kOfxImageEffectSimpleSourceClipName,&clip)!=kOfxStatOK)return kOfxStatErrFailed;
  gProp->propSetString(clip,kOfxImageEffectPropSupportedComponents,0,kOfxImageComponentRGBA);

  OfxParamSetHandle ps=nullptr; gEffect->getParamSet(effect,&ps);
  const char* styles[]={"Fire","Frost","Sparks","Magic"};
  const char* shapes[]={"Soft Circle","Streak","Diamond","Star"};
  defineChoice(ps,P_STYLE,"Particle preset",styles,4,0);
  defineChoice(ps,P_SHAPE,"Particle shape",shapes,4,1);
  defineInt(ps,P_COUNT,"Particle count",100,1,300);
  defineDouble(ps,P_SIZE,"Particle size",7.0,1.0,40.0,30.0);
  defineDouble(ps,P_SPEED,"Speed",110.0,0.0,500.0,300.0);
  defineDouble(ps,P_GRAVITY,"Gravity",-35.0,-300.0,300.0,200.0);
  defineDouble(ps,P_SPREAD,"Spread",180.0,0.0,800.0,500.0);
  defineDouble(ps,P_LIFE,"Lifetime (seconds)",1.8,0.1,8.0,5.0);
  defineDouble(ps,P_X,"Emitter X (0-1)",0.5,0.0,1.0,1.0);
  defineDouble(ps,P_Y,"Emitter Y (0-1)",0.75,0.0,1.0,1.0);
  defineDouble(ps,P_OPACITY,"Opacity",0.85,0.0,1.0,1.0);
  return kOfxStatOK;
}
static OfxStatus createInstance(OfxImageEffectHandle effect) {
  Instance* d=new(std::nothrow) Instance(); if(!d)return kOfxStatErrMemory;
  OfxStatus s=gEffect->clipGetHandle(effect,kOfxImageEffectSimpleSourceClipName,&d->source,nullptr); if(s!=kOfxStatOK){delete d;return s;}
  s=gEffect->clipGetHandle(effect,kOfxImageEffectOutputClipName,&d->output,nullptr); if(s!=kOfxStatOK){delete d;return s;}
  OfxParamSetHandle ps=nullptr; gEffect->getParamSet(effect,&ps);
  getParam(ps,P_STYLE,&d->style); getParam(ps,P_SHAPE,&d->shape); getParam(ps,P_COUNT,&d->count); getParam(ps,P_SIZE,&d->size);
  getParam(ps,P_SPEED,&d->speed); getParam(ps,P_GRAVITY,&d->gravity); getParam(ps,P_SPREAD,&d->spread); getParam(ps,P_LIFE,&d->life);
  getParam(ps,P_X,&d->ox); getParam(ps,P_Y,&d->oy); getParam(ps,P_OPACITY,&d->opacity);
  OfxPropertySetHandle props=nullptr; gEffect->getPropertySet(effect,&props); gProp->propSetPointer(props,kOfxPropInstanceData,0,d);
  return kOfxStatOK;
}
static OfxStatus destroyInstance(OfxImageEffectHandle effect) {
  OfxPropertySetHandle props=nullptr; gEffect->getPropertySet(effect,&props); Instance* d=nullptr;
  gProp->propGetPointer(props,kOfxPropInstanceData,0,(void**)&d); delete d; return kOfxStatOK;
}
static void blendPixel(unsigned char* p,double r,double g,double b,double a) {
  const double ia=1.0-a;
  p[0]=(unsigned char)clampd(p[0]*ia+255.0*r*a,0,255);
  p[1]=(unsigned char)clampd(p[1]*ia+255.0*g*a,0,255);
  p[2]=(unsigned char)clampd(p[2]*ia+255.0*b*a,0,255);
  p[3]=(unsigned char)clampd(p[3]+255.0*a*(1.0-p[3]/255.0),0,255);
}
static OfxStatus render(OfxImageEffectHandle effect,OfxPropertySetHandle inArgs) {
  Instance* d=nullptr; OfxPropertySetHandle props=nullptr; gEffect->getPropertySet(effect,&props);
  gProp->propGetPointer(props,kOfxPropInstanceData,0,(void**)&d); if(!d)return kOfxStatErrBadHandle;
  double time=0; gProp->propGetDouble(inArgs,kOfxPropTime,0,&time);
  OfxRectI win; gProp->propGetIntN(inArgs,kOfxImageEffectPropRenderWindow,4,&win.x1);
  OfxPropertySetHandle srcImg=nullptr,dstImg=nullptr;
  OfxStatus s=gEffect->clipGetImage(d->source,time,nullptr,&srcImg); if(s!=kOfxStatOK||!srcImg)return kOfxStatFailed;
  s=gEffect->clipGetImage(d->output,time,nullptr,&dstImg); if(s!=kOfxStatOK||!dstImg){gEffect->clipReleaseImage(srcImg);return kOfxStatFailed;}
  void *srcData=nullptr,*dstData=nullptr; int srcRB=0,dstRB=0; OfxRectI srcB,dstB;
  gProp->propGetPointer(srcImg,kOfxImageEffectPropData,0,&srcData); gProp->propGetPointer(dstImg,kOfxImageEffectPropData,0,&dstData);
  gProp->propGetInt(srcImg,kOfxImageEffectPropRowBytes,0,&srcRB); gProp->propGetInt(dstImg,kOfxImageEffectPropRowBytes,0,&dstRB);
  gProp->propGetIntN(srcImg,kOfxImageEffectPropBounds,4,&srcB.x1); gProp->propGetIntN(dstImg,kOfxImageEffectPropBounds,4,&dstB.x1);
  if(!srcData||!dstData){gEffect->clipReleaseImage(dstImg);gEffect->clipReleaseImage(srcImg);return kOfxStatFailed;}
  int x1=std::max(win.x1,dstB.x1), y1=std::max(win.y1,dstB.y1), x2=std::min(win.x2,dstB.x2), y2=std::min(win.y2,dstB.y2);
  x1=std::max(x1,srcB.x1); y1=std::max(y1,srcB.y1); x2=std::min(x2,srcB.x2); y2=std::min(y2,srcB.y2);
  for(int y=y1;y<y2;++y){
    unsigned char* sp=(unsigned char*)srcData+(y-srcB.y1)*srcRB+(x1-srcB.x1)*4;
    unsigned char* dp=(unsigned char*)dstData+(y-dstB.y1)*dstRB+(x1-dstB.x1)*4;
    std::memcpy(dp,sp,(size_t)(x2-x1)*4);
  }
  int style=0,shape=1,count=100; double size=7,speed=110,gravity=-35,spread=180,life=1.8,ox=.5,oy=.75,opacity=.85;
  gParam->paramGetValueAtTime(d->style,time,&style); gParam->paramGetValueAtTime(d->shape,time,&shape); gParam->paramGetValueAtTime(d->count,time,&count);
  gParam->paramGetValueAtTime(d->size,time,&size); gParam->paramGetValueAtTime(d->speed,time,&speed); gParam->paramGetValueAtTime(d->gravity,time,&gravity);
  gParam->paramGetValueAtTime(d->spread,time,&spread); gParam->paramGetValueAtTime(d->life,time,&life); gParam->paramGetValueAtTime(d->ox,time,&ox);
  gParam->paramGetValueAtTime(d->oy,time,&oy); gParam->paramGetValueAtTime(d->opacity,time,&opacity);
  int W=dstB.x2-dstB.x1,H=dstB.y2-dstB.y1;
  const double frameT=std::max(0.0,time);
  for(int i=0;i<std::min(count,300);++i){
    const uint32_t seed=(uint32_t)i*747796405U+0x9e3779b9U;
    const double born=rnd(seed)*life*1.5;
    double age=std::fmod(frameT+born,life+0.35); if(age>life)continue;
    double rx=rnd(seed+1)-.5, ry=rnd(seed+2)-.5;
    double px=dstB.x1+ox*W+rx*spread+rx*speed*.16*age;
    double py=dstB.y1+oy*H+ry*spread-speed*age+0.5*gravity*age*age;
    double radius=std::max(1.0,size*(0.45+0.9*rnd(seed+3))*(1.0-age/life));
    double cr=1.0,cg=.34,cb=.035;
    if(style==1){cr=.45;cg=.82;cb=1.0;}
    else if(style==2){cr=1.0;cg=.72;cb=.22;}
    else if(style==3){cr=.65;cg=.28;cb=1.0;}
    if(style==0){cg*=1.0-.55*age/life; cb*=.35;}
    if(style==1){cr*=.65;}
    const double alpha=clampd(opacity*(1.0-age/life)*(0.55+0.45*rnd(seed+4)),0,1);
    int rad=(int)std::ceil(radius*2.5);
    int cx=(int)std::floor(px),cy=(int)std::floor(py);
    for(int yy=std::max(y1,cy-rad);yy<std::min(y2,cy+rad+1);++yy){
      for(int xx=std::max(x1,cx-rad);xx<std::min(x2,cx+rad+1);++xx){
        double dx=(xx+.5-px),dy=(yy+.5-py); double dist=0;
        if(shape==1) dist=std::sqrt(dx*dx+dy*dy*.18); // streak-like vertical particle
        else if(shape==2) dist=(std::abs(dx)+std::abs(dy))*.72;
        else if(shape==3) dist=std::max(std::abs(dx),std::abs(dy))*.9;
        else dist=std::sqrt(dx*dx+dy*dy);
        if(dist>radius*2.0)continue;
        double fall=std::exp(-(dist*dist)/(radius*radius*0.75));
        unsigned char* p=(unsigned char*)dstData+(yy-dstB.y1)*dstRB+(xx-dstB.x1)*4;
        blendPixel(p,cr,cg,cb,alpha*fall*.78);
      }
    }
  }
  gEffect->clipReleaseImage(dstImg); gEffect->clipReleaseImage(srcImg); return kOfxStatOK;
}
static OfxStatus mainEntry(const char* action,const void* handle,OfxPropertySetHandle inArgs,OfxPropertySetHandle) {
  if(!std::strcmp(action,kOfxActionLoad)) return load();
  if(!std::strcmp(action,kOfxActionUnload)) return kOfxStatOK;
  if(!std::strcmp(action,kOfxActionDescribe)) return describe((OfxImageEffectHandle)handle);
  if(!std::strcmp(action,kOfxImageEffectActionDescribeInContext)) return describeContext((OfxImageEffectHandle)handle);
  if(!std::strcmp(action,kOfxActionCreateInstance)) return createInstance((OfxImageEffectHandle)handle);
  if(!std::strcmp(action,kOfxActionDestroyInstance)) return destroyInstance((OfxImageEffectHandle)handle);
  if(!std::strcmp(action,kOfxImageEffectActionRender)) return render((OfxImageEffectHandle)handle,inArgs);
  return kOfxStatReplyDefault;
}
static OfxPlugin plugin={kOfxImageEffectPluginApi,1,kPluginId,1,0,
  [](OfxHost* h){gHost=h;},mainEntry};
}

OFX_EXPORT int OfxGetNumberOfPlugins(void){return 1;}
OFX_EXPORT OfxPlugin* OfxGetPlugin(int nth){return nth==0?&plugin:nullptr;}
