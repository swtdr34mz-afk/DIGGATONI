/* SPDX-License-Identifier: MPL-2.0 */
/* Everything at once, at random (knobs, patterns, conditions, transport, machines, notes): nothing may crash, get louder than
   the ear guard allows, or hang. soak ROUNDS - best built with -fsanitize=address,undefined */
#include "Engine.h"
#include "Params.h"
#include <memory>
#include <cmath>
#include <cstdio>
#include <vector>
using namespace td; static uint32_t S=11; float rn(){S=S*1664525u+1013904223u;return (S>>8)/16777216.f;} int ri(int n){return std::min(n-1,(int)(rn()*n));}
int main(int c,char**v){ int rounds=atoi(v[1]); int hang=0,nan=0,loud=0,silent=0; const auto&P=params();
 for(int r=0;r<rounds;r++){ S=r*7919+3; float sr=(r%3==0)?44100.f:(r%3==1?48000.f:96000.f); auto e=std::make_unique<Engine>();e->prepare(sr); int os=ri(2); e->setParam(gidx(G_OS),(float)os);
  for(int t=0;t<16;t++){ if(ri(3))e->setMachine(t,ri(os?12:4)); auto&ts=e->pat[0].t[t]; for(int p=0;p<3;p++){auto&q=e->pat[p].t[t]; q.length=1+ri(64);q.speed=ri(7); for(int s=0;s<64;s++) if(ri(4)==0){auto&x=q.s[s];x.type=1+ri(2);x.micro=ri(47)-23;x.slide=ri(5)==0;x.accent=ri(4)==0;x.retrig=ri(5)==0;x.rtrRate=ri(17);x.rtrLen=1+ri(64);x.rtrVel=ri(255)-127;auto d=condList()[ri(condList().size())];x.cond=d.cond;x.condA=d.a;x.condB=d.b;x.note=ri(3)?255:ri(128);x.len=ri(2)?255:ri(90);for(int l=0;l<ri(5);l++)x.setLock(ri(NLOCKABLE),rn());}} (void)ts;}
  for(int i=0;i<(int)P.size();i++) if(ri(6)==0&&i!=gidx(G_OS)&&i!=gidx(G_VOLUME)&&i!=gidx(G_CMP_VOL)) e->setParam(i,rn());
  Transport tr; tr.bpm=40+rn()*220; double q=ri(3)*7.3; tr.playing=false; std::vector<float>L(2048),R(2048); float pk=0;
  for(int b=0;b<700;b++){ int n=1+ri(1500); if(ri(60)==0)tr.playing=!tr.playing; if(ri(80)==0)q=rn()*40; if(ri(50)==0)tr.bpm=40+rn()*220; if(ri(40)==0)e->queuePattern(ri(3)); if(ri(100)==0){e->chain[0]=ri(3);e->chain[1]=ri(3);e->chainLen=ri(3);} if(ri(60)==0)e->recArm=!e->recArm; if(ri(30)==0)e->fill=!e->fill; if(ri(25)==0)e->muteMask=ri(65536); if(ri(4)==0){int i=ri(P.size()); if(i!=gidx(G_OS)&&i!=gidx(G_VOLUME))e->setParam(i,rn());} if(ri(50)==0)e->setMachine(ri(16),ri(os?12:4)); if(ri(5)==0)e->noteOn(ri(16),ri(128),rn()); if(ri(4)==0)for(int k=0;k<128;k++)e->noteOff(ri(16),k); if(ri(10)==0)e->cutMod[ri(16)]=rn()-.5f;
   tr.ppq=q; e->process(L.data(),R.data(),n,tr); q+=tr.playing?tr.bpm/60*n/sr:0; for(int i=0;i<n;i++){ if(!std::isfinite(L[i])||!std::isfinite(R[i]))nan++; pk=std::max(pk,std::max(fabsf(L[i]),fabsf(R[i]))); } }
  if(pk>.72f)loud++; if(pk<1e-4f)silent++;
  tr.playing=false; e->recArm=false; for(int t=0;t<16;t++){for(int k=0;k<128;k++)e->noteOff(t,k); e->setParam(pidx(t,TP_ARP_MODE),0);} for(int b=0;b<(int)(sr*32/2048);b++)e->process(L.data(),R.data(),2048,tr); int a=0;for(int i=0;i<256;i++)a+=e->voiceTrack(i)>=0; if(a){hang++;printf("Runde %d: %d Stimmen haengen\n",r,a);} }
 printf("%d Runden: NaN %d, zu laut %d, stumm %d, haengend %d\n",rounds,nan,loud,silent,hang); }
